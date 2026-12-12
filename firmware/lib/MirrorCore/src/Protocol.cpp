// Task 6: Protocol implementation (ARCHITECTURE.md sections 5.2, 5.3, 8.1).
#include "Protocol.h"

#include <ArduinoJson.h>

#include <cmath>
#include <cstring>
#include <strings.h>

#include "Config.h"
#include "effects/EffectRegistry.h"

namespace {

int16_t clampByte(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return static_cast<int16_t>(v);
}

bool isAsciiSpace(uint8_t c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Accepts JSON integers and finite floating-point numbers (e.g. 128.0 from
// Node-RED / HA templates), rejecting booleans, strings, nulls and NaN/Inf.
void parseByteField(JsonVariant v, int16_t& out) {
    if (v.is<bool>()) return;
    if (v.is<int>()) {
        out = clampByte(v.as<int>());
        return;
    }
    if (v.is<double>()) {
        const double d = v.as<double>();
        if (!std::isfinite(d) || d < -10000.0 || d > 10000.0) return;
        if (d <= 0.0) {
            out = 0;
        } else if (d >= 255.0) {
            out = 255;
        } else {
            out = static_cast<int16_t>(std::lround(d));
        }
    }
}

}  // namespace

bool parseSwitch(const uint8_t* payload, size_t len, bool& out) {
    size_t begin = 0;
    while (begin < len && isAsciiSpace(payload[begin])) ++begin;
    while (len > begin && isAsciiSpace(payload[len - 1])) --len;
    const size_t trimmed = len - begin;

    char buf[8];  // longest accepted token is "false" (5 chars) + NUL
    if (trimmed == 0 || trimmed >= sizeof(buf)) return false;
    std::memcpy(buf, payload + begin, trimmed);
    buf[trimmed] = '\0';

    if (strcasecmp(buf, "ON") == 0 || strcasecmp(buf, "1") == 0 || strcasecmp(buf, "TRUE") == 0) {
        out = true;
        return true;
    }
    if (strcasecmp(buf, "OFF") == 0 || strcasecmp(buf, "0") == 0 || strcasecmp(buf, "FALSE") == 0) {
        out = false;
        return true;
    }
    return false;
}

bool parseLight(const uint8_t* payload, size_t len, LightCommand& out) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload, len);
    if (err) return false;
    if (!doc.is<JsonObject>()) return false;

    JsonVariant stateV = doc["state"];
    if (stateV.is<const char*>()) {
        const char* s = stateV.as<const char*>();
        if (strcasecmp(s, "ON") == 0) {
            out.state = 1;
        } else if (strcasecmp(s, "OFF") == 0) {
            out.state = 0;
        }
        // else: field ignored, out.state stays at whatever it was (-1 default).
    }

    parseByteField(doc["brightness"], out.brightness);

    JsonVariant colorV = doc["color"];
    if (colorV.is<JsonObject>()) {
        JsonObject color = colorV.as<JsonObject>();
        parseByteField(color["r"], out.r);
        parseByteField(color["g"], out.g);
        parseByteField(color["b"], out.b);
    }

    JsonVariant effectV = doc["effect"];
    if (effectV.is<const char*>()) {
        const char* e = effectV.as<const char*>();
        if (std::strcmp(e, "solid") == 0) {
            out.effect = EffectRequest::Solid;
        } else if (std::strcmp(e, "makeup") == 0) {
            out.effect = EffectRequest::Makeup;
        } else if (std::strcmp(e, "random") == 0) {
            out.effect = EffectRequest::Random;
        } else {
            const EffectId id = effectIdFromName(e);
            if (id != EffectId::None) {
                out.effect   = EffectRequest::Temporary;
                out.effectId = id;
            }
            // else: unknown name -> field ignored
        }
    }

    return true;
}

