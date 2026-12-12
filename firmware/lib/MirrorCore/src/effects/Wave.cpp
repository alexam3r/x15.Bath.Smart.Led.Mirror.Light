// Task 4: Wave implementation, ported from v27 processAnimation()
// MODE_EFFECT_WAVE branch and getDarkFactor() (main.cpp @ d4421dd, lines
// 1076-1136 and 1169-1175). Brightness (globalScale) is not applied here —
// Mirror scales the whole frame later.
#include "Wave.h"

#include "../Config.h"
#include "../Frame.h"

namespace {

constexpr int kLimit = cfg::TOTAL_LEDS / 2;  // 84

// Perceived darkness in [0..255]: 255 inside core, linear falloff to 0 past radius.
uint8_t darkFactor8(uint16_t i, uint16_t center) {
    const uint16_t d = ringDist(i, center);
    if (d <= cfg::WAVE_CORE) return 255;
    if (d <= cfg::WAVE_RADIUS) {
        return static_cast<uint8_t>(
            255U - static_cast<uint32_t>(d - cfg::WAVE_CORE) * 255U / (cfg::WAVE_RADIUS - cfg::WAVE_CORE));
    }
    return 0;
}

}  // namespace

void Wave::begin(const EffectContext& ctx) {
    center_ = cfg::CENTERS[ctx.random(cfg::CENTERS_CNT)];
    step_   = 0;
}

uint16_t Wave::stepIntervalMs() const { return static_cast<uint16_t>(cfg::WAVE_STEP_MS); }

bool Wave::step(Frame& out, const EffectContext& ctx) {
    const int eff = (step_ < kLimit) ? static_cast<int>(step_) : kLimit;

    uint8_t fadeOut = 255;
    if (step_ > kLimit) {
        const uint32_t past = static_cast<uint32_t>(step_ - kLimit);
        fadeOut = (past >= cfg::WAVE_RADIUS)
                      ? 0
                      : static_cast<uint8_t>(255U - past * 255U / cfg::WAVE_RADIUS);
    }

    int cw = static_cast<int>(center_) + eff;
    while (cw >= static_cast<int>(cfg::TOTAL_LEDS)) cw -= cfg::TOTAL_LEDS;
    int ccw = static_cast<int>(center_) - eff;
    while (ccw < 0) ccw += cfg::TOTAL_LEDS;

    for (uint16_t i = 0; i < cfg::TOTAL_LEDS; ++i) {
        const uint8_t darkCw  = darkFactor8(i, static_cast<uint16_t>(cw));
        const uint8_t darkCcw = darkFactor8(i, static_cast<uint16_t>(ccw));
        // Rule #6: MAX, never sum. Applied in CIE 1931 perceived lightness (v1.8.0).
        const uint8_t dark = scale8(darkCw > darkCcw ? darkCw : darkCcw, fadeOut);
        out[i] = scale(ctx.base, cie8(static_cast<uint8_t>(255 - dark)));
    }

    ++step_;
    return step_ <= (kLimit + cfg::WAVE_RADIUS);
}
