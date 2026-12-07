#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <STM32FreeRTOS.h>
#include <string.h>

#include "config.h"
#include "types.h"
#include "sensors.h"
#include "actuators.h"
#include "fsm.h"
#include "telemetry.h"

/* --- Hardware peripheral handles --- */
static LiquidCrystal_I2C g_lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS);
static HardwareTimer *g_lampTimer = nullptr;
static HardwareTimer *g_buzzerTimer = nullptr;

/* --- FreeRTOS synchronization & shared state --- */
static SemaphoreHandle_t g_stateMutex = nullptr;
static QueueHandle_t g_eventQueue = nullptr;

static SensorData_t g_sharedSensors;
static SystemContext_t g_sharedContext;

/* --- Hardware abstraction helpers --- */
static void hal_init_gpio_and_buses(void) {
    Serial.begin(UART_BAUD_RATE);

    Wire.setSDA(CFG_PIN_I2C_SDA);
    Wire.setSCL(CFG_PIN_I2C_SCL);
    Wire.begin();

    g_lcd.init();
    g_lcd.backlight();

    analogReadResolution(12);

    pinMode(CFG_PIN_US_TRIG, OUTPUT);
    digitalWrite(CFG_PIN_US_TRIG, LOW);
    pinMode(CFG_PIN_US_ECHO, INPUT);

    pinMode(CFG_PIN_LED_GREEN, OUTPUT);
    pinMode(CFG_PIN_LED_RED, OUTPUT);
    digitalWrite(CFG_PIN_LED_GREEN, HIGH);
    digitalWrite(CFG_PIN_LED_RED, LOW);

    pinMode(CFG_PIN_BTN_POMODORO, INPUT_PULLUP);

    g_lampTimer = new HardwareTimer(TIM3);
    g_lampTimer->setPWM(1, CFG_PIN_LAMP_PWM, 1000, 0);

    g_buzzerTimer = new HardwareTimer(TIM4);
    g_buzzerTimer->setPWM(3, CFG_PIN_BUZZER_PWM, 2000, 0);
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

static void hal_render_lcd(const SystemContext_t *ctx,
                           const SensorData_t *sensors,
                           char *prev_line1,
                           char *prev_line2,
                           bool *prev_backlight) {
    char line1[LCD_COLS + 1U];
    char line2[LCD_COLS + 1U];

    if (telemetry_format_lcd(line1,
                             line2,
                             sizeof(line1),
                             ctx->state,
                             ctx->timer_remaining_sec,
                             sensors->distance_cm,
                             ctx->outputs.lamp_pwm_pct) != 0) {
        return;
    }

    if (ctx->outputs.lcd_backlight != *prev_backlight) {
        if (ctx->outputs.lcd_backlight) {
            g_lcd.backlight();
        } else {
            g_lcd.noBacklight();
        }
        *prev_backlight = ctx->outputs.lcd_backlight;
    }

    if (strncmp(line1, prev_line1, LCD_COLS) != 0) {
        g_lcd.setCursor(0, 0);
        g_lcd.print(line1);
        memcpy(prev_line1, line1, sizeof(line1));
    }

    if (strncmp(line2, prev_line2, LCD_COLS) != 0) {
        g_lcd.setCursor(0, 1);
        g_lcd.print(line2);
        memcpy(prev_line2, line2, sizeof(line2));
    }
}

/* --- Rate Monotonic FreeRTOS tasks --- */

/**
 * Period: 100 ms | Priority: High (3)
 * Samples LDR ADC and publishes sensor snapshot under g_stateMutex.
 */
static void Task_SensorAcquire(void *pvParameters) {
    (void)pvParameters;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(TASK_PERIOD_SENSOR_MS);

    for (;;) {
        uint16_t raw_lux = (uint16_t)analogRead(CFG_PIN_LDR_ADC);
        uint32_t now_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);

        if (xSemaphoreTake(g_stateMutex, pdMS_TO_TICKS(15)) == pdTRUE) {
            sensors_update_baseline(&g_sharedSensors, 0U, false, raw_lux, now_ms);
            xSemaphoreGive(g_stateMutex);
        }

        vTaskDelayUntil(&last_wake, period);
    }
}

/**
 * Period: 200 ms | Priority: Medium (2)
 * Evaluates FSM step, pushes state transition events, and drives actuators.
 */
