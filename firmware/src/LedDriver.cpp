#include "LedDriver.h"

#include <Arduino.h>
#include <esp_timer.h>

#include "ColorMath.h"

namespace {
constexpr int64_t kLatchUs = 300;  // SK6812 reset pulse >= 80 us (300 us margin)
}  // namespace

bool LedDriver::begin() {
    if (!rmtL_.begin(cfg::PIN_LED_LEFT, RMT_CHANNEL_0)) return false;
    if (!rmtR_.begin(cfg::PIN_LED_RIGHT, RMT_CHANNEL_1)) return false;
    Frame dark;
    dark.clear();
    return show(dark);  // dark on boot
}

bool LedDriver::show(const Frame& f) {
    const uint8_t limit = powerLimitScale(f, cfg::POWER_BUDGET_MA, cfg::LED_RGB_CHAN_MA, cfg::LED_W_CHAN_MA);

    for (uint16_t v = 0; v < Frame::kSize; ++v) {
        const PhysicalPixel p = mapVirtual(v);
        const Rgbw c = (limit < 255) ? scale(f[v], limit) : f[v];
        uint8_t* dst = (p.strip == STRIP_RIGHT) ? &bufR_[p.index * 4] : &bufL_[p.index * 4];
        // SK6812 GRBW wire order: G, R, B, W.
        dst[0] = c.g;
        dst[1] = c.r;
        dst[2] = c.b;
        dst[3] = c.w;
    }

    if (lastTxEndUs_ != 0) {
        const int64_t elapsed = esp_timer_get_time() - lastTxEndUs_;
        if (elapsed >= 0 && elapsed < kLatchUs) {
            delayMicroseconds(static_cast<uint32_t>(kLatchUs - elapsed));
        }
    }

    // Parallel TX on two independent hardware RMT channels (~4.1 ms vs ~6.7 ms serial).
    const bool startedL = rmtL_.startTx(bufL_, sizeof(bufL_));
    const bool startedR = rmtR_.startTx(bufR_, sizeof(bufR_));
    const bool doneL = startedL && rmtL_.waitTxDone(cfg::RMT_TX_TIMEOUT_MS);
    const bool doneR = startedR && rmtR_.waitTxDone(cfg::RMT_TX_TIMEOUT_MS);
    lastTxEndUs_ = esp_timer_get_time();
    return doneL && doneR;
}
