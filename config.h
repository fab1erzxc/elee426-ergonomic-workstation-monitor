#ifndef CONFIG_H
#define CONFIG_H

/**
 * Compile-time demonstration timing flag:
 * 1 = fast demonstration timings (25 s work / 5 s break, 3 s posture, 8 s away)
 * 0 = normal ergonomics timings (25 min work / 5 min break, 10 s posture, 30 s away)
 */
#ifndef DEMO_MODE
#define DEMO_MODE 1
#endif

/* --- STM32F103C8 (Blue Pill) conflict-free hardware pin assignments --- */
#ifdef ARDUINO
#define CFG_PIN_LDR_ADC       PA0   /* ADC1_IN0: Photoresistor AO */
#define CFG_PIN_US_ECHO       PA1   /* EXTI1 (CHANGE) + TIM2->CNT (1 MHz) Echo Capture (ADR-0002) */
#define CFG_PIN_US_TRIG       PA4   /* GPIO Out: HC-SR04 Trigger */
#define CFG_PIN_LAMP_PWM      PA6   /* TIM3_CH1: White Desk Lamp PWM */
#define CFG_PIN_UART_TX       PA9   /* USART1_TX: Serial Monitor RX (115200 8N1) */
#define CFG_PIN_UART_RX       PA10  /* USART1_RX / EXTI10 9600-baud SW RX fallback (ADR-0003) */
#define CFG_PIN_LED_GREEN     PB0   /* GPIO Out: Green Status LED */
#define CFG_PIN_LED_RED       PB1   /* GPIO Out: Red Status LED */
#define CFG_PIN_I2C_SCL       PB6   /* I2C1_SCL: 16x2 LCD */
#define CFG_PIN_I2C_SDA       PB7   /* I2C1_SDA: 16x2 LCD */
#define CFG_PIN_BUZZER_PWM    PB8   /* TIM4_CH3: Piezo Buzzer PWM */
#define CFG_PIN_BTN_POMODORO  PB12  /* GPIO In (EXTI12 + INPUT_PULLUP): Control Button */
#endif

/* --- Rate Monotonic Scheduling (RMS) periods & priorities --- */
#define TASK_PERIOD_SENSOR_MS     100U
#define TASK_PERIOD_CONTROL_MS    200U
#define TASK_PERIOD_TELEMETRY_MS  500U
#define UART_HEARTBEAT_PERIOD_MS  1000U

#define TASK_PRIO_SENSOR          3U
#define TASK_PRIO_CONTROL         2U
#define TASK_PRIO_TELEMETRY       1U

/* --- Ultrasonic & posture / away thresholds --- */
#define US_ECHO_MIN_US            58U
#define US_ECHO_MAX_US            25000U
#define US_US_PER_CM              58U

#define DIST_NORMAL_MIN_CM        45U
#define DIST_NORMAL_MAX_CM        110U
#define DIST_HYSTERESIS_MAX_CM    120U

#define POSTURE_GRACE_DEMO_MS     3000U
#define POSTURE_GRACE_NORMAL_MS   10000U
#define AWAY_TIMEOUT_DEMO_MS      8000U
#define AWAY_TIMEOUT_NORMAL_MS    30000U
#define SENSOR_SLEEP_PERIOD_MS    1000U

#define POSTURE_BEEP_PERIOD_MS    5000U
#define POSTURE_BEEP_PULSE_MS     180U
#define POSTURE_BEEP2_START_MS    380U

/* --- Adaptive ambient lighting (12-bit LDR + TIM3_CH1 PWM) --- */
#define LUX_ADC_BRIGHT_MIN        60U
#define LUX_ADC_DARK_MAX          3950U
#define LAMP_HYSTERESIS_PCT       2U
#define LAMP_SLEW_STEP_PCT        5U

/* --- Pomodoro timing & button debounce constants --- */
#define BTN_DEBOUNCE_MS           50U
#define BTN_LONG_HOLD_MS          1500U

#define WORK_DURATION_DEMO_SEC    25U
#define WORK_DURATION_NORMAL_SEC  (25U * 60U)
#define BREAK_DURATION_DEMO_SEC   5U
#define BREAK_DURATION_NORMAL_SEC (5U * 60U)

#define BREAK_BLINK_PERIOD_MS     1000U
#define BREAK_BLINK_ON_MS         500U
#define CHIME_DURATION_MS         400U

/* --- Peripherals --- */
#define LCD_I2C_ADDR              0x27U
#define LCD_COLS                  16U
#define LCD_ROWS                  2U
#define UART_BAUD_RATE            115200UL

#endif /* CONFIG_H */
