#pragma once
#include "Patch.h"

namespace stsynth
{
/** The sounds ST Synth comes with, behind the "Init" that every ST plug-in has at index 0. */
void registerFactoryPresets (st::PresetManager&);
}
