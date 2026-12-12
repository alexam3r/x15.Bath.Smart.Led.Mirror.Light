#include "Prism.h"

#include "../ColorMath.h"
#include "../Config.h"
#include "../Frame.h"

namespace {

constexpr uint16_t kTotalSteps = cfg::TOTAL_LEDS + cfg::PRISM_WIDTH;
constexpr int kLobeOffset = 7;   // separation between R, G, and B spectral peaks
constexpr int kLobeHalf   = 14;  // half-width of each spectral band

uint8_t bandWeight(int signedDist, int centerOffset) {
    int d = signedDist - centerOffset;
    if (d < 0) d = -d;
    if (d >= kLobeHalf) return 0;
    return static_cast<uint8_t>(255U - static_cast<uint32_t>(d) * 255U / kLobeHalf);
}

}  // namespace

void Prism::begin(const EffectContext& ctx) {
    startPos_  = static_cast<uint16_t>(ctx.random(cfg::TOTAL_LEDS));
    direction_ = (ctx.random(2) == 0) ? 1 : -1;
    step_      = 0;
}

uint16_t Prism::stepIntervalMs() const { return static_cast<uint16_t>(cfg::PRISM_STEP_MS); }

bool Prism::step(Frame& out, const EffectContext& ctx) {
    const uint8_t alpha = fadeAlpha(step_, kTotalSteps, cfg::PRISM_FADE_STEPS);

    int center = static_cast<int>(startPos_) + static_cast<int>(step_) * direction_;
    while (center < 0) center += cfg::TOTAL_LEDS;
    while (center >= static_cast<int>(cfg::TOTAL_LEDS)) center -= cfg::TOTAL_LEDS;

    const int halfRing = static_cast<int>(cfg::TOTAL_LEDS / 2);

    for (uint16_t i = 0; i < cfg::TOTAL_LEDS; ++i) {
        if (alpha == 0) {
            out[i] = ctx.base;
            continue;
        }
        int sd = (direction_ == 1) ? (static_cast<int>(i) - center) : (center - static_cast<int>(i));
        if (sd > halfRing) sd -= cfg::TOTAL_LEDS;
        if (sd < -halfRing) sd += cfg::TOTAL_LEDS;

        const uint8_t rL = bandWeight(sd, -kLobeOffset);
        const uint8_t gL = bandWeight(sd, 0);
        const uint8_t bL = bandWeight(sd, kLobeOffset);

        uint8_t env = rL;
        if (gL > env) env = gL;
        if (bL > env) env = bL;

        if (env == 0) {
            out[i] = ctx.base;
            continue;
        }

        const Rgbw prismColor{
            static_cast<uint8_t>(static_cast<uint32_t>(rL) * 255U / env),
            static_cast<uint8_t>(static_cast<uint32_t>(gL) * 255U / env),
            static_cast<uint8_t>(static_cast<uint32_t>(bL) * 255U / env),
            0,
        };
        out[i] = lerp(ctx.base, prismColor, cie8(scale8(env, alpha)));
    }

    ++step_;
    return step_ <= kTotalSteps;
}
