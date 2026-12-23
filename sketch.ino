#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <string.h>

#include "config.h"
#include "types.h"
#include "sensors.h"
#include "actuators.h"
#include "fsm.h"
#include "telemetry.h"
#include "scheduler.h"

/* --- Scheduling model (ticket 01, PRD fallback) ---------------------------
 * Preemptive STM32FreeRTOS (ARM_CM3) does not start on the Wokwi Blue Pill
 * emulator: a 2026-12-07 instrumented run showed the kernel NVIC priority
 * probe failing (port.c:302/311) and the SVC-based first-task start never
 * dispatching (execution falls into prvTaskExitError, port.c:202). Wokwi
 * also does not implement BASEPRI, so kernel critical sections are no-ops
 * in the simulator (documented by the BCA182-RoomMonitor project).
 *
 * Per the PRD fallback, the Rate Monotonic task set (100/200/500 ms) runs on
 * a deterministic cooperative scheduler driven by millis()/SysTick instead.
 * Tasks register shortest-period-first, so runtime order equals the RMS
 * priority order. Single execution context: no mutexes or event queues are
 * needed; FSM transitions log [EVT] lines inline. The FreeRTOS reference
 * implementation and the assert-trap triage tooling remain in git history
 * (commit 3316dbb) for the ELEE426 report and defense Q&A.
 * ------------------------------------------------------------------------ */

/* --- Hardware peripheral handles --- */
static LiquidCrystal_I2C g_lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS);
static HardwareTimer *g_lampTimer = nullptr;
static HardwareTimer *g_buzzerTimer = nullptr;
static HardwareTimer *g_echoTimer = nullptr;

/* --- Ultrasonic EXTI1 (PA1) + TIM2 1 MHz counter non-blocking capture --- */
typedef enum {
    ECHO_CAP_IDLE = 0,
    ECHO_CAP_WAIT_RISING,
    ECHO_CAP_WAIT_FALLING,
    ECHO_CAP_DONE
} EchoCaptureState_t;

static volatile EchoCaptureState_t g_echoState = ECHO_CAP_IDLE;
static volatile uint16_t g_echoRiseTicks = 0U;
static volatile uint16_t g_echoPulseUs = 0U;
static volatile uint8_t g_echoOverflows = 0U;
static volatile bool g_echoReady = false;
static bool g_usArmed = false;

/* --- Single-context shared state (no preemption between task slots) --- */
static SensorData_t g_sensors;
static DistanceFilter_t g_distFilter;
static LuxFilter_t g_luxFilter;
/* Mutated inside EXTI ISRs (EXTI12 / EXTI10); task-context accesses must be
 * guarded by noInterrupts()/interrupts() critical sections. */
static ButtonDebouncer_t g_btnDebouncer;
static SwUartRx_t g_swUartRx;
static UartCmdParser_t g_uartParser;
static SystemContext_t g_ctx;
static Scheduler_t g_scheduler;
static LcdRenderCache_t g_lcdCache = { "", "", true };

static void isr_uart_rx_exti(void) {
    bool pin_high = (digitalRead(CFG_PIN_UART_RX) == HIGH);
    sw_uart_rx_isr_edge(&g_swUartRx, pin_high, (uint32_t)micros());
}

static void isr_button_exti(void) {
    bool pressed = (digitalRead(CFG_PIN_BTN_POMODORO) == LOW);
    button_isr_edge(&g_btnDebouncer, pressed, (uint32_t)millis());
}

static void isr_echo_overflow(void) {
    if (g_echoState == ECHO_CAP_WAIT_FALLING) {
        g_echoOverflows++;
        if (g_echoOverflows > 1U) {
            /* Echo stayed high > 65 ms; abort so counter wrap cannot spoof a pulse. */
            g_echoState = ECHO_CAP_IDLE;
        }
    }
}

static void isr_echo_exti(void) {
    uint16_t cnt = (uint16_t)TIM2->CNT;
    if ((TIM2->SR & TIM_SR_UIF) != 0U) {
        TIM2->SR = (uint32_t)(~TIM_SR_UIF);
        cnt = (uint16_t)TIM2->CNT;
        if (g_echoState == ECHO_CAP_WAIT_FALLING) {
            g_echoOverflows++;
            if (g_echoOverflows > 1U) {
                g_echoState = ECHO_CAP_IDLE;
            }
        }
    }
    bool pin_high = (digitalRead(CFG_PIN_US_ECHO) == HIGH);

    if (pin_high && g_echoState == ECHO_CAP_WAIT_RISING) {
        g_echoRiseTicks = cnt;
        g_echoOverflows = 0U;
        g_echoState = ECHO_CAP_WAIT_FALLING;
    } else if (!pin_high && g_echoState == ECHO_CAP_WAIT_FALLING) {
        bool wrapped_over_65ms = (g_echoOverflows > 1U) ||
                                 (g_echoOverflows == 1U && cnt >= g_echoRiseTicks);
        if (!wrapped_over_65ms) {
            g_echoPulseUs = (uint16_t)(cnt - g_echoRiseTicks);
            g_echoReady = true;
        }
        g_echoState = ECHO_CAP_DONE;
    }
}

