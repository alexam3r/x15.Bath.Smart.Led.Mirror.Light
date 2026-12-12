#include "ColorMath.h"

#include "Frame.h"

uint8_t scale8(uint8_t x, uint8_t k) {
    return ((uint16_t)x * (1 + k)) >> 8;
}

Rgbw scale(Rgbw c, uint8_t k) {
    return Rgbw{scale8(c.r, k), scale8(c.g, k), scale8(c.b, k), scale8(c.w, k)};
}

uint8_t lerp8(uint8_t a, uint8_t b, uint8_t t) {
    return static_cast<uint8_t>(a + (static_cast<int32_t>(b) - a) * t / 255);
}

Rgbw lerp(Rgbw a, Rgbw b, uint8_t t) {
    return Rgbw{lerp8(a.r, b.r, t), lerp8(a.g, b.g, t), lerp8(a.b, b.b, t), lerp8(a.w, b.w, t)};
}

namespace {

// Both CIE 1931 tables, computed at compile time (512 bytes of flash).
struct CieTables {
    uint8_t toPwm[256];
    uint8_t toLightness[256];

    constexpr CieTables() : toPwm{}, toLightness{} {
        for (int p = 0; p < 256; ++p) {
            const double l = p * 100.0 / 255.0;  // lightness, %
            const double f = (l + 16.0) / 116.0;
            const double y = (l <= 8.0) ? l / 903.3 : f * f * f;
            toPwm[p] = static_cast<uint8_t>(y * 255.0 + 0.5);
        }
        int p = 0;
        for (int x = 0; x < 256; ++x) {
            while (toPwm[p] < x) ++p;  // toPwm[255] == 255 stops it
            toLightness[x] = static_cast<uint8_t>(p);
        }
    }
};

constexpr CieTables kCie{};

// Compile-time quarter-wave cosine table (256 bytes of flash, zero runtime float).
// cos8(0) == 255, cos8(64) == 128, cos8(128) == 0, cos8(192) == 128.
// Uses Taylor series of cos(x) over [0, pi/2] (max error < 1e-6).
struct TrigTable {
    uint8_t cosVal[256];

    static constexpr double cosQuarter(double x) {
        const double x2 = x * x;
        return 1.0 - x2 / 2.0 + (x2 * x2) / 24.0 - (x2 * x2 * x2) / 720.0 +
               (x2 * x2 * x2 * x2) / 40320.0 - (x2 * x2 * x2 * x2 * x2) / 3628800.0;
    }

    constexpr TrigTable() : cosVal{} {
        constexpr double kHalfPi = 1.5707963267948966;
        for (int i = 0; i < 256; ++i) {
            double c = 0.0;
            if (i == 64 || i == 192) {
                c = 0.0;
            } else if (i < 64) {
                c = cosQuarter(kHalfPi * i / 64.0);
            } else if (i <= 128) {
                c = -cosQuarter(kHalfPi * (128 - i) / 64.0);
            } else if (i < 192) {
                c = -cosQuarter(kHalfPi * (i - 128) / 64.0);
            } else {
                c = cosQuarter(kHalfPi * (256 - i) / 64.0);
            }
            const double scaled = (c + 1.0) * 127.5 + 0.5;
            cosVal[i] = scaled < 0.0 ? 0 : (scaled > 255.0 ? 255 : static_cast<uint8_t>(scaled));
        }
    }
};

constexpr TrigTable kTrig{};

}  // namespace

uint8_t cie8(uint8_t lightness) { return kCie.toPwm[lightness]; }

uint8_t lightness8(uint8_t pwm) { return kCie.toLightness[pwm]; }

uint8_t cos8(uint8_t phase) { return kTrig.cosVal[phase]; }

uint8_t sin8(uint8_t phase) { return kTrig.cosVal[static_cast<uint8_t>(phase - 64u)]; }

