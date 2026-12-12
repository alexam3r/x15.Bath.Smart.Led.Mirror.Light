// CurtainAnimation (v1.8.0): reversible power transition that opens/closes
// symmetrically from two opposite centres in SLIDE_MAX_RADIUS steps (same
// duration and reversal contract as SlideAnimation and SegmentedAnimation).
#pragma once

#include <cstdint>

#include "../ColorMath.h"
#include "../Config.h"
#include "Effect.h"

class Frame;

class CurtainAnimation {
public:
    void startOn(RandomFn rnd);
    void startOff(RandomFn rnd);  // fresh full-to-dark pattern
    void startOff();              // reverse an unfinished power-on
    void reverseToOn();
    bool step(Frame& out, Rgbw base);
    bool turningOn() const { return turningOn_; }
    int16_t progress() const { return progress_; }

private:
    void pickAxis(RandomFn rnd);

    uint16_t centerA_  = cfg::CENTERS[0];
    uint16_t centerB_  = cfg::CENTERS[2];
    int16_t  progress_ = 0;
    bool     turningOn_ = true;
};
