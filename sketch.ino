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

/* --- Single-context shared state (no preemption between task slots) --- */
static SensorData_t g_sensors;
static SystemContext_t g_ctx;
static Scheduler_t g_scheduler;
static LcdRenderCache_t g_lcdCache = { "", "", true };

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
    g_lampTimer->setPWM(1, CFG_PIN_LAMP_PWM, 1000, 0);

    g_buzzerTimer = new HardwareTimer(TIM4);
    g_buzzerTimer->setPWM(3, CFG_PIN_BUZZER_PWM, 2000, 0);
    Serial.println("[BOOT] 04 pwm-timers-ok");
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
 * Samples the LDR ADC and updates the sensor baseline.
 */
static void Task_SensorAcquire(uint32_t now_ms) {
    static bool first_run = true;
    hal_log_first_run(&first_run, "SensorAcquire");

    uint16_t raw_lux = (uint16_t)analogRead(CFG_PIN_LDR_ADC);
    sensors_update_baseline(&g_sensors, 0U, false, raw_lux, now_ms);
}

/**
 * Slot 2: Period 200 ms | RMS priority Medium (2).
 * Evaluates the FSM step, drives actuators, logs [EVT] transitions, and
 * refreshes the LCD immediately on state changes.
 */
static void Task_ControlFSM(uint32_t now_ms) {
    static bool first_run = true;
    hal_log_first_run(&first_run, "ControlFSM");

    SystemState_t before_state = g_ctx.state;
    fsm_step(&g_ctx, &g_sensors, now_ms);
    hal_apply_outputs(&g_ctx.outputs);

    if (g_ctx.state != before_state) {
        Serial.print("[EVT] FSM: ");
        Serial.print(telemetry_state_name(before_state));
        Serial.print(" -> ");
        Serial.println(telemetry_state_name(g_ctx.state));
        hal_render_lcd(&g_ctx, &g_sensors, &g_lcdCache);
    }
}

/**
 * Slot 3: Period 500 ms | RMS priority Low (1).
 * Refreshes the 16x2 I2C LCD and emits the time-gated 1000 ms UART heartbeat.
 */
static void Task_DisplayTelemetry(uint32_t now_ms) {
    static bool first_run = true;
    static bool uart_started = false;
    static uint32_t next_uart_ms = 0U;

    hal_log_first_run(&first_run, "DisplayTelemetry");
    hal_render_lcd(&g_ctx, &g_sensors, &g_lcdCache);

    if (!uart_started || (int32_t)(now_ms - next_uart_ms) >= 0) {
        char uart_buf[96];
        int len = telemetry_format_uart_status(uart_buf,
                                               sizeof(uart_buf),
                                               now_ms,
                                               &g_ctx,
                                               &g_sensors);
        if (len > 0) {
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
}
