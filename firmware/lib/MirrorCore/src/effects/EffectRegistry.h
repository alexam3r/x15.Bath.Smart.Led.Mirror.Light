// Task 4: the effect registry — the ONLY place that maps the temporary
// effects (EffectId values) to their names and instances (ARCHITECTURE.md
// section 7). Mirror and Protocol go through these functions and never name
// a concrete effect. SlideAnimation is deliberately not here: it is the
// power animation, driven directly by Mirror.
#pragma once

#include "../Types.h"
#include "Effect.h"

struct EffectEntry {
    EffectId    id;
    const char* name;
    Effect*     effect;
    uint16_t    weight;
    bool        enabled;
};

Effect*     effectInstance(EffectId id);          // nullptr for None or disabled
const char* effectName(EffectId id);              // its kEffects[] name; nullptr for None
EffectId    effectIdFromName(const char* name);   // exact, case-sensitive; None if unknown or disabled
EffectId    randomEffect(RandomFn rnd);           // weighted selection among enabled effects
const char* baseModeName(BaseMode m);             // "solid" | "makeup"
