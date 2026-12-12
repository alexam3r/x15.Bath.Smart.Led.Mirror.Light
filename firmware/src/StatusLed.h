// StatusLed (v1.8.0): single WS2812B status LED on GPIO 21 (Core 0 only)
// using its own dedicated RMT_CHANNEL_2 — zero contention with LedDriver.
#pragma once

#include <cstdint>

#include "Config.h"
#include "RmtLed.h"

class StatusLed {
public:
    bool begin();
    void set(uint8_t r, uint8_t g, uint8_t b);

private:
    RmtLed  rmt_;
    uint8_t buf_[3]{};
    int64_t lastTxEndUs_ = 0;
};
