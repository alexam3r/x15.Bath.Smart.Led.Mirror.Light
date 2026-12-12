// LedDriver (v1.8.0): drives the two physical SK6812 GRBW strips in parallel
// via dedicated ESP-IDF RMT channels (Core 1 only), applying the software
// current limiter (powerLimitScale) before wire packing.
#pragma once

#include <cstdint>

#include "Config.h"
#include "Frame.h"
#include "RmtLed.h"

class LedDriver {
public:
    bool begin();
    bool show(const Frame& f);

private:
    RmtLed  rmtL_;
    RmtLed  rmtR_;
    uint8_t bufL_[cfg::LEDS_LEFT_CNT * 4]{};
    uint8_t bufR_[cfg::LEDS_RIGHT_CNT * 4]{};
    int64_t lastTxEndUs_ = 0;
};
