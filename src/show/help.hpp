#pragma once
// Help shared by the Windows, macOS and Linux players: the version, the keyboard commands and a short
// revision history (the full one is CHANGELOG.md). ASCII only: the Windows build has no /utf-8.
#include "../version.h"

namespace wp::help {

inline constexpr char kVersion[] = WP_VERSION;
inline constexpr char kQuitQuestion[] = "Are you sure you want to quit?";

struct Key {
    const char* keys;
    const char* what;
    bool needsOverlay = false;  // only players with an on-screen text overlay offer it
};
inline constexpr Key kKeys[] = {
    {"H, F1", "Help: these keys, then the revision history"},
    {"S", "Switch style: Storybook 3D / Stop-Motion Miniature"},
    {"Q, L / M / U", "Graphics fidelity: cycle, Low, Medium, High"},
    {"Right, Space", "Fade to the next postcard"},
    {"N, Page Down", "Cut to the next postcard"},
    {"P, Pause", "Pause / resume"},
    {"B, Y", "Call the polar bears / the yeti"},
    {"1-9, 0, A", "Scene hold 10-90 s, 60-120 s, original timing"},
    {"G", "Garage framing"},
    {"F, F11", "Full screen / window"},
    {"F12", "Save a picture"},
    {"F2", "Frame rate and render resolution", true},
    {"Esc", "Quit (asks first)"},
};

struct Revision { const char* when; const char* what; };
// Newest first, one line per session of 2.0.0-r1.
inline constexpr Revision kHistory[] = {
    {"Session 21", "Whale V-spout fountain & straight/waggling tail dive; biomechanical adult walking gait"},
    {"Session 20", "Workshop & yeti motion, city rink plaza, sled tracks, meteor sparks, reflective lake ice"},
    {"Session 19", "Christmas postcard app icon; Low fidelity auto-switch only below 24 fps"},
    {"Session 18", "Auto performance switch (Q, L/M/U), snow footsteps & floor reflections; Help (H) and quit card"},
    {"Session 17", "Santa's walk ~23% faster: chunked sets, per-draw light lists, actor level of detail"},
    {"Session 16", "Faster rendering, a still Glacier lake, snowflake crystals near the lens, upright walking"},
    {"Session 15", "Anatomy fixes, a larger Nativity, Banff street walkers, elf-decorated hero trees"},
    {"Session 14", "Aurora, meteors and water realism; the Glacier elves and the yeti overhauled"},
    {"Session 12", "Realistic sheep, Santa's workshop interior; the downtown plate 12 retired"},
    {"Session 11", "Polar bear ocean, shooting stars, blinking lights, horses and reindeer, two new postcards"},
    {"Session 10", "Painted signs, Trempealeau rebuilt, photo backdrops everywhere, Claudia's hands"},
    {"Session 9", "Photographic backdrops, real trees, mirror water, the whale's dive, Christmas transitions"},
    {"Session 8", "The Lower Falls, plaster, still water, a realistic Claudia; start-up under 2 s"},
    {"Session 7", "Material textures, running water, the Yellowstone river rebuilt"},
    {"Session 6", "Published on GitHub; nobody walks through a tree; motion contact sheets"},
    {"Session 5", "The Glacier elves decorate their fir"},
    {"Session 4", "The four weakest plates rebuilt, feet on the ground, tree level of detail"},
    {"Session 3", "Sets rebuilt to the 30 original plates, Christmas lights, 48 point lights"},
    {"Session 2", "The player: show modes, keys, style dissolve; renderer 3-13x faster; the whale"},
    {"Session 1", "Specifications, the D3D11 engine, characters in two styles, the original choreography"},
};

} // namespace wp::help
