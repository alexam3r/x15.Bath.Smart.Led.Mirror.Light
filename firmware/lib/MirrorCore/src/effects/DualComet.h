// DualComet effect (v1.8.0): two contrasting comets launch in opposite
// directions from one of the mirror centres and meet on the far side with a
// soft glowing collision bloom.
#pragma once

#include <cstdint>

#include "Effect.h"

class DualComet : public Effect {
public:
    void begin(const EffectContext& ctx) override;
    uint16_t stepIntervalMs() const override;
    bool step(Frame& out, const EffectContext& ctx) override;

private:
    uint16_t step_    = 0;
    uint16_t center_  = 9;
    uint8_t  palette_ = 0;
};
