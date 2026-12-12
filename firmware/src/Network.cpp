// NetworkTask (ARCHITECTURE.md 3.4, v1.8.0): runs pinned to Core 0.
// Never touches Mirror, LedDriver or the frame — only Command / StateSnapshot
// cross cmdQueue / snapQueue (rule #2, enforced by the include list below).
// Non-blocking WiFi reconnect, non-blocking status LED flashes, checked MQTT
// publishes, and ArduinoOTA support.
#include "Network.h"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <esp_system.h>
#include <lwip/netdb.h>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include <cstdio>

#include "Config.h"
#include "Log.h"
#include "NetWatchdog.h"
#include "Protocol.h"
#include "StatusLed.h"
#include "Topics.h"
#include "Types.h"
#include "secrets.h"

// Config.h keeps MQTT waits below the task watchdog; make sure its idea of
// the watchdog timeout matches the sdkconfig this core was built with.
static_assert(cfg::TASK_WDT_TIMEOUT_S == CONFIG_ESP_TASK_WDT_TIMEOUT_S,
              "cfg::TASK_WDT_TIMEOUT_S is out of date with the Arduino core's sdkconfig");

namespace network {

namespace {

Topics       topics;
WiFiClient   espClient;
PubSubClient mqtt(espClient);
StatusLed    statusLed;

QueueHandle_t cmdQueueHandle  = nullptr;
QueueHandle_t snapQueueHandle = nullptr;

NetWatchdog   netWatchdog;
StateSnapshot latest;
StateSnapshot lastStatePublished;  // what `<base>/state` last carried (publishChanged()'s diffing)
bool          pending          = false;
uint32_t      lastPublish      = 0;
uint32_t      lastStatePublish = 0;
bool          stackReported    = false;  // stack high-water mark logged once (debug build)

// Non-blocking WiFi / MQTT / OTA / StatusLed timers (v1.8.0).
bool     wifiConnecting   = false;
uint32_t wifiStepAt       = 0;
uint8_t  wifiAttempts     = 0;
bool     dhcpWaiting      = false;  // associated with the AP, waiting for a lease
uint32_t dhcpWaitSince    = 0;
bool     mqttRetryWaiting = false;
uint32_t mqttRetrySince   = 0;
bool     otaStarted       = false;

bool     statusLedTimed = false;
uint32_t statusLedSetAt = 0;
uint32_t statusLedDurMs = 0;

// Last sidecar values actually published, for publishChanged()'s diffing.
bool lastAutomation = false;
bool lastMakeup     = false;
bool lastNightMode  = false;
bool lastPir        = false;
bool lastGlitch     = false;

// Diagnostics (v1.2.0): uptime is counted here in whole seconds so it
// survives the 49.7-day millis() wraparound.
uint32_t uptimeS         = 0;
uint32_t lastUptimeTick  = 0;
uint32_t lastDiagPublish = 0;
uint32_t lastDiagAttempt = 0;
EffectId lastDiagEffect  = EffectId::None;  // last_effect as last published in diag

void setStatusLedSolid(uint8_t r, uint8_t g, uint8_t b) {
    statusLedTimed = false;
    statusLed.set(r, g, b);
}

void flashStatusLed(uint8_t r, uint8_t g, uint8_t b, uint32_t durMs, uint32_t now) {
    statusLed.set(r, g, b);
    statusLedSetAt = now;
    statusLedDurMs = durMs;
    statusLedTimed = true;
}

void tickStatusLed(uint32_t now) {
    if (statusLedTimed && (uint32_t)(now - statusLedSetAt) >= statusLedDurMs) {
        statusLed.set(0, 0, 0);
        statusLedTimed = false;
    }
}

void initOta() {
    ArduinoOTA.setHostname("SmartMirror");
#ifdef OTA_PASS
    ArduinoOTA.setPassword(OTA_PASS);
#endif
    ArduinoOTA.onStart([]() {
        setStatusLedSolid(100, 0, 100);  // purple during OTA update
        MLOG("OTA update started\n");
    });
    ArduinoOTA.onEnd([]() {
        setStatusLedSolid(0, 100, 0);
        MLOG("OTA update finished\n");
    });
    ArduinoOTA.onError([](ota_error_t err) {
        setStatusLedSolid(100, 0, 0);
        MLOG("OTA error %u\n", (unsigned)err);
    });
    ArduinoOTA.begin();
    otaStarted = true;
    MLOG("OTA ready\n");
}

// Resolves MQTT_SERVER (a hostname or an IP literal) with lwIP's
// getaddrinfo(), which runs the lookup in the TCP/IP thread and waits for the
// resolver's own answer.
bool resolveBroker(IPAddress& out) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(MQTT_SERVER, nullptr, &hints, &res) != 0 || res == nullptr) return false;
    out = IPAddress(reinterpret_cast<const sockaddr_in*>(res->ai_addr)->sin_addr.s_addr);
    freeaddrinfo(res);
    return true;
}

