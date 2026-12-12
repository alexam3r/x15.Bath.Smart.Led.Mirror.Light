// Ripples effect (v1.8.0): three staggered coloured ripples expand and fade
// like water droplets around the ring.
#pragma once

#include <cstdint>

#include "Effect.h"

class Ripples : public Effect {
public:
    void begin(const EffectContext& ctx) override;
    uint16_t stepIntervalMs() const override;
    bool step(Frame& out, const EffectContext& ctx) override;

private:
    static constexpr uint8_t kCount = 3;
    struct Ripple {
        uint16_t origin;
        uint16_t startStep;
        uint8_t  colorIdx;
    };
    uint16_t step_ = 0;
    Ripple   ripples_[kCount]{};
};
