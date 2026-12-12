// Prism effect (v1.8.0): chromatic R/G/B refraction flare sweeps one lap
// around the ring over the current base colour.
#pragma once

#include <cstdint>

#include "Effect.h"

class Prism : public Effect {
public:
    void begin(const EffectContext& ctx) override;
    uint16_t stepIntervalMs() const override;
    bool step(Frame& out, const EffectContext& ctx) override;

private:
    uint16_t step_      = 0;
    uint16_t startPos_  = 0;
    int8_t   direction_ = 1;
};
