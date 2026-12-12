#include "CurtainAnimation.h"

#include "../Frame.h"

namespace {

constexpr int32_t kScale    = 16;  // fixed-point sub-pixel precision
constexpr int32_t kMaxDist  = static_cast<int32_t>(cfg::TOTAL_LEDS / 4) * kScale;  // 42 * 16 = 672
constexpr int32_t kEdgeSpan = static_cast<int32_t>(cfg::CURTAIN_EDGE) * kScale;    // 14 * 16 = 224
constexpr int32_t kMaxFront = kMaxDist + kEdgeSpan;                                // 896

}  // namespace

void CurtainAnimation::pickAxis(RandomFn rnd) {
    // Opposite pairs of CENTERS: {9, 93} or {51, 134} (84 LEDs apart).
    const uint8_t axis = static_cast<uint8_t>(rnd(2));
    centerA_ = cfg::CENTERS[axis];
    centerB_ = cfg::CENTERS[axis + 2];
}

void CurtainAnimation::startOn(RandomFn rnd) {
    pickAxis(rnd);
    progress_  = 0;
    turningOn_ = true;
}

void CurtainAnimation::startOff(RandomFn rnd) {
    pickAxis(rnd);
    progress_  = static_cast<int16_t>(cfg::SLIDE_MAX_RADIUS);
    turningOn_ = false;
}

void CurtainAnimation::startOff() {
    turningOn_ = false;
    if (progress_ >= static_cast<int16_t>(cfg::SLIDE_MAX_RADIUS) || progress_ < 0) {
        progress_ = static_cast<int16_t>(cfg::SLIDE_MAX_RADIUS);
    }
}

void CurtainAnimation::reverseToOn() { turningOn_ = true; }

bool CurtainAnimation::step(Frame& out, Rgbw base) {
    out.clear();

    const int32_t clamped = progress_ > static_cast<int16_t>(cfg::SLIDE_MAX_RADIUS - 1)
                                ? static_cast<int32_t>(cfg::SLIDE_MAX_RADIUS - 1)
                                : (progress_ < 0 ? 0 : static_cast<int32_t>(progress_));
    const int32_t front = clamped * kMaxFront / static_cast<int32_t>(cfg::SLIDE_MAX_RADIUS - 1);

    for (uint16_t i = 0; i < cfg::TOTAL_LEDS; ++i) {
        const uint16_t dA = ringDist(i, centerA_);
        const uint16_t dB = ringDist(i, centerB_);
        const int32_t dScaled = static_cast<int32_t>(dA < dB ? dA : dB) * kScale;

        if (dScaled >= front) continue;
        const int32_t inside = front - dScaled;
        const uint8_t edgeFade =
            (inside >= kEdgeSpan) ? 255 : cie8(static_cast<uint8_t>(inside * 255 / kEdgeSpan));
        if (edgeFade > 0) out[i] = scale(base, edgeFade);
    }

    progress_ += turningOn_ ? 1 : -1;
    const bool finished = turningOn_ ? (progress_ >= static_cast<int16_t>(cfg::SLIDE_MAX_RADIUS))
                                     : (progress_ < 0);
    if (finished && !turningOn_) out.clear();
    return !finished;
}
