#pragma once
// Photographic backdrops: a public-domain photograph behind a set's 3D foreground (its sky and far scenery), drawn
// by the sky shader through the card's lens, so it also shows in the planar reflection. Each backdrop is two JPEGs,
// textures/backdrops/<name>_c.jpg (colour) and <name>_m.jpg (mask: red is where the photograph covers the procedural
// sky, which shows through for stars, aurora and the sun's glow; green and blue are the river and the falls, which the
// sky shader animates). They are embedded as RCDATA 500 + id and 600 + id
// (src/player.rc); kBackdrops in backdrop.cpp lists the names. Sources: textures/backdrops/SOURCES.md.
#include "gpu.hpp"

namespace wp {

#ifdef _WIN32
using TexView = ID3D11ShaderResourceView*;
#else
using TexView = GpuTextureHandle;
#endif

// The backdrop's texture (colour in rgb, sRGB; mask in alpha), loaded on first use and kept. Thread-safe.
// WP_TEXTURE_DIR\backdrops\<name>_c.jpg / _m.jpg is used instead of the resources when set. Null if missing.
TexView backdropTexture(Gpu& gpu, int id);
// Where the backdrop's water moves (r river, g falls; mask green and blue), for the sky shader.
TexView backdropAnimTexture(Gpu& gpu, int id);

// Trees cut out of photographs (tools/make_trees.py): a Texture2DArray of 512 x 1024 cards, colour in rgb (sRGB) and
// the cut-out in alpha, one layer per kTreeCards entry (textures/trees/<name>_c.jpg and _m.jpg, RCDATA 700 + layer and
// 800 + layer). Loaded on first use and kept; null if none load.
TexView treeCardsTexture(Gpu& gpu);
// The cards: their name, where the tree's tip is (fraction of the card's height) and how wide its crown is
// (fraction of the card's width), and whether it is heavily rimed (white) rather than green with a dusting of snow.
struct TreeCard { const char* name; float tip, width; bool rimed; };
const TreeCard* treeCards(int& count);

// Painted signboards (tools/make_signs.py): a Texture2DArray of 768 x 256 RGBA PNGs (colour in sRGB, gold-leaf
// lettering mask in alpha), RCDATA 900 + layer (textures/signs/<name>.png). Layers 0..11 are plate 21's 12 Driftless
// town names; 12 station, 13 cutter, 14 sled, 15 market stall, 16 mill, 17 loco, 18 tender, 19 coach.
TexView signCardsTexture(Gpu& gpu);

} // namespace wp
