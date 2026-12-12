// Task 1: compile-time configuration for the Smart Mirror firmware.
// Pure C++, no Arduino/FreeRTOS dependency (see global constraints).
#pragma once

#include <cstddef>
#include <cstdint>

namespace cfg {

// --- Feature switches (v1.8.0) ----------------------------------------------
// Set any flag to false to disable an effect or power animation completely
// (removed from random selection and ignored in commands).
constexpr bool ENABLE_EFFECT_DARK       = true;
constexpr bool ENABLE_EFFECT_RAINBOW    = true;
constexpr bool ENABLE_EFFECT_WAVE       = true;
constexpr bool ENABLE_EFFECT_COMET      = true;
constexpr bool ENABLE_EFFECT_AURORA     = true;
constexpr bool ENABLE_EFFECT_PRISM      = true;
constexpr bool ENABLE_EFFECT_DUAL_COMET = true;
constexpr bool ENABLE_EFFECT_RIPPLES    = true;

constexpr bool ENABLE_POWER_ANIM_SLIDE    = true;
constexpr bool ENABLE_POWER_ANIM_SEGMENTS = true;
constexpr bool ENABLE_POWER_ANIM_CURTAIN  = true;
static_assert(ENABLE_POWER_ANIM_SLIDE || ENABLE_POWER_ANIM_SEGMENTS || ENABLE_POWER_ANIM_CURTAIN,
              "at least one power animation must be enabled");

// Random-selection weights for temporary effects (when enabled).
constexpr uint16_t WEIGHT_DARK       = 90;
constexpr uint16_t WEIGHT_RAINBOW    = 130;
constexpr uint16_t WEIGHT_WAVE       = 100;
constexpr uint16_t WEIGHT_COMET      = 90;
constexpr uint16_t WEIGHT_AURORA     = 100;
constexpr uint16_t WEIGHT_PRISM      = 100;
constexpr uint16_t WEIGHT_DUAL_COMET = 90;
constexpr uint16_t WEIGHT_RIPPLES    = 90;

// --- Pins -----------------------------------------------------------------
constexpr uint8_t PIN_LED_LEFT   = 4;
constexpr uint8_t PIN_LED_RIGHT  = 5;
constexpr uint8_t PIN_PIR        = 6;
constexpr uint8_t PIN_BUTTON     = 7;
constexpr uint8_t PIN_STATUS_LED = 21;
constexpr uint8_t BTN_PRESSED    = 1;  // digital level HIGH

// --- LEDs / virtual ring ----------------------------------------------------
constexpr uint16_t LEDS_LEFT_CNT  = 66;
constexpr uint16_t LEDS_RIGHT_CNT = 102;
constexpr uint16_t TOTAL_LEDS     = LEDS_LEFT_CNT + LEDS_RIGHT_CNT;  // 168

// --- Snake effect -----------------------------------------------------------
constexpr uint16_t SNAKE_SIZE       = 60;
constexpr uint16_t SNAKE_HEAD_SOLID = 4;
constexpr uint32_t SNAKE_STEP_MS    = 40;
constexpr uint16_t SNAKE_FADE_STEPS = 30;

// --- Wave effect --------------------------------------------------------
constexpr uint16_t WAVE_RADIUS  = 18;
constexpr uint16_t WAVE_CORE    = 3;
constexpr uint32_t WAVE_STEP_MS = 45;

// --- Comet effect (v1.2.0) --------------------------------------------------
// A yellow head with a COMET_TAIL-pixel tail (flux-preserving cross-fade with
// perceptual taper, v1.8.0) travels once around the ring (TOTAL_LEDS + COMET_TAIL steps).
constexpr uint32_t COMET_STEP_MS    = 30;
constexpr uint16_t COMET_TAIL       = 40;
constexpr uint16_t COMET_FADE_STEPS = 20;

// --- Aurora effect (v1.8.0) -------------------------------------------------
// Three wide drifting bands (emerald, cyan, violet) slowly flow over the base.
constexpr uint32_t AURORA_STEP_MS    = 40;
constexpr uint16_t AURORA_STEPS      = 250;  // ~10 s
constexpr uint16_t AURORA_FADE_STEPS = 35;

// --- Prism effect (v1.8.0) --------------------------------------------------
// Chromatic R/G/B refraction glint sweeps once around the ring.
constexpr uint32_t PRISM_STEP_MS    = 30;
constexpr uint16_t PRISM_WIDTH      = 42;
constexpr uint16_t PRISM_FADE_STEPS = 24;

// --- Dual Comet effect (v1.8.0) ---------------------------------------------
// Two contrasting comets launch in opposite directions and collide on the far side.
constexpr uint32_t DUAL_COMET_STEP_MS    = 30;
constexpr uint16_t DUAL_COMET_TAIL       = 36;
constexpr uint16_t DUAL_COMET_BLOOM_STEPS = 24;
constexpr uint16_t DUAL_COMET_FADE_STEPS = 16;

// --- Ripples effect (v1.8.0) ------------------------------------------------
// Three staggered coloured ripples expand and fade around the ring.
constexpr uint32_t RIPPLES_STEP_MS    = 35;
constexpr uint16_t RIPPLES_STEPS      = 220;  // ~7.7 s
constexpr uint16_t RIPPLES_MAX_RADIUS = 36;
constexpr uint16_t RIPPLES_BAND_WIDTH = 12;
constexpr uint16_t RIPPLES_FADE_STEPS = 25;

// --- Curtain power animation (v1.8.0) ---------------------------------------
// Opens/closes symmetrically from two opposite centres in SLIDE_MAX_RADIUS steps.
constexpr uint16_t CURTAIN_EDGE = 14;

// --- Slide effect -------------------------------------------------------
// v1.0.1: ~20% slower and ~20% longer soft edge than v27 (28 ms, 9 LEDs):
// 97 steps * 33 ms = ~3.2 s instead of 95 * 28 ms = ~2.7 s. v1.3.2: the edge
// 1.5x longer and even to the eye (CIE 1931). v1.6.0: 1.5x faster than
// 33 ms, so 102 steps * 22 ms = ~2.2 s (plus loop scheduling).
constexpr uint32_t SLIDE_STEP_MS    = 22;
constexpr uint16_t SLIDE_EDGE       = 16;  // 15 lit edge pixels, even to the eye (v1.3.2; v1.0.1: 11)
constexpr uint16_t SLIDE_MAX_RADIUS = TOTAL_LEDS / 2 + SLIDE_EDGE + 2;  // 102

// --- Night-mode confirmation (v1.5.0) ---------------------------------------
// A button hold with the mirror off toggles night mode, and the dark ring
// confirms it in the warm default colour: one soft flash when night mode goes
// on, two quicker ones when it comes off. Each flash is a cosine bump up to
// SIGNAL_LEVEL (perceived brightness).
constexpr uint8_t  SIGNAL_LEVEL        = 77;    // 30 % to the eye
constexpr uint32_t SIGNAL_ON_FLASH_MS  = 1000;  // night mode on: one flash
constexpr uint32_t SIGNAL_OFF_FLASH_MS = 400;   // night mode off: two flashes...
constexpr uint32_t SIGNAL_OFF_GAP_MS   = 200;   // ...this far apart
constexpr uint32_t SIGNAL_STEP_MS      = 20;

// --- Glitch overlay ("neon failure", v1.1.0) -----------------------------
// A random core of GLITCH_LEN_MIN..MAX adjacent pixels flickers in the base
// colour for GLITCH_DURATION_MIN..MAX ms, once every GLITCH_INTERVAL_MIN..MAX
// (random) while the mirror is ON and idle in either base (see Mirror::tick). A soft
// edge of GLITCH_EDGE_MIN..MAX pixels each side fades back to the base in
// even perceived steps (v1.1.1: 2..3 pixels; v1.3.0: 4..6, CIE 1931).
constexpr uint32_t GLITCH_INTERVAL_MIN_MS = 20UL * 1000;
constexpr uint32_t GLITCH_INTERVAL_MAX_MS = 30UL * 1000;
constexpr uint32_t GLITCH_DURATION_MIN_MS = 300;
constexpr uint32_t GLITCH_DURATION_MAX_MS = 600;
constexpr uint8_t  GLITCH_LEN_MIN         = 3;
constexpr uint8_t  GLITCH_LEN_MAX         = 6;
constexpr uint8_t  GLITCH_EDGE_MIN        = 4;
constexpr uint8_t  GLITCH_EDGE_MAX        = 6;
constexpr uint32_t GLITCH_STEP_MS         = 30;

// --- Radial effect start points ------------------------------------------
constexpr uint16_t CENTERS[4] = {9, 51, 93, 134};
constexpr uint8_t  CENTERS_CNT = 4;

// --- Defaults -------------------------------------------------------------
constexpr uint8_t DEFAULT_R          = 255;
constexpr uint8_t DEFAULT_G          = 140;
constexpr uint8_t DEFAULT_B          = 50;
constexpr uint8_t DEFAULT_BRIGHTNESS = 255;

// --- Timers (ms) ------------------------------------------------------------
constexpr uint32_t AUTO_OFF_MS        = 15UL * 60 * 1000;  // 15 min
constexpr uint32_t AUTO_EFFECT_MIN_MS = 60UL * 1000;      // 60 s
constexpr uint32_t AUTO_EFFECT_MAX_MS = 90UL * 1000;      // 90 s (exclusive)
constexpr uint32_t PIR_COOLDOWN_MS    = 15UL * 1000;       // 15 s
constexpr uint32_t PIR_BLACKOUT_MS    = 2UL * 1000;        // 2 s
// A PIR HIGH without a break for this long is stuck: it stops counting as
// activity and stops switching the mirror on until it goes LOW (v1.2.1).
constexpr uint32_t PIR_STUCK_MS       = 60UL * 60 * 1000;  // 60 min

// --- Pre-auto-off warning (v1.2.0) ------------------------------------------
// AUTO_OFF_WARN_MS before auto-off the rendered brightness ramps down to
// WARN_DIM_LEVEL over WARN_FADE_IN_MS; any activity ramps it back over
// WARN_FADE_OUT_MS and restarts the auto-off timer.
constexpr uint32_t AUTO_OFF_WARN_MS = 60UL * 1000;  // 1 min
constexpr uint8_t  WARN_DIM_LEVEL   = 128;          // 50 % to the eye (CIE 1931, v1.3.0) = ~18 % PWM
constexpr uint32_t WARN_FADE_IN_MS  = 2000;
constexpr uint32_t WARN_FADE_OUT_MS = 1000;

// --- Transitions (v1.2.0) ---------------------------------------------------
// Colour/brightness/mode changes from commands and the double click fade
// linearly; button dimming is applied at once (it is already stepped every
// DIM_PERIOD_MS).
constexpr uint32_t TRANSITION_MS      = 500;
constexpr uint32_t TRANSITION_STEP_MS = 20;

// --- Button -----------------------------------------------------------------
constexpr uint32_t CLICK_GAP_MS       = 400;
constexpr uint32_t HOLD_MS            = 500;
constexpr uint32_t DIM_PERIOD_MS      = 30;
constexpr uint8_t  DIM_STEP           = 5;
constexpr uint8_t  DIM_MIN            = 5;
constexpr uint8_t  DIM_MAX            = 255;
// Perceptual button dimming (CIE 1931 lightness, v1.8.0):
// cie8(37) == 5 == DIM_MIN, cie8(255) == 255 == DIM_MAX; ~55 steps * 30 ms ≈ 1.65 s.
constexpr uint8_t  DIM_LIGHTNESS_STEP = 4;
constexpr uint8_t  DIM_LIGHTNESS_MIN  = 37;
// A hold longer than this is a stuck button (moisture on the button or its
// Schmitt trigger): it stops ticking until released (v1.2.1).
constexpr uint32_t HOLD_STUCK_MS      = 60UL * 1000;

// --- Power budget (v1.8.0) --------------------------------------------------
// Software current limiter in LedDriver::show(): keeps total strip current
// inside POWER_BUDGET_MA (leaving headroom for ESP32-S3 + WiFi on a 5 A PSU).
// Makeup (W=255 -> 3360 mA) and default warm RGB (~4398 mA) stay unscaled;
// extreme multi-channel peaks (e.g. pure RGB white ~7560 mA) scale cleanly.
constexpr uint32_t POWER_BUDGET_MA = 4500;
constexpr uint8_t  LED_RGB_CHAN_MA = 15;
constexpr uint8_t  LED_W_CHAN_MA   = 20;

// --- Network ------------------------------------------------------------
// NetWatchdog.h: WiFi down this long -> restart; WiFi up but MQTT down this
// long -> re-join WiFi. Both only after the mirror has been quiet (dark, no
// motion) for RESTART_QUIET_MS — longer than slide-out + PIR cooldown +
// blackout, so a reboot never relights the mirror behind someone leaving.
constexpr uint32_t WATCHDOG_TIMEOUT_MS        = 5UL * 60 * 1000;   // 5 min
constexpr uint32_t MQTT_DOWN_REJOIN_MS        = 30UL * 60 * 1000;  // 30 min
constexpr uint32_t RESTART_QUIET_MS           = 30UL * 1000;       // 30 s
static_assert(RESTART_QUIET_MS > (SLIDE_MAX_RADIUS + 2) * SLIDE_STEP_MS + PIR_COOLDOWN_MS + PIR_BLACKOUT_MS,
              "a reboot must not come before the slide-out, the PIR cooldown and the blackout are over");
constexpr uint32_t TELEMETRY_PERIOD_MS        = 10UL * 1000;      // 10 s
constexpr uint32_t PUBLISH_MIN_INTERVAL_MS    = 250;
constexpr uint16_t MQTT_BUFFER_SIZE           = 512;
constexpr size_t   STATE_JSON_CAP             = 384;
// Diagnostics (v1.2.0): retained <base>/diag, on connect and once a minute.
constexpr uint32_t DIAG_PERIOD_MS             = 60UL * 1000;     // 1 min
constexpr size_t   DIAG_JSON_CAP              = 192;
constexpr uint8_t  WIFI_CONNECT_ATTEMPTS      = 20;
constexpr uint32_t WIFI_ATTEMPT_DELAY_MS      = 500;
// Associated with the AP but no DHCP lease yet: keep waiting this long
// before tearing the attempt down (router reboots can be slow to lease).
constexpr uint32_t WIFI_DHCP_WAIT_MAX_MS      = 60UL * 1000;
constexpr uint32_t MQTT_RETRY_DELAY_MS        = 5000;
constexpr uint32_t NETWORK_TASK_STACK         = 10000;

// PubSubClient waits for CONNACK and for the rest of a packet in a busy loop
// that never lets the Core 0 idle task run. The ESP-IDF task watchdog of the
// Arduino core (CONFIG_ESP_TASK_WDT_TIMEOUT_S = 5, panic) watches that idle
// task, so every such wait must end well before 5 s — the library default of
// 15 s turned a slow broker into a TASK_WDT reboot.
constexpr uint32_t TASK_WDT_TIMEOUT_S         = 5;   // the Arduino core's sdkconfig value
constexpr uint16_t MQTT_SOCKET_TIMEOUT_S      = 3;
constexpr uint16_t MQTT_KEEPALIVE_S           = 15;
static_assert(MQTT_SOCKET_TIMEOUT_S < TASK_WDT_TIMEOUT_S,
              "an MQTT wait must never outlast the task watchdog");

// --- Runtime ------------------------------------------------------------
constexpr uint8_t  CMD_QUEUE_LEN      = 8;
constexpr uint32_t LOOP_IDLE_DELAY_MS = 5;
// Native RMT TX wait timeout per frame (4.1 ms nominal for 102 LEDs).
constexpr uint32_t RMT_TX_TIMEOUT_MS  = 50;
// The current frame is re-sent at least this often even when it has not
// changed: SK6812s keep whatever they last latched, so a frame garbled by
// noise on the data line would otherwise stay until the next change (all
// night on a dark mirror). Re-sending an identical frame is invisible.
constexpr uint32_t FRAME_REFRESH_MS = 2000;
constexpr uint32_t SERIAL_WAIT_MS     = 3000;  // debug build only (main.cpp setup)

// --- Firmware version -----------------------------------------------------
constexpr char FW_VERSION[] = "1.8.0";

}  // namespace cfg
