#include "Ripples.h"

#include "../ColorMath.h"
#include "../Config.h"
#include "../Frame.h"

namespace {

constexpr uint16_t kLifeSteps = 115;
constexpr uint16_t kScale     = 16;  // sub-pixel fixed point for smooth expansion

constexpr Rgbw kColors[3] = {
    Rgbw{0, 210, 255, 0},   // aquamarine
    Rgbw{0, 255, 160, 0},   // seafoam teal
    Rgbw{255, 190, 40, 0},  // warm gold
};

}  // namespace

void Ripples::begin(const EffectContext& ctx) {
    step_ = 0;
    for (uint8_t r = 0; r < kCount; ++r) {
        ripples_[r].origin    = static_cast<uint16_t>(ctx.random(cfg::TOTAL_LEDS));
        ripples_[r].startStep = static_cast<uint16_t>(r * 48U);  // 0, 48, 96 -> last ends at 211 <= 220
        ripples_[r].colorIdx  = static_cast<uint8_t>(ctx.random(3));
    }
}

uint16_t Ripples::stepIntervalMs() const { return static_cast<uint16_t>(cfg::RIPPLES_STEP_MS); }

bool Ripples::step(Frame& out, const EffectContext& ctx) {
    const uint8_t alpha = fadeAlpha(step_, cfg::RIPPLES_STEPS, cfg::RIPPLES_FADE_STEPS);
    const int halfBand = static_cast<int>((cfg::RIPPLES_BAND_WIDTH / 2) * kScale);

    // Precompute per-ripple radius and envelope for this frame.
    int radiusScaled[kCount]{};
    uint8_t env[kCount]{};
    for (uint8_t r = 0; r < kCount; ++r) {
        if (step_ < ripples_[r].startStep) continue;
        const uint16_t age = static_cast<uint16_t>(step_ - ripples_[r].startStep);
        if (age >= kLifeSteps) continue;
        radiusScaled[r] = static_cast<int>(static_cast<uint32_t>(age) * cfg::RIPPLES_MAX_RADIUS * kScale / kLifeSteps);
        if (age < 12) {
            env[r] = static_cast<uint8_t>(static_cast<uint32_t>(age + 1) * 255U / 12U);
        } else {
            env[r] = static_cast<uint8_t>(255U - static_cast<uint32_t>(age - 12) * 255U / (kLifeSteps - 12));
        }
    }

    for (uint16_t i = 0; i < cfg::TOTAL_LEDS; ++i) {
        if (alpha == 0) {
            out[i] = ctx.base;
            continue;
        }
        uint32_t sum = 0;
        uint32_t rAcc = 0, gAcc = 0, bAcc = 0;
        uint8_t peak = 0;

        for (uint8_t r = 0; r < kCount; ++r) {
            if (env[r] == 0) continue;
            const int dScaled = static_cast<int>(ringDist(i, ripples_[r].origin)) * kScale;
            int delta = dScaled - radiusScaled[r];
            if (delta < 0) delta = -delta;
            if (delta >= halfBand) continue;
            const uint8_t crest = static_cast<uint8_t>(255U - static_cast<uint32_t>(delta) * 255U / halfBand);
            const uint8_t w = scale8(crest, env[r]);
            if (w == 0) continue;
            if (w > peak) peak = w;
            sum += w;
            const Rgbw c = kColors[ripples_[r].colorIdx];
            rAcc += static_cast<uint32_t>(c.r) * w;
            gAcc += static_cast<uint32_t>(c.g) * w;
            bAcc += static_cast<uint32_t>(c.b) * w;
        }

        if (sum == 0) {
            out[i] = ctx.base;
            continue;
        }

        const Rgbw accent{
            static_cast<uint8_t>(rAcc / sum),
            static_cast<uint8_t>(gAcc / sum),
            static_cast<uint8_t>(bAcc / sum),
            0,
        };
        out[i] = lerp(ctx.base, accent, cie8(scale8(peak, alpha)));
    }

    ++step_;
    return step_ <= cfg::RIPPLES_STEPS;
}
