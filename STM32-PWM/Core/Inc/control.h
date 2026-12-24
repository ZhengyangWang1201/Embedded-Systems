#ifndef CONTROL_H
#define CONTROL_H
#include <stdint.h>
#define PERIOD 16000u
typedef struct {
    uint32_t enabled, automatic, phase, held, stable, count;
} Control;

static inline uint32_t manual_ccr(uint32_t adc) {
    return (adc * PERIOD + 2047u) / 4095u;
}

// Called every millisecond. Toggle power on release only for a short press.
static inline uint32_t step(Control *s, uint32_t pressed, uint32_t adc) {
    if (pressed == s->stable) s->count = 0;
    else if (++s->count >= 25) {
        s->count = 0;
        s->stable = pressed;
        if (pressed) s->held = 0;
        // 短按松开时切换亮灭
        else if (s->held < 1000) s->enabled ^= 1;
    }
    // 长按 1 秒切换手动和呼吸模式
    if (s->stable && s->held < 1000 && ++s->held == 1000) {
        s->automatic ^= 1;
        s->phase = 0;
    }
    if (!s->enabled) return 0;
    if (!s->automatic) return manual_ccr(adc);
    // 呼吸灯：2 秒渐亮，2 秒渐暗
    uint32_t t = s->phase;
    if (++s->phase == 4000) s->phase = 0;
    return (t <= 2000 ? t : 4000 - t) * (PERIOD / 2000);
}
#endif