bool toCommand(Route route, const uint8_t* payload, size_t len, Command& out) {
    switch (route) {
        case Route::Light:
            out.type = CommandType::Light;
            return parseLight(payload, len, out.light);
        case Route::Automation:
            out.type = CommandType::Automation;
            return parseSwitch(payload, len, out.flag);
        case Route::Makeup:
            out.type = CommandType::Makeup;
            return parseSwitch(payload, len, out.flag);
        case Route::NightMode:
            out.type = CommandType::NightMode;
            return parseSwitch(payload, len, out.flag);
        case Route::Glitch:
            out.type = CommandType::Glitch;
            return parseSwitch(payload, len, out.flag);
        case Route::Effect:
            out.type = CommandType::RandomEffect;
            return true;  // any payload, even empty
        case Route::Unknown:
            break;
    }
    return false;
}

const char* resetReasonName(uint8_t code) {
    switch (code) {  // esp_reset_reason_t (ESP-IDF 4.4)
        case 1:  return "POWERON";
        case 2:  return "EXT";
        case 3:  return "SW";
        case 4:  return "PANIC";
        case 5:  return "INT_WDT";
        case 6:  return "TASK_WDT";
        case 7:  return "WDT";
        case 8:  return "DEEPSLEEP";
        case 9:  return "BROWNOUT";
        case 10: return "SDIO";
        default: return "UNKNOWN";
    }
}

namespace {
ArduinoJson::Allocator* heapOr(ArduinoJson::Allocator* alloc) {
    return alloc != nullptr ? alloc : ArduinoJson::detail::DefaultAllocator::instance();
}
}  // namespace

size_t buildDiagJson(const DiagInfo& d, char* buf, size_t cap, ArduinoJson::Allocator* alloc) {
    JsonDocument doc(heapOr(alloc));
    doc["uptime_s"]      = d.uptimeS;
    doc["rssi"]          = d.rssi;
    doc["reset_reason"]  = resetReasonName(d.resetReason);
    doc["free_heap"]     = d.freeHeap;
    doc["min_free_heap"] = d.minFreeHeap;
    doc["max_alloc_heap"] = d.maxAllocHeap;
    const char* lastEffect = effectName(d.lastEffect);  // nullptr for None
    doc["last_effect"] = (lastEffect != nullptr) ? lastEffect : "none";
    doc["fw"]            = cfg::FW_VERSION;
    if (doc.overflowed()) return 0;  // out of memory: fields were dropped
    if (measureJson(doc) >= cap) return 0;
    return serializeJson(doc, buf, cap);
}

size_t buildStateJson(const StateSnapshot& s, char* buf, size_t cap, ArduinoJson::Allocator* alloc) {
    JsonDocument doc(heapOr(alloc));
    doc["state"] = s.on ? "ON" : "OFF";
    doc["brightness"] = s.brightness;
    doc["color_mode"] = "rgb";

    JsonObject color = doc["color"].to<JsonObject>();
    color["r"] = s.r;
    color["g"] = s.g;
    color["b"] = s.b;

    const char* runningEffect = effectName(s.effect);  // nullptr for None
    doc["effect"] = (runningEffect != nullptr) ? runningEffect : baseModeName(s.base);

    doc["automation"] = s.automation ? "ON" : "OFF";
    doc["night_mode"] = s.nightMode ? "ON" : "OFF";
    doc["glitch"] = s.glitch ? "ON" : "OFF";
    doc["fw"] = cfg::FW_VERSION;
    doc["brightness_pct"] = static_cast<int>(s.brightness) * 100 / 255;
    doc["moveDetection"] = s.automation ? "ON" : "OFF";  // legacy, == automation
    doc["makeup"] = (s.base == BaseMode::Makeup) ? "ON" : "OFF";

    // Out of memory: ArduinoJson dropped fields and would still serialise
    // the rest (e.g. "{}"), which would go out retained as <base>/state.
    if (doc.overflowed()) return 0;
    if (measureJson(doc) >= cap) return 0;
    return serializeJson(doc, buf, cap);
}

bool stateJsonDiffers(const StateSnapshot& a, const StateSnapshot& b) {
    StateSnapshot aStateOnly = a;
    aStateOnly.pir = b.pir;                // pir goes out on pir/state
    aStateOnly.lastEffect = b.lastEffect;  // lastEffect goes out on diag
    return !(aStateOnly == b);
}
