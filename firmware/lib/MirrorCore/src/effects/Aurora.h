// Aurora effect (v1.8.0): three wide drifting colour bands (emerald, cyan,
// violet) slowly flow over the base colour with flux-preserving cross-fade.
#pragma once

#include <cstdint>

#include "Effect.h"

class Aurora : public Effect {
public:
    void begin(const EffectContext& ctx) override;
    uint16_t stepIntervalMs() const override;
    bool step(Frame& out, const EffectContext& ctx) override;

private:
    uint16_t step_   = 0;
    uint8_t  phase0_ = 0;
    uint8_t  phase1_ = 85;
    uint8_t  phase2_ = 170;
};
