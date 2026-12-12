#include "DualComet.h"

#include "../ColorMath.h"
#include "../Config.h"
#include "../Frame.h"

namespace {

constexpr uint16_t kHalfRing   = cfg::TOTAL_LEDS / 2;  // 84
constexpr uint16_t kTotalSteps = kHalfRing + cfg::DUAL_COMET_TAIL + cfg::DUAL_COMET_BLOOM_STEPS;  // 144

struct Palette {
    Rgbw cw;
    Rgbw ccw;
    Rgbw clash;
};

constexpr Palette kPalettes[3] = {
    {Rgbw{255, 160, 0, 0},   Rgbw{0, 220, 255, 0},  Rgbw{255, 255, 190, 0}},  // amber + cyan
    {Rgbw{255, 0, 180, 0},   Rgbw{120, 255, 0, 0},  Rgbw{255, 210, 255, 0}},  // magenta + lime
    {Rgbw{255, 220, 0, 0},   Rgbw{90, 60, 255, 0},  Rgbw{255, 230, 180, 0}},  // gold + indigo
};

}  // namespace

void DualComet::begin(const EffectContext& ctx) {
    center_  = cfg::CENTERS[ctx.random(cfg::CENTERS_CNT)];
    palette_ = static_cast<uint8_t>(ctx.random(3));
    step_    = 0;
}

uint16_t DualComet::stepIntervalMs() const { return static_cast<uint16_t>(cfg::DUAL_COMET_STEP_MS); }

bool DualComet::step(Frame& out, const EffectContext& ctx) {
    const uint8_t alpha = fadeAlpha(step_, kTotalSteps, cfg::DUAL_COMET_FADE_STEPS);
    const Palette& pal = kPalettes[palette_];

    const uint16_t farCenter = static_cast<uint16_t>((center_ + kHalfRing) % cfg::TOTAL_LEDS);

    // Comets travel from center_ to farCenter (0..kHalfRing) and let their tails
    // pass through the collision point (up to kHalfRing + tail).
    const int headCw = (static_cast<int>(center_) + static_cast<int>(step_)) % static_cast<int>(cfg::TOTAL_LEDS);
    int headCcw = static_cast<int>(center_) - static_cast<int>(step_);
    while (headCcw < 0) headCcw += cfg::TOTAL_LEDS;

    // Fade comets out after they cross farCenter so they don't loop back.
    uint8_t cometFade = 255;
    if (step_ > kHalfRing) {
        const uint16_t past = static_cast<uint16_t>(step_ - kHalfRing);
        cometFade = (past >= cfg::DUAL_COMET_TAIL)
                        ? 0
                        : static_cast<uint8_t>(255U - static_cast<uint32_t>(past) * 255U / cfg::DUAL_COMET_TAIL);
    }

    // Soft glowing bloom right as the two heads meet at farCenter.
    uint8_t bloomPeak = 0;
    uint16_t bloomRadius = 0;
    constexpr uint16_t kBloomStart = kHalfRing - 4;
    constexpr uint16_t kBloomDur   = cfg::DUAL_COMET_BLOOM_STEPS + 12;
    if (step_ >= kBloomStart && step_ < kBloomStart + kBloomDur) {
        const uint16_t age = static_cast<uint16_t>(step_ - kBloomStart);
        bloomRadius = static_cast<uint16_t>(4U + static_cast<uint32_t>(age) * 18U / kBloomDur);
        if (age < 6) {
            bloomPeak = static_cast<uint8_t>(static_cast<uint32_t>(age + 1) * 255U / 6U);
        } else {
            bloomPeak = static_cast<uint8_t>(255U - static_cast<uint32_t>(age - 6) * 255U / (kBloomDur - 6));
        }
    }

    for (uint16_t i = 0; i < cfg::TOTAL_LEDS; ++i) {
        if (alpha == 0) {
            out[i] = ctx.base;
            continue;
        }

        uint8_t wCw = 0;
        uint8_t wCcw = 0;
        if (cometFade > 0) {
            int dCw = headCw - static_cast<int>(i);
            if (dCw < 0) dCw += cfg::TOTAL_LEDS;
            if (dCw < static_cast<int>(cfg::DUAL_COMET_TAIL) && dCw <= static_cast<int>(step_)) {
                const uint16_t back = static_cast<uint16_t>(cfg::DUAL_COMET_TAIL - dCw);
                wCw = scale8(static_cast<uint8_t>(255UL * back / cfg::DUAL_COMET_TAIL), cometFade);
            }

            int dCcw = static_cast<int>(i) - headCcw;
            if (dCcw < 0) dCcw += cfg::TOTAL_LEDS;
            if (dCcw < static_cast<int>(cfg::DUAL_COMET_TAIL) && dCcw <= static_cast<int>(step_)) {
                const uint16_t back = static_cast<uint16_t>(cfg::DUAL_COMET_TAIL - dCcw);
                wCcw = scale8(static_cast<uint8_t>(255UL * back / cfg::DUAL_COMET_TAIL), cometFade);
            }
        }

        uint8_t wBloom = 0;
        if (bloomPeak > 0 && bloomRadius > 0) {
            const uint16_t dFar = ringDist(i, farCenter);
            if (dFar < bloomRadius) {
                const uint8_t radial = static_cast<uint8_t>(255U - static_cast<uint32_t>(dFar) * 255U / bloomRadius);
                wBloom = scale8(radial, bloomPeak);
            }
        }

        uint8_t peak = wCw;
        if (wCcw > peak) peak = wCcw;
        if (wBloom > peak) peak = wBloom;

        const uint32_t sum = static_cast<uint32_t>(wCw) + wCcw + wBloom;
        if (sum == 0) {
            out[i] = ctx.base;
            continue;
        }

        const Rgbw accent{
            static_cast<uint8_t>((pal.cw.r * wCw + pal.ccw.r * wCcw + pal.clash.r * wBloom) / sum),
            static_cast<uint8_t>((pal.cw.g * wCw + pal.ccw.g * wCcw + pal.clash.g * wBloom) / sum),
            static_cast<uint8_t>((pal.cw.b * wCw + pal.ccw.b * wCcw + pal.clash.b * wBloom) / sum),
            0,
        };
        out[i] = lerp(ctx.base, accent, cie8(scale8(peak, alpha)));
    }

    ++step_;
    return step_ <= kTotalSteps;
}
