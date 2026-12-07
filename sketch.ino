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

typedef struct {
    char line1[LCD_COLS + 1U];
    char line2[LCD_COLS + 1U];
    bool backlight;
} LcdRenderCache_t;

static bool hal_read_snapshot(SensorData_t *sensors_out, SystemContext_t *ctx_out) {
    if (xSemaphoreTake(g_stateMutex, pdMS_TO_TICKS(20)) != pdTRUE) {
        return false;
    }
    *sensors_out = g_sharedSensors;
    *ctx_out = g_sharedContext;
    xSemaphoreGive(g_stateMutex);
    return true;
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

        if (hal_read_snapshot(&sensor_snap, &ctx_snap)) {
            uint32_t now_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
            SystemState_t before_state = ctx_snap.state;

            fsm_step(&ctx_snap, &sensor_snap, now_ms);

            if (xSemaphoreTake(g_stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                g_sharedContext = ctx_snap;
                xSemaphoreGive(g_stateMutex);
            }

            hal_apply_outputs(&ctx_snap.outputs);

            if (ctx_snap.state != before_state && g_eventQueue != nullptr) {
                FsmEvent_t evt;
                evt.from_state = before_state;
                evt.to_state = ctx_snap.state;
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
    const uint8_t ticks_per_heartbeat = (uint8_t)(UART_HEARTBEAT_PERIOD_MS / TASK_PERIOD_TELEMETRY_MS);

    LcdRenderCache_t lcd_cache = { "", "", true };
    uint8_t heartbeat_div = 0U;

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
        if (hal_read_snapshot(&sensor_snap, &ctx_snap)) {
            hal_render_lcd(&ctx_snap, &sensor_snap, &lcd_cache);

            if (heartbeat_div == 0U) {
                uint32_t now_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
                char uart_buf[96];
                int len = telemetry_format_uart_status(uart_buf,
                                                       sizeof(uart_buf),
                                                       now_ms,
                                                       &ctx_snap,
                                                       &sensor_snap);
                if (len > 0) {
                    Serial.println(uart_buf);
                }
            }
            heartbeat_div = (uint8_t)((heartbeat_div + 1U) % ticks_per_heartbeat);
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

    vTaskStartScheduler();

    Serial.println("[ERR] FreeRTOS scheduler exited unexpectedly");
    for (;;) {
    }
}

void loop() {
    /* Handled preemptively by STM32FreeRTOS tasks. */
}
