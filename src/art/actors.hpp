#pragma once
// Builds the procedural mesh for any actor the original choreography emits,
// on the identical skeleton (bindOf), in either art style.
#include "../motion/choreo.hpp"
#include "../render/mesh.hpp"

namespace wp {

// variant: per-instance look (e.g. the two cubs' sweaters, Claudia's red or green streak).
// bodyModel: for overlay actors (Superior scarves) the body they are worn on.
// lod 0: the mesh as authored; 1: every SDF part polygonised with cells 2.2x larger (about a fifth of the triangles),
// for actors seen small (World::actorLod).
MeshData buildActorMesh(ActorGroup g, unsigned model, Style style, unsigned variant = 0, unsigned bodyModel = 0, unsigned lod = 0);
constexpr float kActorLodCell = 2.2f;

// Actors rendered as particles instead of meshes (steam, snow powder).
bool isParticleActor(ActorGroup g, unsigned model);

// Glacier tree helpers (workshop model 2): ornament hook count.
constexpr int kGlacierOrnaments = 15;

} // namespace wp
