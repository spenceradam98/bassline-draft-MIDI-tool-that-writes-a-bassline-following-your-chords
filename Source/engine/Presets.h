// Presets: a plain-text format (key=value lines, `.bdpreset`) and the factory set.
#pragma once

#include "Styles.h"

#include <string>
#include <vector>

namespace bld
{

struct Preset
{
    std::string name;
    std::string category;
    Settings settings;
};

const std::vector<Preset>& factoryPresets();

std::string toText (const Preset& p);
bool fromText (const std::string& text, Preset& p);   // false if it isn't a Bassline Draft preset

} // namespace bld
