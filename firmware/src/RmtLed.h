// Native ESP-IDF 4.4 RMT LED driver (v1.8.0): replaces Adafruit_NeoPixel and
// RmtLock. Each strip owns a dedicated hardware RMT TX channel installed once
// at startup (never torn down per frame), eliminating the R12 driver-uninstall
// race and allowing the left and right strips to transmit in parallel.
#pragma once

#include <cstddef>
#include <cstdint>
#include <driver/rmt.h>

class RmtLed {
public:
    bool begin(uint8_t pin, rmt_channel_t channel);
    bool startTx(const uint8_t* data, size_t len);
    bool waitTxDone(uint32_t timeoutMs);

private:
    rmt_channel_t channel_ = RMT_CHANNEL_0;
    bool          ready_   = false;
};
