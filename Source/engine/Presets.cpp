#include "Presets.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace bld
{

namespace
{
    // Style indices (see styles()).
    enum { TwoStep, Rolling, Walking, OctFunk, Offbeat, Dub };

    Preset make (const char* name, const char* cat, int style, int octave, float jumps, float rests,
                 float variation, float gate, float swing, int accent, bool glide, int scale, int scaleRoot,
                 int grid, int phrase, uint32_t seed)
    {
        Preset p;
        p.name = name;
        p.category = cat;
        auto& s = p.settings;
        s.style = style;
        s.octave = octave;
        s.octaveJumps = jumps;
        s.rests = rests;
        s.variation = variation;
        s.gate = gate;
        s.swing = swing;
        s.accent = accent;
        s.glide = glide;
        s.scale = scale;
        s.scaleRoot = scaleRoot;
        s.grid = grid;
        s.phrase = phrase;
        s.seed = seed;
        return p;
    }
}

const std::vector<Preset>& factoryPresets()
{
    // name, category, style, octave, jumps, rests, variation, gate, swing, accent, glide, scale, root, grid, phrase, seed
    static const std::vector<Preset> p {
        make ("Init",               "Basic",       TwoStep, 1, 0.50f, 0.00f, 0.25f, 0.85f, 50.0f, 20, false, 0, 0, 1, 2, 1),
        make ("Two Step Sub",       "Garage",      TwoStep, 1, 0.40f, 0.10f, 0.20f, 0.80f, 58.0f, 18, false, 1, 0, 1, 2, 7),
        make ("Shuffled Bumps",     "Garage",      TwoStep, 1, 0.60f, 0.05f, 0.45f, 0.70f, 66.0f, 25, false, 1, 0, 1, 2, 23),
        make ("Late Night Skip",    "Garage",      TwoStep, 1, 0.55f, 0.20f, 0.35f, 0.65f, 62.0f, 22, true,  1, 0, 1, 3, 41),
        make ("Organ Pump",         "Garage",      Offbeat, 1, 0.50f, 0.00f, 0.15f, 0.60f, 56.0f, 15, false, 0, 0, 1, 1, 5),
        make ("Speed Garage Wobble","Garage",      Offbeat, 1, 0.75f, 0.00f, 0.40f, 0.90f, 54.0f, 30, true,  1, 0, 1, 2, 66),
        make ("Rolling Sub",        "Jungle",      Rolling, 1, 0.35f, 0.00f, 0.20f, 0.95f, 50.0f, 15, true,  1, 0, 1, 2, 3),
        make ("Roller Deluxe",      "Jungle",      Rolling, 1, 0.60f, 0.05f, 0.40f, 0.95f, 50.0f, 20, true,  1, 0, 1, 2, 17),
        make ("Halftime Reese",     "Jungle",      Rolling, 0, 0.45f, 0.00f, 0.15f, 1.00f, 50.0f, 10, true,  1, 0, 0, 2, 9),
        make ("Amen Companion",     "Jungle",      Rolling, 1, 0.50f, 0.15f, 0.55f, 0.90f, 52.0f, 25, false, 1, 0, 1, 3, 101),
        make ("Walking Uptown",     "Funk",        Walking, 1, 0.50f, 0.05f, 0.30f, 0.75f, 56.0f, 25, false, 1, 0, 1, 2, 11),
        make ("Ghost Notes",        "Funk",        Walking, 1, 0.55f, 0.00f, 0.60f, 0.60f, 58.0f, 35, false, 1, 0, 1, 2, 29),
        make ("Slap Octaves",       "Funk",        OctFunk, 1, 0.70f, 0.05f, 0.30f, 0.55f, 54.0f, 35, false, 1, 0, 1, 2, 13),
        make ("Electro Bounce",     "Electrofunk", OctFunk, 1, 0.60f, 0.00f, 0.20f, 0.70f, 50.0f, 25, true,  1, 0, 1, 2, 31),
        make ("Robot Boogie",       "Electrofunk", OctFunk, 2, 0.50f, 0.10f, 0.40f, 0.50f, 52.0f, 30, false, 4, 9, 1, 2, 47),
        make ("Funk Walk Minor",    "Electrofunk", Walking, 1, 0.45f, 0.10f, 0.35f, 0.70f, 54.0f, 25, true,  4, 9, 1, 2, 53),
        make ("Rave Offbeats",      "Rave",        Offbeat, 1, 0.60f, 0.00f, 0.25f, 0.55f, 50.0f, 20, false, 1, 0, 1, 2, 19),
        make ("Hardcore Stabs",     "Rave",        TwoStep, 2, 0.70f, 0.15f, 0.50f, 0.45f, 50.0f, 30, false, 3, 9, 1, 2, 71),
        make ("One Drop Weight",    "Dub",         Dub,     1, 0.40f, 0.00f, 0.15f, 0.90f, 54.0f, 15, false, 1, 0, 1, 2, 2),
        make ("Steppers Line",      "Dub",         Dub,     1, 0.50f, 0.05f, 0.35f, 0.85f, 56.0f, 20, true,  3, 9, 1, 3, 37),
        make ("Rockers Minor",      "Dub",         Dub,     0, 0.45f, 0.10f, 0.30f, 0.95f, 52.0f, 18, false, 3, 9, 1, 2, 43),
        make ("Slow Eighths",       "Basic",       Walking, 1, 0.50f, 0.00f, 0.10f, 0.80f, 50.0f, 15, false, 1, 0, 0, 1, 4),
        make ("Sparse Sketch",      "Basic",       TwoStep, 1, 0.50f, 0.60f, 0.20f, 0.80f, 50.0f, 20, false, 1, 0, 1, 2, 8),
        make ("Busy Sketch",        "Basic",       Walking, 1, 0.60f, 0.00f, 0.80f, 0.70f, 54.0f, 25, false, 1, 0, 1, 3, 99),
    };
    return p;
}

std::string toText (const Preset& p)
{
    const auto& s = p.settings;
    std::ostringstream o;
    o << "BasslineDraftPreset=1\n"
      << "name=" << p.name << "\n"
      << "category=" << p.category << "\n"
      << "style=" << s.style << "\n"
      << "octave=" << s.octave << "\n"
      << "octaveJumps=" << s.octaveJumps << "\n"
      << "rests=" << s.rests << "\n"
      << "variation=" << s.variation << "\n"
      << "gate=" << s.gate << "\n"
      << "swing=" << s.swing << "\n"
      << "velocity=" << s.velocity << "\n"
      << "accent=" << s.accent << "\n"
      << "humanise=" << s.humanise << "\n"
      << "glide=" << (s.glide ? 1 : 0) << "\n"
      << "hold=" << (s.hold ? 1 : 0) << "\n"
      << "rootSource=" << s.rootSource << "\n"
      << "scale=" << s.scale << "\n"
      << "scaleRoot=" << s.scaleRoot << "\n"
      << "grid=" << s.grid << "\n"
      << "phrase=" << s.phrase << "\n"
      << "seed=" << s.seed << "\n";
    return o.str();
}

bool fromText (const std::string& text, Preset& p)
{
    std::istringstream in (text);
    std::string line;
    bool ok = false;
    Preset r;
    auto& s = r.settings;
    while (std::getline (in, line))
    {
        if (! line.empty() && line.back() == '\r') line.pop_back();
        const auto eq = line.find ('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr (0, eq), v = line.substr (eq + 1);
        const double d = std::atof (v.c_str());
        const int i = std::atoi (v.c_str());
        if (k == "BasslineDraftPreset") ok = true;
        else if (k == "name") r.name = v;
        else if (k == "category") r.category = v;
        else if (k == "style") s.style = std::clamp (i, 0, (int) styles().size() - 1);
        else if (k == "octave") s.octave = std::clamp (i, 0, 3);
        else if (k == "octaveJumps") s.octaveJumps = (float) std::clamp (d, 0.0, 1.0);
        else if (k == "rests") s.rests = (float) std::clamp (d, 0.0, 1.0);
        else if (k == "variation") s.variation = (float) std::clamp (d, 0.0, 1.0);
        else if (k == "gate") s.gate = (float) std::clamp (d, 0.1, 1.0);
        else if (k == "swing") s.swing = (float) std::clamp (d, 50.0, 75.0);
        else if (k == "velocity") s.velocity = std::clamp (i, 1, 127);
        else if (k == "accent") s.accent = std::clamp (i, 0, 60);
        else if (k == "humanise") s.humanise = std::clamp (i, 0, 30);
        else if (k == "glide") s.glide = i != 0;
        else if (k == "hold") s.hold = i != 0;
        else if (k == "rootSource") s.rootSource = std::clamp (i, 0, 1);
        else if (k == "scale") s.scale = std::clamp (i, 0, (int) scales().size() - 1);
        else if (k == "scaleRoot") s.scaleRoot = std::clamp (i, 0, 11);
        else if (k == "grid") s.grid = std::clamp (i, 0, 1);
        else if (k == "phrase") s.phrase = std::clamp (i, 0, 3);
        else if (k == "seed") s.seed = (uint32_t) std::strtoul (v.c_str(), nullptr, 10);
    }
    if (ok) p = r;
    return ok;
}

} // namespace bld