static void hal_log_first_run(bool *first_run, const char *task_name) {
    if (*first_run) {
        *first_run = false;
        Serial.print("[RUN] task=");
        Serial.print(task_name);
        Serial.println(" first iteration");
    }
}

/* --- Hardware abstraction helpers --- */
static void hal_init_gpio_and_buses(void) {
    Serial.begin(UART_BAUD_RATE);
    Serial.println("[BOOT] 01 serial-ready @115200");
    attachInterrupt(digitalPinToInterrupt(CFG_PIN_UART_RX), isr_uart_rx_exti, CHANGE);

    Wire.setSDA(CFG_PIN_I2C_SDA);
    Wire.setSCL(CFG_PIN_I2C_SCL);
    Wire.begin();

    g_lcd.init();
    g_lcd.backlight();
    g_lcd.setCursor(0, 0);
    g_lcd.print("BOOT");
    Serial.println("[BOOT] 02 lcd-ok");

    analogReadResolution(12);

    pinMode(CFG_PIN_US_TRIG, OUTPUT);
    digitalWrite(CFG_PIN_US_TRIG, LOW);
    pinMode(CFG_PIN_US_ECHO, INPUT);

    pinMode(CFG_PIN_LED_GREEN, OUTPUT);
    pinMode(CFG_PIN_LED_RED, OUTPUT);
    digitalWrite(CFG_PIN_LED_GREEN, HIGH);
    digitalWrite(CFG_PIN_LED_RED, LOW);

    pinMode(CFG_PIN_BTN_POMODORO, INPUT_PULLUP);
    Serial.println("[BOOT] 03 gpio-ok");

    g_lampTimer = new HardwareTimer(TIM3);
    g_buzzerTimer = new HardwareTimer(TIM4);
    g_echoTimer = new HardwareTimer(TIM2);
    if (g_lampTimer == nullptr || g_buzzerTimer == nullptr || g_echoTimer == nullptr) {
        Serial.println("[ERR] HardwareTimer allocation failed");
        for (;;) {
        }
    }

    g_lampTimer->setPWM(1, CFG_PIN_LAMP_PWM, 1000, 0);
    g_buzzerTimer->setPWM(3, CFG_PIN_BUZZER_PWM, 2000, 0);

    g_echoTimer->pause();
    {
        uint32_t tim_clk = g_echoTimer->getTimerClkFreq();
        uint32_t prescaler = (tim_clk >= 1000000UL) ? (tim_clk / 1000000UL) : 1UL;
        g_echoTimer->setPrescaleFactor(prescaler);
    }
    g_echoTimer->setOverflow(0x10000UL, TICK_FORMAT);
    g_echoTimer->attachInterrupt(isr_echo_overflow);
    g_echoTimer->resume();

    attachInterrupt(digitalPinToInterrupt(CFG_PIN_US_ECHO), isr_echo_exti, CHANGE);
    NVIC_SetPriority(TIM2_IRQn, 1U);
    NVIC_SetPriority(EXTI1_IRQn, 1U);
    attachInterrupt(digitalPinToInterrupt(CFG_PIN_BTN_POMODORO), isr_button_exti, CHANGE);
    Serial.println("[BOOT] 04 timers-ok (PWM + TIM2/EXTI1 echo + EXTI12 btn)");
}

static void hal_trigger_ultrasonic(void) {
    noInterrupts();
    g_echoReady = false;
    g_echoPulseUs = 0U;
    g_echoOverflows = 0U;
    g_echoState = ECHO_CAP_WAIT_RISING;
    interrupts();

    digitalWrite(CFG_PIN_US_TRIG, HIGH);
    delayMicroseconds(12);
    digitalWrite(CFG_PIN_US_TRIG, LOW);
}

static void hal_apply_outputs(const SystemOutputs_t *out) {
    if (out == nullptr) {
        return;
    }

    digitalWrite(CFG_PIN_LED_GREEN, out->green_led ? HIGH : LOW);
    digitalWrite(CFG_PIN_LED_RED, out->red_led ? HIGH : LOW);

    if (g_lampTimer != nullptr) {
        uint8_t duty = actuators_clamp_pwm_pct(out->lamp_pwm_pct);
        g_lampTimer->setCaptureCompare(1, duty, PERCENT_COMPARE_FORMAT);
    }

    if (g_buzzerTimer != nullptr) {
        uint32_t buzz_duty = out->buzzer_active ? 50U : 0U;
        g_buzzerTimer->setCaptureCompare(3, buzz_duty, PERCENT_COMPARE_FORMAT);
    }
}