// Publishes `<base>/diag` (retain). Returns true only on actual publish.
bool publishDiag() {
    DiagInfo d;
    d.uptimeS      = uptimeS;
    d.rssi         = static_cast<int8_t>(WiFi.RSSI());
    d.resetReason  = static_cast<uint8_t>(esp_reset_reason());
    d.freeHeap     = ESP.getFreeHeap();
    d.minFreeHeap  = ESP.getMinFreeHeap();
    d.maxAllocHeap = ESP.getMaxAllocHeap();
    d.lastEffect   = latest.lastEffect;
    char buf[cfg::DIAG_JSON_CAP];
    if (buildDiagJson(d, buf, sizeof(buf)) == 0) {
        MLOG("diag json did not fit\n");
        return false;
    }
    if (!mqtt.publish(topics.diag, buf, true)) return false;
    lastDiagEffect = d.lastEffect;
    return true;
}

// Publishes `<base>/state` (retain). blink=true — only the 10 s heartbeat —
// triggers a non-blocking 50 ms dim-green status LED flash.
bool publishState(const StateSnapshot& s, bool blink, uint32_t now) {
    char buf[cfg::STATE_JSON_CAP];
    const size_t n = buildStateJson(s, buf, sizeof(buf));
    if (n == 0) {
        MLOG("state json did not fit\n");
        return false;
    }
    if (blink) flashStatusLed(0, 10, 0, 50, now);
    if (!mqtt.publish(topics.state, buf, true)) return false;
    lastStatePublished = s;
    return true;
}

// force=true (publishAll): all sidecars unconditionally.
// force=false (publishChanged): only sidecars whose value changed.
// Caches are updated ONLY when mqtt.publish() succeeds (v1.8.0).
bool publishSidecars(const StateSnapshot& s, bool force) {
    const bool makeup = (s.base == BaseMode::Makeup);
    bool allOk = true;

    if (force || s.automation != lastAutomation) {
        if (mqtt.publish(topics.automationState, s.automation ? "ON" : "OFF", true)) {
            lastAutomation = s.automation;
        } else {
            allOk = false;
        }
    }
    if (force || makeup != lastMakeup) {
        if (mqtt.publish(topics.makeupState, makeup ? "ON" : "OFF", true)) {
            lastMakeup = makeup;
        } else {
            allOk = false;
        }
    }
    if (force || s.nightMode != lastNightMode) {
        if (mqtt.publish(topics.nightModeState, s.nightMode ? "ON" : "OFF", false)) {  // retain=false
            lastNightMode = s.nightMode;
        } else {
            allOk = false;
        }
    }
    if (force || s.pir != lastPir) {
        if (mqtt.publish(topics.pirState, s.pir ? "ON" : "OFF", true)) {
            lastPir = s.pir;
        } else {
            allOk = false;
        }
    }
    if (force || s.glitch != lastGlitch) {
        if (mqtt.publish(topics.glitchState, s.glitch ? "ON" : "OFF", true)) {
            lastGlitch = s.glitch;
        } else {
            allOk = false;
        }
    }
    return allOk;
}

void publishAll(const StateSnapshot& s, uint32_t now) {
    publishState(s, false, now);
    publishSidecars(s, true);
}

// `state` only if a field of its JSON changed — a PIR-only change goes out
// on pir/state alone (Ruling R16).
bool publishChanged(const StateSnapshot& s, uint32_t now) {
    bool ok = true;
    if (stateJsonDiffers(lastStatePublished, s)) {
        ok = publishState(s, false, now) && ok;
    }
    ok = publishSidecars(s, false) && ok;
    return ok;
}

void onMessage(char* topic, uint8_t* payload, unsigned int len) {
    const Route r = routeTopic(topic, MQTT_BASE);
    Command cmd;
    if (toCommand(r, payload, len, cmd)) {
        if (xQueueSend(cmdQueueHandle, &cmd, 0) != pdTRUE) {
            MLOG("cmd queue full, dropped\n");
        }
    } else {
        MLOG("ignored %s\n", topic);
    }
}

