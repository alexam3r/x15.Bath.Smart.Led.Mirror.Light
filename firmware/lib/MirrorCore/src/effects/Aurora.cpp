#include "Aurora.h"

#include "../ColorMath.h"
#include "../Config.h"
#include "../Frame.h"

namespace {

constexpr Rgbw kEmerald{0, 255, 90, 0};
constexpr Rgbw kCyan{0, 190, 255, 0};
constexpr Rgbw kViolet{160, 0, 255, 0};

// Turns a 0..255 sine wave into a soft ribbon lobe (~40 % duty), leaving clean
// base-colour breathing room between aurora bands.
uint8_t ribbonLobe(uint8_t wave) {
    constexpr uint8_t kFloor = 115;
    if (wave <= kFloor) return 0;
    return static_cast<uint8_t>(static_cast<uint32_t>(wave - kFloor) * 255U / (255U - kFloor));
}

}  // namespace

void Aurora::begin(const EffectContext& ctx) {
    step_   = 0;
    phase0_ = static_cast<uint8_t>(ctx.random(256));
    phase1_ = static_cast<uint8_t>(ctx.random(256));
    phase2_ = static_cast<uint8_t>(ctx.random(256));
}

uint16_t Aurora::stepIntervalMs() const { return static_cast<uint16_t>(cfg::AURORA_STEP_MS); }

bool Aurora::step(Frame& out, const EffectContext& ctx) {
    const uint8_t alpha = fadeAlpha(step_, cfg::AURORA_STEPS, cfg::AURORA_FADE_STEPS);

    const uint8_t p0 = static_cast<uint8_t>(phase0_ + step_ * 2U);
    const uint8_t p1 = static_cast<uint8_t>(phase1_ - step_ * 3U);
    const uint8_t p2 = static_cast<uint8_t>(phase2_ + step_);

    for (uint16_t i = 0; i < cfg::TOTAL_LEDS; ++i) {
        if (alpha == 0) {
            out[i] = ctx.base;
            continue;
        }
        // 2, 3, and 2 spatial cycles around the 168-LED ring -> ~35..45 LED ribbons.
        const uint8_t s2 = static_cast<uint8_t>(static_cast<uint32_t>(i) * 512U / cfg::TOTAL_LEDS);
        const uint8_t s3 = static_cast<uint8_t>(static_cast<uint32_t>(i) * 768U / cfg::TOTAL_LEDS);

        const uint8_t w0 = ribbonLobe(sin8(static_cast<uint8_t>(s2 + p0)));
        const uint8_t w1 = ribbonLobe(sin8(static_cast<uint8_t>(s3 + p1)));
        const uint8_t w2 = ribbonLobe(sin8(static_cast<uint8_t>(s2 + p2 + 128U)));

        uint8_t peak = w0;
        if (w1 > peak) peak = w1;
        if (w2 > peak) peak = w2;

        if (peak == 0) {
            out[i] = ctx.base;
            continue;
        }

        const uint32_t rRaw = kEmerald.r * w0 + kCyan.r * w1 + kViolet.r * w2;
        const uint32_t gRaw = kEmerald.g * w0 + kCyan.g * w1 + kViolet.g * w2;
        const uint32_t bRaw = kEmerald.b * w0 + kCyan.b * w1 + kViolet.b * w2;
        uint32_t maxRaw = rRaw;
        if (gRaw > maxRaw) maxRaw = gRaw;
        if (bRaw > maxRaw) maxRaw = bRaw;
        if (maxRaw == 0) {
            out[i] = ctx.base;
            continue;
        }
        // Normalize overlapping ribbons to full saturation so overlaps glow instead of muddying.
        const Rgbw aurora{
            static_cast<uint8_t>(rRaw * 255U / maxRaw),
            static_cast<uint8_t>(gRaw * 255U / maxRaw),
            static_cast<uint8_t>(bRaw * 255U / maxRaw),
            0,
        };
        out[i] = lerp(ctx.base, aurora, cie8(scale8(peak, alpha)));
    }

    ++step_;
    return step_ <= cfg::AURORA_STEPS;
}