static void Task_ControlFSM(void *pvParameters) {
    (void)pvParameters;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(TASK_PERIOD_CONTROL_MS);

    for (;;) {
        SensorData_t sensor_snap;
        SystemContext_t ctx_snap;
        bool has_snap = false;

        if (xSemaphoreTake(g_stateMutex, pdMS_TO_TICKS(15)) == pdTRUE) {
            sensor_snap = g_sharedSensors;
            ctx_snap = g_sharedContext;
            xSemaphoreGive(g_stateMutex);
            has_snap = true;
        }

        if (has_snap) {
            uint32_t now_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
            SystemState_t before_state = ctx_snap.state;

            fsm_step(&ctx_snap, &sensor_snap, now_ms);
            hal_apply_outputs(&ctx_snap.outputs);

            if (xSemaphoreTake(g_stateMutex, pdMS_TO_TICKS(15)) == pdTRUE) {
                g_sharedContext = ctx_snap;
                xSemaphoreGive(g_stateMutex);
            }

            if (ctx_snap.state != before_state && g_eventQueue != nullptr) {
                FsmEvent_t evt;
                evt.timestamp_ms = now_ms;
                evt.from_state = before_state;
                evt.to_state = ctx_snap.state;
                evt.tag[0] = '\0';
                xQueueSend(g_eventQueue, &evt, 0);
            }
        }

        vTaskDelayUntil(&last_wake, period);
    }
}

/**
 * Period: 500 ms | Priority: Low (1)
 * Refreshes 16x2 I2C LCD, drains queued FSM events, and emits 1000 ms UART heartbeat.
 */
static void Task_DisplayTelemetry(void *pvParameters) {
    (void)pvParameters;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(TASK_PERIOD_TELEMETRY_MS);

    char prev_line1[LCD_COLS + 1U] = "";
    char prev_line2[LCD_COLS + 1U] = "";
    bool prev_backlight = true;
    uint32_t last_uart_ms = 0U;
    bool first_heartbeat = true;

    for (;;) {
        FsmEvent_t evt;
        while (g_eventQueue != nullptr && xQueueReceive(g_eventQueue, &evt, 0) == pdTRUE) {
            Serial.print("[EVT] FSM: ");
            Serial.print(telemetry_state_name(evt.from_state));
            Serial.print(" -> ");
            Serial.println(telemetry_state_name(evt.to_state));
        }

        SensorData_t sensor_snap;
        SystemContext_t ctx_snap;
        bool has_snap = false;

        if (xSemaphoreTake(g_stateMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
            sensor_snap = g_sharedSensors;
            ctx_snap = g_sharedContext;
            xSemaphoreGive(g_stateMutex);
            has_snap = true;
        }

        if (has_snap) {
            hal_render_lcd(&ctx_snap, &sensor_snap, prev_line1, prev_line2, &prev_backlight);

            uint32_t now_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
            if (first_heartbeat || (uint32_t)(now_ms - last_uart_ms) >= UART_HEARTBEAT_PERIOD_MS) {
                char uart_buf[96];
                int len = telemetry_format_uart_status(uart_buf,
                                                       sizeof(uart_buf),
                                                       now_ms,
                                                       ctx_snap.state,
                                                       sensor_snap.distance_cm,
                                                       sensor_snap.lux_adc,
                                                       ctx_snap.outputs.lamp_pwm_pct,
                                                       ctx_snap.timer_remaining_sec);
                if (len > 0) {
                    Serial.println(uart_buf);
                }
                last_uart_ms = now_ms;
                first_heartbeat = false;
            }
        }

        vTaskDelayUntil(&last_wake, period);
    }
}

void setup() {
    sensors_init_sample(&g_sharedSensors);
    fsm_init(&g_sharedContext, (DEMO_MODE != 0));

    hal_init_gpio_and_buses();

    g_stateMutex = xSemaphoreCreateMutex();
    g_eventQueue = xQueueCreate(8, sizeof(FsmEvent_t));

    if (g_stateMutex == nullptr || g_eventQueue == nullptr) {
        Serial.println("[ERR] Failed to allocate FreeRTOS sync primitives");
        for (;;) {
        }
    }

    BaseType_t ok1 = xTaskCreate(Task_SensorAcquire,
                                 "SensorAcq",
                                 192,
                                 nullptr,
                                 tskIDLE_PRIORITY + TASK_PRIO_SENSOR,
                                 nullptr);
    BaseType_t ok2 = xTaskCreate(Task_ControlFSM,
                                 "CtrlFSM",
                                 192,
                                 nullptr,
                                 tskIDLE_PRIORITY + TASK_PRIO_CONTROL,
                                 nullptr);
    BaseType_t ok3 = xTaskCreate(Task_DisplayTelemetry,
                                 "Telemetry",
                                 384,
                                 nullptr,
                                 tskIDLE_PRIORITY + TASK_PRIO_TELEMETRY,
                                 nullptr);

    if (ok1 != pdPASS || ok2 != pdPASS || ok3 != pdPASS) {
        Serial.println("[ERR] Failed to create FreeRTOS tasks");
        for (;;) {
        }
    }

    Serial.println("[BOOT] Ergonomic Workstation Monitor starting FreeRTOS RMS scheduler");
    vTaskStartScheduler();

    Serial.println("[ERR] FreeRTOS scheduler exited unexpectedly");
    for (;;) {
    }
}

void loop() {
    /* Handled preemptively by STM32FreeRTOS tasks. */
}
