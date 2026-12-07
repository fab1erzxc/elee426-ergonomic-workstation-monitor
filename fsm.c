#include "fsm.h"
#include "actuators.h"
#include "config.h"
#include <stddef.h>

static uint32_t default_work_duration(bool demo_mode) {
    return demo_mode ? WORK_DURATION_DEMO_SEC : WORK_DURATION_NORMAL_SEC;
}

void fsm_init(SystemContext_t *ctx, bool demo_mode) {
    if (ctx == NULL) {
        return;
    }

    ctx->state = STATE_IDLE;
    ctx->prev_state = STATE_IDLE;
    ctx->demo_mode = demo_mode;
    ctx->timer_remaining_sec = default_work_duration(demo_mode);
    actuators_init_outputs(&ctx->outputs);
}

void fsm_step(SystemContext_t *ctx, const SensorData_t *sensors, uint32_t now_ms) {
    (void)sensors;
    (void)now_ms;
    if (ctx == NULL) {
        return;
    }

    if (ctx->state == STATE_IDLE) {
        ctx->outputs.green_led = true;
        ctx->outputs.red_led = false;
        ctx->outputs.buzzer_active = false;
        ctx->outputs.lcd_backlight = true;
    }
}
