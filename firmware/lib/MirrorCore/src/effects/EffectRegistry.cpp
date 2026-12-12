// Task 4: EffectRegistry implementation (ARCHITECTURE.md section 7).
// Static instances only — no heap allocation on Core 1.
#include "EffectRegistry.h"

#include <cstring>

#include "../Config.h"
#include "Aurora.h"
#include "Comet.h"
#include "DualComet.h"
#include "Prism.h"
#include "Ripples.h"
#include "Snake.h"
#include "Wave.h"

namespace {

Comet        s_comet;
DarkSnake    s_dark;
RainbowSnake s_rainbow;
Wave         s_wave;
Aurora       s_aurora;
Prism        s_prism;
DualComet    s_dualComet;
Ripples      s_ripples;

const EffectEntry kEffects[] = {
    {EffectId::Dark,      "dark",       &s_dark,      cfg::WEIGHT_DARK,       cfg::ENABLE_EFFECT_DARK},
    {EffectId::Rainbow,   "rainbow",    &s_rainbow,   cfg::WEIGHT_RAINBOW,    cfg::ENABLE_EFFECT_RAINBOW},
    {EffectId::Wave,      "wave",       &s_wave,      cfg::WEIGHT_WAVE,       cfg::ENABLE_EFFECT_WAVE},
    {EffectId::Comet,     "comet",      &s_comet,     cfg::WEIGHT_COMET,      cfg::ENABLE_EFFECT_COMET},
    {EffectId::Aurora,    "aurora",     &s_aurora,    cfg::WEIGHT_AURORA,     cfg::ENABLE_EFFECT_AURORA},
    {EffectId::Prism,     "prism",      &s_prism,     cfg::WEIGHT_PRISM,      cfg::ENABLE_EFFECT_PRISM},
    {EffectId::DualComet, "dual_comet", &s_dualComet, cfg::WEIGHT_DUAL_COMET, cfg::ENABLE_EFFECT_DUAL_COMET},
    {EffectId::Ripples,   "ripples",    &s_ripples,   cfg::WEIGHT_RIPPLES,    cfg::ENABLE_EFFECT_RIPPLES},
};

}  // namespace

Effect* effectInstance(EffectId id) {
    for (const auto& e : kEffects) {
        if (e.id == id && e.enabled) return e.effect;
    }
    return nullptr;
}

const char* effectName(EffectId id) {
    for (const auto& e : kEffects) {
        if (e.id == id) return e.name;
    }
    return nullptr;
}

EffectId effectIdFromName(const char* name) {
    if (name == nullptr) return EffectId::None;
    for (const auto& e : kEffects) {
        if (e.enabled && std::strcmp(e.name, name) == 0) return e.id;
    }
    return EffectId::None;
}

EffectId randomEffect(RandomFn rnd) {
    uint32_t total = 0;
    for (const auto& e : kEffects) {
        if (e.enabled) total += e.weight;
    }
    if (total == 0) return EffectId::None;
    uint32_t ticket = rnd(total);
    for (const auto& e : kEffects) {
        if (!e.enabled) continue;
        if (ticket < e.weight) return e.id;
        ticket -= e.weight;
    }
    return EffectId::None;  // RandomFn must return a value in [0, total).
}

const char* baseModeName(BaseMode m) {
    switch (m) {
        case BaseMode::Solid:  return "solid";
        case BaseMode::Makeup: return "makeup";
    }
    return nullptr;
}
