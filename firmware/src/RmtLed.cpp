#include "RmtLed.h"

#include <esp_attr.h>
#include <freertos/FreeRTOS.h>

namespace {

// 800 kHz SK6812 / WS2812B bit timings (same proven values as Adafruit_NeoPixel).
constexpr uint64_t kT0hNs = 400;
constexpr uint64_t kT0lNs = 850;
constexpr uint64_t kT1hNs = 800;
constexpr uint64_t kT1lNs = 450;

// Shared RMT symbols in DRAM (read by the IRAM ISR translator). All channels
// use clk_div = 2 and the same 800 kHz timing.
DRAM_ATTR rmt_item32_t s_bit0{};
DRAM_ATTR rmt_item32_t s_bit1{};
bool s_timingsReady = false;

void IRAM_ATTR ledRmtTranslator(const void* src, rmt_item32_t* dest, size_t src_size,
                                size_t wanted_num, size_t* translated_size, size_t* item_num) {
    if (src == nullptr || dest == nullptr) {
        *translated_size = 0;
        *item_num = 0;
        return;
    }
    const rmt_item32_t bit0 = s_bit0;
    const rmt_item32_t bit1 = s_bit1;
    const uint8_t* psrc = static_cast<const uint8_t*>(src);
    rmt_item32_t* pdest = dest;
    size_t size = 0;
    size_t num = 0;
    while (size < src_size && num + 8 <= wanted_num) {
        const uint8_t byte = *psrc++;
        for (int bit = 7; bit >= 0; --bit) {
            pdest->val = (byte & (1u << bit)) ? bit1.val : bit0.val;
            ++pdest;
        }
        num += 8;
        ++size;
    }
    *translated_size = size;
    *item_num = num;
}

uint16_t nsToTicks(uint64_t ns, uint32_t clkHz) {
    const uint64_t ticks = (ns * clkHz + 500000000ULL) / 1000000000ULL;
    return ticks > 0 ? static_cast<uint16_t>(ticks) : 1;
}

}  // namespace

bool RmtLed::begin(uint8_t pin, rmt_channel_t channel) {
    channel_ = channel;

    rmt_config_t config = RMT_DEFAULT_CONFIG_TX(static_cast<gpio_num_t>(pin), channel);
    config.clk_div = 2;  // 80 MHz APB / 2 = 40 MHz (25 ns/tick)
    config.mem_block_num = 1;

    if (rmt_config(&config) != ESP_OK) return false;
    if (rmt_driver_install(channel, 0, 0) != ESP_OK) return false;

    if (!s_timingsReady) {
        uint32_t clkHz = 40000000U;
        rmt_get_counter_clock(channel, &clkHz);

        rmt_item32_t b0{};
        b0.duration0 = nsToTicks(kT0hNs, clkHz);
        b0.level0    = 1;
        b0.duration1 = nsToTicks(kT0lNs, clkHz);
        b0.level1    = 0;

        rmt_item32_t b1{};
        b1.duration0 = nsToTicks(kT1hNs, clkHz);
        b1.level0    = 1;
        b1.duration1 = nsToTicks(kT1lNs, clkHz);
        b1.level1    = 0;

        s_bit0 = b0;
        s_bit1 = b1;
        s_timingsReady = true;
    }

    if (rmt_translator_init(channel, ledRmtTranslator) != ESP_OK) return false;
    ready_ = true;
    return true;
}

bool RmtLed::startTx(const uint8_t* data, size_t len) {
    if (!ready_) return false;
    return rmt_write_sample(channel_, data, len, false) == ESP_OK;
}

bool RmtLed::waitTxDone(uint32_t timeoutMs) {
    if (!ready_) return false;
    return rmt_wait_tx_done(channel_, pdMS_TO_TICKS(timeoutMs)) == ESP_OK;
}
