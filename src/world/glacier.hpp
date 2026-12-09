#pragma once
// The Glacier elves' fir and everything they hang on it: lamp strands, glass balls, garlands with ribbon, bells and
// candy canes, and the 202 lamps with their twinkle and the red/green light show (docs/spec/elves-sled-depot.md §2).
// Drawn for the Glacier card (plate 22) and for the visiting crew on plates 4, 26 and 29.
#include "library.hpp"

namespace wp {

void addElfTree(FrameDesc& f, Library& lib, Style s, const ElfTree& tree);
void prewarmElfTree(Library& lib, Style s);

// Lamps hung on the tree by this work clock (of 202), for studies.
int elfLampsLit(float clock);

} // namespace wp
