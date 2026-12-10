#pragma once
// Builds the procedural mesh for any actor the original choreography emits,
// on the identical skeleton (bindOf), in either art style.
#include "../motion/choreo.hpp"
#include "../render/mesh.hpp"

namespace wp {

// variant: per-instance look (e.g. the two cubs' sweaters, Claudia's red or green streak).
// bodyModel: for overlay actors (Superior scarves) the body they are worn on.
MeshData buildActorMesh(ActorGroup g, unsigned model, Style style, unsigned variant = 0, unsigned bodyModel = 0);

// Actors rendered as particles instead of meshes (steam, snow powder).
bool isParticleActor(ActorGroup g, unsigned model);

// Glacier tree helpers (workshop model 2): ornament hook count.
constexpr int kGlacierOrnaments = 15;

} // namespace wp