void task(void*) {
    // setHostname() before mode(): on Arduino-ESP32 2.0.17, setHostname()
    // only caches the string; mode() pushes it to the netif.
    WiFi.setHostname("SmartMirror");
    WiFi.mode(WIFI_STA);
    topics.init(MQTT_BASE);
    mqtt.setCallback(onMessage);
    mqtt.setBufferSize(cfg::MQTT_BUFFER_SIZE);
    mqtt.setSocketTimeout(cfg::MQTT_SOCKET_TIMEOUT_S);  // < task watchdog, see Config.h
    mqtt.setKeepAlive(cfg::MQTT_KEEPALIVE_S);
    statusLed.begin();

    // main.cpp's setup() already pushed the initial snapshot before
    // creating this task, so the mailbox is guaranteed non-empty here.
    xQueueReceive(snapQueueHandle, &latest, portMAX_DELAY);

    lastUptimeTick = millis();

    for (;;) {
        const uint32_t now = millis();

        // Uptime in whole seconds, counted by difference (wraparound-safe).
        while ((uint32_t)(now - lastUptimeTick) >= 1000) {
            lastUptimeTick += 1000;
            ++uptimeS;
        }

        tickStatusLed(now);

        // Newest snapshot from Core 1, drained every 10 ms even while WiFi or
        // MQTT are offline so NetWatchdog never misses brief mirror activity.
        StateSnapshot incoming;
        if (xQueueReceive(snapQueueHandle, &incoming, 0) == pdTRUE) {
            latest  = incoming;
            pending = true;
        }

        // 1. Watchdog (NetWatchdog.h, v1.2.1): WiFi down 5 min -> restart;
        //    WiFi up but MQTT down 30 min -> re-join WiFi (never a restart).
        //    Both wait until the mirror has been dark with no motion for 30 s.
        const bool wifiUp = (WiFi.status() == WL_CONNECTED);
        const bool quiet  = !latest.on && !latest.pir;
        switch (netWatchdog.update(now, wifiUp, mqtt.connected(), quiet)) {
            case NetAction::Restart:
                MLOG("[%lu] WDG: WiFi down %lu ms, mirror quiet -> ESP.restart()\n",
                     (unsigned long)now, (unsigned long)netWatchdog.wifiDownMs());
                vTaskDelay(pdMS_TO_TICKS(100));  // let Serial flush
                ESP.restart();
                break;
            case NetAction::RejoinWifi:
                MLOG("[%lu] WDG: MQTT down %lu ms with WiFi up -> re-join WiFi\n",
                     (unsigned long)now, (unsigned long)netWatchdog.mqttDownMs());
                mqtt.disconnect();
                WiFi.disconnect();
                wifiConnecting = false;
                dhcpWaiting    = false;
                vTaskDelay(pdMS_TO_TICKS(cfg::WIFI_ATTEMPT_DELAY_MS));
                continue;
            case NetAction::None:
                break;
        }

        // 2. Non-blocking WiFi reconnect: yellow LED, re-evaluate every 10 s
        //    (respecting up to 60 s DHCP wait), while keeping snapQueue and
        //    NetWatchdog updated every 10 ms.
        if (!wifiUp) {
            if (!wifiConnecting) {
                setStatusLedSolid(100, 100, 0);
                const int bits = WiFi.getStatusBits();
                const bool associated = (bits & STA_CONNECTED_BIT) && !(bits & STA_HAS_IP_BIT);
                if (!associated) {
                    dhcpWaiting = false;
                } else if (!dhcpWaiting) {
                    dhcpWaiting   = true;
                    dhcpWaitSince = now;
                }
                if (!dhcpWaiting || (uint32_t)(now - dhcpWaitSince) >= cfg::WIFI_DHCP_WAIT_MAX_MS) {
                    dhcpWaiting = false;
                    WiFi.disconnect();
                    WiFi.begin(WIFI_SSID, WIFI_PASS);
                }
                wifiConnecting = true;
                wifiAttempts   = 0;
                wifiStepAt     = now;
            } else if ((uint32_t)(now - wifiStepAt) >= cfg::WIFI_ATTEMPT_DELAY_MS) {
                wifiStepAt = now;
                ++wifiAttempts;
                if (wifiAttempts >= cfg::WIFI_CONNECT_ATTEMPTS) {
                    wifiConnecting = false;  // trigger next check / fresh begin()
                }
            }
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        // WiFi just came up.
        if (wifiConnecting) {
            wifiConnecting = false;
            dhcpWaiting    = false;
            WiFi.setSleep(false);  // rule #1 — required right after connect
            MLOG("WiFi connected\n");
        }
        if (!otaStarted) initOta();
        ArduinoOTA.handle();

        // 3. MQTT down: blue, non-blocking retry backoff so OTA and snapQueue
        //    stay responsive while the broker is unreachable.
        if (!mqtt.connected()) {
            if (mqttRetryWaiting && (uint32_t)(now - mqttRetrySince) < cfg::MQTT_RETRY_DELAY_MS) {
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }
            mqttRetryWaiting = false;
            setStatusLedSolid(0, 0, 100);

            uint8_t mac[6];
            WiFi.macAddress(mac);
            char clientId[32];
            std::snprintf(clientId, sizeof(clientId), "ESP32S3-Mirror-%02X%02X%02X",
                          mac[3], mac[4], mac[5]);

            IPAddress brokerIp;
            if (!resolveBroker(brokerIp)) {
                MLOG("MQTT: cannot resolve the broker\n");
                mqttRetryWaiting = true;
                mqttRetrySince   = millis();
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }
            mqtt.setServer(brokerIp, MQTT_PORT);  // by IP: PubSubClient never calls hostByName()

            if (mqtt.connect(clientId, MQTT_USER, MQTT_PASS,
                             topics.availability, 0, true, "offline")) {
                MLOG("MQTT connected\n");
                mqtt.subscribe(topics.set);
                mqtt.subscribe(topics.setWildcard);

                // Drain newest snapshot pushed while mqtt.connect() blocked.
                xQueueReceive(snapQueueHandle, &latest, 0);

                const uint32_t connectedAt = millis();
                // Real state first, "online" last (v1.2.1).
                publishAll(latest, connectedAt);
                publishDiag();
                mqtt.publish(topics.availability, "online", true);

                // Non-blocking 1 s green flash: mqtt.loop() runs immediately on next pass.
                flashStatusLed(0, 100, 0, 1000, connectedAt);

                pending          = false;
                lastPublish      = connectedAt;
                lastStatePublish = connectedAt;
                lastDiagPublish  = connectedAt;
                lastDiagAttempt  = connectedAt;

                if (!stackReported) {
                    MLOG("[%lu] NetworkTask stack high-water mark: %lu of %lu bytes free\n",
                         (unsigned long)connectedAt,
                         (unsigned long)uxTaskGetStackHighWaterMark(nullptr),
                         (unsigned long)cfg::NETWORK_TASK_STACK);
                    stackReported = true;
                }
            } else {
                mqttRetryWaiting = true;
                mqttRetrySince   = millis();
            }
        } else {
            // 4/5. Connected: pump MQTT, publish changes (rate-limited, checked)
            // and periodic heartbeat/diag.
            mqtt.loop();

            if (pending && (uint32_t)(now - lastPublish) >= cfg::PUBLISH_MIN_INTERVAL_MS) {
                if (publishChanged(latest, now)) {
                    pending = false;
                }
                lastPublish = now;
            }

            if ((uint32_t)(now - lastStatePublish) >= cfg::TELEMETRY_PERIOD_MS) {
                publishState(latest, true, now);  // heartbeat: non-blocking 50 ms blink
                lastStatePublish = now;
            }

            // Once a minute, and promptly when a new effect started (v1.2.2),
            // rate-limited on failure so a broken publish never busy-spins.
            const bool diagDue = (uint32_t)(now - lastDiagPublish) >= cfg::DIAG_PERIOD_MS;
            const bool effectChanged = (latest.lastEffect != lastDiagEffect) &&
                                       ((uint32_t)(now - lastDiagAttempt) >= cfg::PUBLISH_MIN_INTERVAL_MS);
            if (diagDue || effectChanged) {
                lastDiagAttempt = now;
                if (publishDiag()) {
                    lastDiagPublish = now;
                } else if (diagDue) {
                    lastDiagPublish = now;
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

}  // namespace

bool start(QueueHandle_t cmdQueue, QueueHandle_t snapQueue) {
    cmdQueueHandle  = cmdQueue;
    snapQueueHandle = snapQueue;

    TaskHandle_t handle = nullptr;
    return xTaskCreatePinnedToCore(task, "NetworkTask", cfg::NETWORK_TASK_STACK, nullptr, 1, &handle, 0) ==
           pdPASS;
}

}  // namespace network