uint8_t lerp8Perceptual(uint8_t a, uint8_t b, uint8_t t) {
    if (t == 0) return a;
    if (t == 255) return b;
    return cie8(lerp8(lightness8(a), lightness8(b), t));
}

Rgbw lerpPerceptual(Rgbw a, Rgbw b, uint8_t t) {
    return Rgbw{lerp8Perceptual(a.r, b.r, t), lerp8Perceptual(a.g, b.g, t), lerp8Perceptual(a.b, b.b, t),
                lerp8Perceptual(a.w, b.w, t)};
}

Rgbw hsv(uint16_t hue) {
    // Bit-exact port of Adafruit_NeoPixel::ColorHSV(hue, sat, val) with
    // sat = 255, val = 255 hardcoded (the only path MirrorCore needs).
    // Source: firmware/.pio/libdeps/esp32-s3-zero/Adafruit NeoPixel/
    // Adafruit_NeoPixel.cpp.

    // Remap 0-65535 to 0-1529, red centered on the rollover.
    uint16_t h = (uint16_t)(((uint32_t)hue * 1530UL + 32768UL) / 65536UL);

    uint8_t r, g, b;
    if (h < 510) {  // Red to Green-1
        b = 0;
        if (h < 255) {
            r = 255;
            g = (uint8_t)h;
        } else {
            r = (uint8_t)(510 - h);
            g = 255;
        }
    } else if (h < 1020) {  // Green to Blue-1
        r = 0;
        if (h < 765) {
            g = 255;
            b = (uint8_t)(h - 510);
        } else {
            g = (uint8_t)(1020 - h);
            b = 255;
        }
    } else if (h < 1530) {  // Blue to Red-1
        g = 0;
        if (h < 1275) {
            r = (uint8_t)(h - 1020);
            b = 255;
        } else {
            r = 255;
            b = (uint8_t)(1530 - h);
        }
    } else {  // Last 0.5 red
        r = 255;
        g = 0;
        b = 0;
    }

    // Apply saturation/value exactly as Adafruit does, with sat = val = 255.
    const uint32_t v1 = 1 + 255;    // 256
    const uint16_t s1 = 1 + 255;    // 256
    const uint8_t  s2 = 255 - 255;  // 0

    uint32_t rr = ((((uint32_t)r * s1) >> 8) + s2) * v1;
    uint32_t gg = ((((uint32_t)g * s1) >> 8) + s2) * v1;
    uint32_t bb = ((((uint32_t)b * s1) >> 8) + s2) * v1;

    Rgbw out;
    out.r = (uint8_t)((rr & 0xff00u) >> 8);
    out.g = (uint8_t)((gg & 0xff00u) >> 8);
    out.b = (uint8_t)(bb >> 8);
    out.w = 0;
    return out;
}

uint32_t packColor(Rgbw c) {
    return ((uint32_t)c.w << 24) | ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b;
}

uint8_t powerLimitScale(const Frame& f, uint32_t budgetMa, uint8_t rgbChanMa, uint8_t wChanMa) {
    if (budgetMa == 0) return 0;
    uint32_t totalMa255 = 0;
    for (uint16_t i = 0; i < Frame::kSize; ++i) {
        const Rgbw p = f[i];
        const uint32_t rgbSum = static_cast<uint32_t>(p.r) + p.g + p.b;
        totalMa255 += rgbSum * rgbChanMa + static_cast<uint32_t>(p.w) * wChanMa;
    }
    const uint64_t limitMa255 = static_cast<uint64_t>(budgetMa) * 255ULL;
    if (totalMa255 <= limitMa255) return 255;
    // scale8(x, k) = (x * (k + 1)) >> 8 <= x * (k + 1) / 256.
    // Pick the largest k such that (k + 1) / 256 <= limitMa255 / totalMa255.
    const uint64_t kPlusOne = (limitMa255 * 256ULL) / totalMa255;
    if (kPlusOne == 0) return 0;
    if (kPlusOne >= 256ULL) return 255;
    return static_cast<uint8_t>(kPlusOne - 1ULL);
}
