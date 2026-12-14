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
MeshData spruce(Style s, uint32_t seed, float height, float snow = .7f, float lean = 0, int lights = 0, std::vector<LightOut>* lightsOut = nullptr, const M4* placement = nullptr, int detail = 2);  // lights: 0 none, 1 warm white, 2 multicolour; detail: 2 full, 1 medium, 0 low (distant trees)
MeshData bareTree(Style s, uint32_t seed, float height, float snow = .6f, bool lights = false, int generations = 3);  // lights: wrapped in warm bulbs
MeshData shrub(Style s, uint32_t seed, float r, float snow = .7f);
// Rocks / terrain features
MeshData rock(Style s, uint32_t seed, V3 size, float snow = .6f, uint8_t mat = M_ROCK, V3 color = {.42f, .40f, .38f});
MeshData mountainRange(Style s, uint32_t seed, float x0, float x1, float zNear, float zFar, float peak, float snowLine, int nx = 200, int nz = 60);
MeshData snowMound(Style s, uint32_t seed, V3 size);
MeshData iceFloe(Style s, uint32_t seed, float radius, float thick, float snowCover = .8f);
// Buildings
struct BuildingOpts { float w = 6, d = 5, h = 3, roofPitch = .7f; V3 wall = rgb(0x6b4a33); uint8_t wallMat = M_WOOD; V3 roof = rgb(0x3a2a24);
                      int floors = 1; bool logs = false, brick = false, chimney = true, porch = false, shopfront = false, lit = true, wreath = true;
                      int units = 1;          // 2: a duplex with a door at each end
                      bool decks = false;     // a snowy entry deck with railings and steps at each door
                      bool outline = false;   // warm bulbs along the eaves, floor lines and windows (night streets)
                      bool outlineColour = false;  // the outline in red, green, blue and amber bulbs
                      float bulbScale = 1;    // bigger, sparser outline bulbs for buildings seen from far away
                      bool garland = false;   // evergreen garland with lights over the shop front
                      bool flatRoof = false;  // commercial block: parapet instead of a gable
                      float garlandY = 2.75f; // height of the garland swag above the street
                      bool roofSnow = true;   // false: a bare dark flat roof (seen from below in the photograph)
                      V3 trim = rgb(0xece6da); V3 door = rgb(0x7a1f1f); V3 awning = rgb(0xb3262c); uint32_t seed = 1; };
MeshData building(Style s, const BuildingOpts& o, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
// Street furniture
MeshData lamppost(Style s, float h, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr, V3 lampColor = {1.0f, .72f, .4f});
MeshData fence(Style s, float length, float h, uint32_t seed, V3 color = rgb(0x6b5440));
MeshData bench(Style s);
MeshData signpost(Style s, V3 board, float w = .9f, float h = .4f);
MeshData lantern(Style s, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
MeshData stringLights(Style s, const std::vector<V3>& path, int bulbs, uint32_t seed, std::vector<LightOut>* lights = nullptr, float sag = .15f, bool warmWhite = false, bool blink = false);
// Festive
MeshData snowman(Style s, uint32_t seed, float scale = 1, bool hat = true, V3 scarf = rgb(0xc8202e), bool arms = true);
MeshData wreath(Style s, float r = .32f);
MeshData giftBox(Style s, V3 size, V3 paper, V3 ribbon);
MeshData star(Style s, float r, V3 color = rgb(0xf6d36b));
MeshData campfirePit(Style s, uint32_t seed, float snow = .3f);
// Grand decorated Christmas tree (fairy lights, tinsel swags, baubles, crossed star); base at y=0, star tip ~H.
MeshData grandTree(Style s, uint32_t seed, float H, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
// Wrapped presents heaped around a tree of radius R (local origin = tree trunk).
MeshData presentPile(Style s, uint32_t seed, float R, int count);
// Brush tuft (riverbank, desert).
MeshData brushTuft(Style s, uint32_t seed, float h, V3 color);
// Desert / shore landmarks.
MeshData joshuaTree(Style s, uint32_t seed, float h);
MeshData lighthouse(Style s, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);  // tower ~12 m, lamp room at the top
// Grand tree variant: multicolour fairy lights (city / town trees).
MeshData grandTreeColour(Style s, uint32_t seed, float H, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
// Town tree: dense multicolour bulbs only (no tinsel or baubles) under a white star.
MeshData townTree(Style s, uint32_t seed, float H, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
// Hero photorealistic Christmas tree: snow-dusted dense conifer boughs, lush baubles, tinsel swags, ribbon bows,
// golden topper star, and hundreds of sparkling, blinking/flashing M_BLINKLAMP lights.
MeshData heroChristmasTree(Style s, uint32_t seed, float H, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr, float snowDust = .28f);
// Vehicles / big props
MeshData toboggan(Style s, V3 color = rgb(0xa8322a), bool highDetail = false);
MeshData cutter(Style s, V3 body = rgb(0x5a1515), V3 trim = rgb(0xd9b13b), bool highDetail = false);
MeshData santaSleigh(Style s);
MeshData locomotive(Style s, V3 body = rgb(0x1d3b2a));
MeshData railCar(Style s, V3 body = rgb(0x7a1f1f), bool passenger = true);
MeshData rails(Style s, float x0, float x1, float z, float gauge = 1.0f);
MeshData ladder(Style s, float h);
MeshData marketStall(Style s, V3 canopy, uint32_t seed, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr, bool highDetail = false);
MeshData windmill(Style s);       // small quern house; sails built separately
MeshData windmillSails(Style s);
MeshData nativityShelter(Style s, std::vector<LightOut>* lights = nullptr, const M4* placement = nullptr);
MeshData manger(Style s);
MeshData horse(Style s);          // rigid parts mesh (body) — legs posed separately
MeshData waterfallSheet(float w, float h);
// Plunging falls: a curtain of M_FALLS water bowed toward the viewer (+z), lip at y = h, base at y = 0. Every
// vertex carries its place on the curtain (setFallsCurtain); behind is the rock seen through the thin veil.
MeshData plungeFalls(Style s, uint32_t seed, float wTop, float wBottom, float h, V3 behind = {.08f, .09f, .07f});

// Utility: paints snow on upward-facing vertices (by normal and height noise).
void snowify(MeshData& m, float amount, uint32_t seed, float minUp = .55f);
// Utility: transform helper
inline M4 at(V3 p, float yaw = 0, float s = 1) { return M4::trs(p, Q::ry(yaw), {s, s, s}); }

} // namespace wp
