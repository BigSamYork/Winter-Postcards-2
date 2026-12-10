#pragma once
// Photographic backdrops: a public-domain photograph behind a set's 3D foreground (its sky and far scenery), drawn
// by the sky shader through the card's lens, so it also shows in the planar reflection. Each backdrop is two JPEGs,
// textures/backdrops/<name>_c.jpg (colour) and <name>_m.jpg (mask: white = the photograph, black = the procedural
// sky shows through, for stars, aurora and the sun's glow). They are embedded as RCDATA 500 + id and 600 + id
// (src/player.rc); kBackdrops in backdrop.cpp lists the names. Sources: textures/backdrops/SOURCES.md.
#include "gpu.hpp"

namespace wp {

// The backdrop's texture (colour in rgb, sRGB; mask in alpha), loaded on first use and kept. Thread-safe.
// WP_TEXTURE_DIR\backdrops\<name>_c.jpg / _m.jpg is used instead of the resources when set. Null if missing.
ID3D11ShaderResourceView* backdropTexture(Gpu& gpu, int id);

} // namespace wp