static void hal_lcd_write_row(uint8_t row, const char *text, char *cached) {
    if (strncmp(text, cached, LCD_COLS) != 0) {
        g_lcd.setCursor(0, row);
        g_lcd.print(text);
        memcpy(cached, text, LCD_COLS + 1U);
    }
}

static void hal_render_lcd(const SystemContext_t *ctx,
                           const SensorData_t *sensors,
                           LcdRenderCache_t *cache) {
    char line1[LCD_COLS + 1U];
    char line2[LCD_COLS + 1U];

    if (telemetry_format_lcd(line1, line2, sizeof(line1), ctx, sensors) != 0) {
        return;
    }

    if (ctx->outputs.lcd_backlight != cache->backlight) {
        if (ctx->outputs.lcd_backlight) {
            g_lcd.backlight();
        } else {
            g_lcd.noBacklight();
        }
        cache->backlight = ctx->outputs.lcd_backlight;
    }

    hal_lcd_write_row(0U, line1, cache->line1);
    hal_lcd_write_row(1U, line2, cache->line2);
}

/* --- Rate Monotonic task slots (registration order = RMS order) --- */

/**
 * Slot 1: Period 100 ms | RMS priority High (3).
 * Harvests non-blocking EXTI1 + TIM2->CNT echo capture (ADR-0002) from the
 * previous cycle, samples the LDR ADC, filters distance via median-3, and
 * fires the next 12 us trigger.
 */
static void Task_SensorAcquire(uint32_t now_ms) {
    static bool first_run = true;
    static bool sleep_throttle_init = false;
    static uint32_t last_sleep_poll_ms = 0U;
    hal_log_first_run(&first_run, "SensorAcquire");

    /* Reduce HC-SR04/ADC acquisition rate (100 ms -> 1000 ms) during sleep. */
    if (g_ctx.state == STATE_LOW_POWER_SLEEP) {
        if (!sleep_throttle_init) {
            sleep_throttle_init = true;
            last_sleep_poll_ms = now_ms;
            return;
        }
        if ((uint32_t)(now_ms - last_sleep_poll_ms) < SENSOR_SLEEP_PERIOD_MS) {
            return;
        }
        last_sleep_poll_ms = now_ms;
    } else {
        sleep_throttle_init = false;
    }

    uint16_t raw_lux = (uint16_t)analogRead(CFG_PIN_LDR_ADC);
    uint16_t filtered_lux = sensors_lux_filter_push(&g_luxFilter, raw_lux);

    if (!g_usArmed) {
        g_usArmed = true;
        sensors_update_baseline(&g_sensors, 0U, false, filtered_lux, now_ms);
        hal_trigger_ultrasonic();
        return;
    }

    noInterrupts();
    bool ready = g_echoReady;
    uint16_t pulse_us = g_echoPulseUs;
    interrupts();

    uint16_t raw_dist_cm = 0U;
    bool dist_valid = ready && sensors_pulse_us_to_cm(pulse_us, &raw_dist_cm);
    sensors_update(&g_sensors, &g_distFilter, raw_dist_cm, dist_valid, filtered_lux, now_ms);

    hal_trigger_ultrasonic();
}

/**
 * Slot 2: Period 200 ms | RMS priority Medium (2).
 * Evaluates the FSM step, drives actuators, logs [EVT] transitions, and
 * refreshes the LCD immediately on state changes.
 */
static void Task_ControlFSM(uint32_t now_ms) {
    static bool first_run = true;
    hal_log_first_run(&first_run, "ControlFSM");

    noInterrupts();
    ButtonEvent_t btn_evt = button_poll(&g_btnDebouncer, now_ms);
    interrupts();

    SystemState_t before_state = g_ctx.state;
    if (btn_evt != BTN_EVENT_NONE) {
        fsm_handle_button(&g_ctx, btn_evt, now_ms);
        Serial.print("[EVT] BTN: ");
        Serial.println((btn_evt == BTN_EVENT_LONG_HOLD) ? "LONG_HOLD (reset)" : "SHORT_PRESS");
    }

    fsm_step(&g_ctx, &g_sensors, now_ms);
    hal_apply_outputs(&g_ctx.outputs);

    if (g_ctx.state != before_state) {
        Serial.print("[EVT] FSM: ");
        Serial.print(telemetry_state_name(before_state));
        Serial.print(" -> ");
        Serial.println(telemetry_state_name(g_ctx.state));
        if (g_ctx.state == STATE_LOW_POWER_SLEEP) {
            Serial.println("[EVT] ENTER_LOW_POWER");
        } else if (before_state == STATE_LOW_POWER_SLEEP) {
            Serial.println((btn_evt != BTN_EVENT_NONE)
                               ? "[EVT] WAKEUP: BUTTON"
                               : "[EVT] WAKEUP: PROXIMITY");
        }
        hal_render_lcd(&g_ctx, &g_sensors, &g_lcdCache);
    } else if (btn_evt != BTN_EVENT_NONE) {
        hal_render_lcd(&g_ctx, &g_sensors, &g_lcdCache);
    }
}

