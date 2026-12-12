#pragma once
// The Glacier elves' fir and everything they hang on it: lamp strands, glass balls, garlands with ribbon, bells and
// candy canes, and the 202 lamps with their twinkle and the red/green light show (docs/spec/elves-sled-depot.md §2).
// Drawn for the Glacier card (plate 22) and for the visiting crew on plates 4, 26 and 29.
#include "library.hpp"
#include "props.hpp"

namespace wp {

void addElfTree(FrameDesc& f, Library& lib, Style s, const ElfTree& tree);
void addDepotDecor(FrameDesc& f, Library& lib, Style s, const DepotDecor& decor);
void prewarmElfTree(Library& lib, Style s);

// Static hero Christmas tree built with the exact Glacier Elves fir needle-spray architecture, crimson ribbon swags,
// 3D red & gold velvet bows, striped candy canes, glass baubles, golden bells, twinkling fairy lights & golden star
// (Session 15 Items 3.1 & 3.2: Grand Canyon Plate 16 & Santa's Sleigh Plate 5).
MeshData elfDecoratedTree(Style s, uint32_t seed, float H, std::vector<LightOut>* lights, const M4* place, bool blinkLights = true);

// Lamps hung on the tree by this work clock (of 202), for studies.
int elfLampsLit(float clock);

} // namespace wp
