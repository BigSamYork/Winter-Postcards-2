#pragma once
// Procedural environment props. Every function returns geometry in local space
// (y up, base at y=0) painted with materials; the style changes the construction
// (storybook: smooth exaggerated shapes; miniature: hand-made model-railway look).
#include "../render/mesh.hpp"
#include "../render/frame.hpp"
#include <vector>

namespace wp {

struct LightOut { V3 pos; V3 color; float radius; float flicker; };

// Vegetation
MeshData spruce(Style s, uint32_t seed, float height, float snow = .7f, float lean = 0, bool lights = false, std::vector<LightOut>* lightsOut = nullptr, const M4* placement = nullptr);
MeshData bareTree(Style s, uint32_t seed, float height, float snow = .6f);
MeshData shrub(Style s, uint32_t seed, float r, float snow = .7f);
// Rocks / terrain features
MeshData rock(Style s, uint32_t seed, V3 size, float snow = .6f, uint8_t mat = M_ROCK, V3 color = {.42f, .40f, .38f});
MeshData mountainRange(Style s, uint32_t seed, float x0, float x1, float zNear, float zFar, float peak, float snowLine, int nx = 200, int nz = 60);
MeshData snowMound(Style s, uint32_t seed, V3 size);
MeshData iceFloe(Style s, uint32_t seed, float radius, float thick, float snowCover = .8f);
// Buildings
struct BuildingOpts { float w = 6, d = 5, h = 3, roofPitch = .7f; V3 wall = rgb(0x6b4a33); uint8_t wallMat = M_WOOD; V3 roof = rgb(0x3a2a24);
                      int floors = 1; bool logs = false, brick = false, chimney = true, porch = false, shopfront = false, lit = true, wreath = true;
                      V3 trim = rgb(0xece6da); V3 door = rgb(0x7a1f1f); V3 awning = rgb(0xb3262c); uint32_t seed = 1; };
MeshData building(Style s, const BuildingOpts& o, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
// Street furniture
MeshData lamppost(Style s, float h, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr, V3 lampColor = {1.0f, .72f, .4f});
MeshData fence(Style s, float length, float h, uint32_t seed, V3 color = rgb(0x6b5440));
MeshData bench(Style s);
MeshData signpost(Style s, V3 board, float w = .9f, float h = .4f);
MeshData lantern(Style s, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
MeshData stringLights(Style s, const std::vector<V3>& path, int bulbs, uint32_t seed, std::vector<LightOut>* lights = nullptr, float sag = .15f);
// Festive
MeshData snowman(Style s, uint32_t seed, float scale = 1, bool hat = true, V3 scarf = rgb(0xc8202e));
MeshData wreath(Style s, float r = .32f);
MeshData giftBox(Style s, V3 size, V3 paper, V3 ribbon);
MeshData star(Style s, float r, V3 color = rgb(0xf6d36b));
MeshData campfirePit(Style s, uint32_t seed);
// Vehicles / big props
MeshData toboggan(Style s, V3 color = rgb(0xa8322a));
MeshData cutter(Style s, V3 body = rgb(0x5a1515), V3 trim = rgb(0xd9b13b));
MeshData santaSleigh(Style s);
MeshData locomotive(Style s, V3 body = rgb(0x1d3b2a));
MeshData railCar(Style s, V3 body = rgb(0x7a1f1f), bool passenger = true);
MeshData rails(Style s, float x0, float x1, float z, float gauge = 1.0f);
MeshData ladder(Style s, float h);
MeshData marketStall(Style s, V3 canopy, uint32_t seed, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
MeshData windmill(Style s);       // small quern house; sails built separately
MeshData windmillSails(Style s);
MeshData nativityShelter(Style s, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
MeshData manger(Style s);
MeshData horse(Style s);          // rigid parts mesh (body) — legs posed separately
MeshData waterfallSheet(float w, float h);

// Utility: paints snow on upward-facing vertices (by normal and height noise).
void snowify(MeshData& m, float amount, uint32_t seed, float minUp = .55f);
// Utility: transform helper
inline M4 at(V3 p, float yaw = 0, float s = 1) { return M4::trs(p, Q::ry(yaw), {s, s, s}); }

} // namespace wp
