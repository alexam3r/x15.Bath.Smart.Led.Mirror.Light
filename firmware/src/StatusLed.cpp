#include "StatusLed.h"

#include <Arduino.h>
#include <esp_timer.h>

namespace {
constexpr int64_t  kLatchUs    = 300;
constexpr uint32_t kTxTimeoutMs = 20;
}  // namespace

bool StatusLed::begin() {
    if (!rmt_.begin(cfg::PIN_STATUS_LED, RMT_CHANNEL_2)) return false;
    set(0, 0, 0);
    return true;
}

void StatusLed::set(uint8_t r, uint8_t g, uint8_t b) {
    // WS2812B GRB wire order.
    buf_[0] = g;
    buf_[1] = r;
    buf_[2] = b;

    if (lastTxEndUs_ != 0) {
        const int64_t elapsed = esp_timer_get_time() - lastTxEndUs_;
        if (elapsed >= 0 && elapsed < kLatchUs) {
            delayMicroseconds(static_cast<uint32_t>(kLatchUs - elapsed));
        }
    }

    if (rmt_.startTx(buf_, sizeof(buf_))) {
        rmt_.waitTxDone(kTxTimeoutMs);
    }
    lastTxEndUs_ = esp_timer_get_time();
}