static void hal_process_uart_byte(char ch) {
    UartCommand_t cmd = telemetry_uart_cmd_feed_char(&g_uartParser, ch);
    if (cmd != UART_CMD_NONE) {
        bool next_demo = (cmd == UART_CMD_DEMO) ? true :
                         (cmd == UART_CMD_NORMAL) ? false : !g_ctx.demo_mode;
        fsm_set_demo_mode(&g_ctx, next_demo);
        Serial.print("[EVT] MODE=");
        Serial.println(g_ctx.demo_mode ? "DEMO" : "NORMAL");
        hal_render_lcd(&g_ctx, &g_sensors, &g_lcdCache);
    }
}

static void hal_poll_uart_commands(void) {
    for (uint8_t i = 0U; i < 64U && Serial.available() > 0; i++) {
        hal_process_uart_byte((char)Serial.read());
    }

    /* Decode 9600-baud Wokwi $serialMonitor:TX frames via EXTI10 when USART1 RX stays idle. */
    noInterrupts();
    sw_uart_rx_flush(&g_swUartRx, (uint32_t)micros());
    interrupts();

    for (uint8_t i = 0U; i < SW_UART_RX_BUF_SIZE; i++) {
        noInterrupts();
        int ch = sw_uart_rx_pop(&g_swUartRx);
        interrupts();
        if (ch < 0) {
            break;
        }
        hal_process_uart_byte((char)ch);
    }
}

/**
 * Slot 3: Period 500 ms | RMS priority Low (1).
 * Refreshes the 16x2 I2C LCD, polls non-blocking UART commands, and emits
 * the time-gated 1000 ms UART heartbeat.
 */
static void Task_DisplayTelemetry(uint32_t now_ms) {
    static bool first_run = true;
    static bool uart_started = false;
    static uint32_t next_uart_ms = 0U;

    hal_log_first_run(&first_run, "DisplayTelemetry");
    hal_poll_uart_commands();
    hal_render_lcd(&g_ctx, &g_sensors, &g_lcdCache);

    if (!uart_started || (int32_t)(now_ms - next_uart_ms) >= 0) {
        char uart_buf[96];
        int len = telemetry_format_uart_status(uart_buf,
                                               sizeof(uart_buf),
                                               now_ms,
                                               &g_ctx,
                                               &g_sensors);
        if (len > 0 && (size_t)len < sizeof(uart_buf)) {
            Serial.println(uart_buf);
        }

        next_uart_ms = uart_started ? (next_uart_ms + UART_HEARTBEAT_PERIOD_MS) : now_ms;
        if ((int32_t)(now_ms - next_uart_ms) >= 0) {
            next_uart_ms = now_ms + UART_HEARTBEAT_PERIOD_MS;
        }
        uart_started = true;
    }
}

void setup() {
    sensors_init_sample(&g_sensors);
    sensors_filter_init(&g_distFilter);
    sensors_lux_filter_init(&g_luxFilter);
    button_init(&g_btnDebouncer);
    telemetry_uart_cmd_init(&g_uartParser);
    sw_uart_rx_init(&g_swUartRx);
    fsm_init(&g_ctx, (DEMO_MODE != 0));

    hal_init_gpio_and_buses();

    /* Scheduler enforces RMS order (shortest period first). */
    scheduler_init(&g_scheduler);
    if (scheduler_add(&g_scheduler, Task_SensorAcquire, TASK_PERIOD_SENSOR_MS) != 0 ||
        scheduler_add(&g_scheduler, Task_ControlFSM, TASK_PERIOD_CONTROL_MS) != 0 ||
        scheduler_add(&g_scheduler, Task_DisplayTelemetry, TASK_PERIOD_TELEMETRY_MS) != 0) {
        Serial.println("[ERR] Failed to register RMS task set");
        for (;;) {
        }
    }

    Serial.println("[BOOT] 05 scheduler-ready (3 RMS tasks: 100/200/500 ms)");
}

void loop() {
    /* SysTick-driven millis() time base; deterministic periodic slots. */
    scheduler_update(&g_scheduler, (uint32_t)millis());

    /* ADR-0001 equivalent of the FreeRTOS Idle Hook: halt CPU until next
     * SysTick (1 ms) or EXTI interrupt while in software low-power sleep. */
    if (g_ctx.state == STATE_LOW_POWER_SLEEP) {
        __WFI();
    }
}
