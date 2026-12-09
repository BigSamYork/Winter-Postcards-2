// Motion Engine Core - Procedural Kinematics
// All motion is deterministic from (actor, time, seed).
// No blend trees, no capture data, no external animation packs.

#pragma once
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>
#include <cmath>

namespace Motion {

// Bone hierarchy indices (shared across all rigs)
struct Skeleton {
    // Cast/Walking skeleton (25+ bones typical)
    enum Bone : uint8_t {
        Root = 0,      // pelvis/center
        Spine = 1,     // torso
        Chest = 2,     // chest
        Neck = 3,      // neck
        Head = 4,      // head
        LeftShoulder = 5,
        LeftArm = 6,
        LeftForearm = 7,
        LeftHand = 8,
        RightShoulder = 9,
        RightArm = 10,
        RightForearm = 11,
        RightHand = 12,
        LeftHip = 13,
        LeftThigh = 14,
        LeftCalf = 15,
        LeftFoot = 16,
        RightHip = 17,
        RightThigh = 18,
        RightCalf = 19,
        RightFoot = 20,
        // Extended for clothing/props
        LeftWrist = 21,
        RightWrist = 22,
        Cloth_L = 23,
        Cloth_R = 24,
        COUNT = 25
    };
};

struct Frame {
    glm::vec3 pos;      // local position
    glm::quat rot;      // local rotation
};

struct Pose {
    std::vector<Frame> bones;  // per-bone local transform
    glm::vec3 world;           // root world position
    float yaw;                 // root rotation around Y axis
    
    // Utility: get bone world position
    glm::vec3 worldBone(size_t idx) const {
        if (idx >= bones.size()) return world;
        glm::vec3 p = bones[idx].pos;
        // Simple chain accumulation (full matrix chain in real impl)
        return world + p;
    }
};

// Deterministic random from seed
inline uint32_t hashSeed(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    return x ^ (x >> 16);
}

inline float pseudoRandom(uint32_t seed, int index) {
    uint32_t h = hashSeed(seed ^ (index * 0x9e3779b9u));
    return (h & 0xffffff) / 16777216.0f;  // [0, 1)
}

// === Skating Figures ===
// All 9 skaters share: stroke, edge-change, corner, pivot, spiral, jump, shoot-duck, 
// plus new: traveling lunge, spread eagle, two-foot slalom
// 27-second lap cycle; each figure has entry, peak, exit phases

enum SkatingFigure : uint8_t {
    Stroke = 0,          // Forward/back cross
    EdgeChange = 1,      // Inside-outside transition
    Corner = 2,          // Sharp turn
    Pivot = 3,           // Spinning stop
    Spiral = 4,          // Large loop
    Jump = 5,            // Airborne apex
    ShootDuck = 6,       // Legs extended forward
    TravelingLunge = 7,  // New in 1.4.5
    SpreadEagle = 8,     // New in 1.4.5
    TwoFootSlalom = 9,   // New in 1.4.5
};

struct SkateTrack {
    glm::vec3 pos;       // Position on ice
    float yaw;           // Facing direction
    uint8_t figure;      // Current figure (SkatingFigure)
    float figurePhase;   // 0–1 within figure
    bool spinning;       // Extra rotation flag
};

// === RINK-SPECIFIC SPLINE PATHS ===
// Arctic Ribbon: 40m straightaways + tight turns (3 actors: mother + 2 cubs)
// Frozen Pond: 4 parallel lanes (20m x 15m) × 9 skaters (lane 0-3 × 2-3 per lane)
// Superior Formation: 4-figure formation (mother center, 2 cubs flanking, 1 background)

// Cubic spline interpolation for smooth skating paths
inline glm::vec3 cubicSpline(glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, float t) {
    // Catmull-Rom spline
    float t2 = t * t;
    float t3 = t2 * t;
    float h00 = 2.0f * t3 - 3.0f * t2 + 1.0f;
    float h10 = t3 - 2.0f * t2 + t;
    float h01 = -2.0f * t3 + 3.0f * t2;
    float h11 = t3 - t2;
    return 0.5f * (h00 * p1 + h10 * (p2 - p0) + h01 * p2 + h11 * (p3 - p1));
}

// Arctic Ribbon: Mother bear (actor 0)
inline SkateTrack arcticRibbon_Mother(double time, uint32_t seed) {
    SkateTrack track{};
    float lapTime = std::fmod(time, 27.0f);
    float progress = lapTime / 27.0f;
    
    // Ribbon layout: 40m straight down, turn, 40m back
    // Mother stays center, cruises smoothly
    if (progress < 0.5f) {
        // First straightaway (0-20m)
        float seg = progress * 2.0f;  // 0-1 over first half
        track.pos = glm::vec3(0.0f, 0.0f, 10.0f - seg * 20.0f);
        track.yaw = 0.0f;
    } else {
        // Return (20-40m)
        float seg = (progress - 0.5f) * 2.0f;  // 0-1 over second half
        track.pos = glm::vec3(0.0f, 0.0f, -10.0f + seg * 20.0f);
        track.yaw = 3.14159f;
    }
    
    // Figure assignment: mix of strokes and edges
    uint32_t figureHash = hashSeed(seed ^ (uint32_t)(lapTime * 4));
    track.figure = figureHash % 4;  // Mostly strokes (0) and edges (1)
    track.figurePhase = std::fmod(lapTime * 1.5f, 1.0f);
    
    return track;
}

// Arctic Ribbon: Cub 1 (actor 1)
inline SkateTrack arcticRibbon_Cub1(double time, uint32_t seed) {
    SkateTrack track{};
    float lapTime = std::fmod(time, 32.0f);  // Cubs slower: 32-sec lap vs 27-sec
    float progress = lapTime / 32.0f;
    
    // Cub stays offset left, slightly behind mother
    if (progress < 0.5f) {
        float seg = progress * 2.0f;
        track.pos = glm::vec3(-2.0f, 0.0f, 10.0f - seg * 20.0f - 1.5f);
        track.yaw = 0.0f;
    } else {
        float seg = (progress - 0.5f) * 2.0f;
        track.pos = glm::vec3(-2.0f, 0.0f, -10.0f + seg * 20.0f + 1.5f);
        track.yaw = 3.14159f;
    }
    
    uint32_t figureHash = hashSeed(seed ^ (uint32_t)(lapTime * 3));
    track.figure = figureHash % 6;  // More variety for cub
    track.figurePhase = std::fmod(lapTime * 1.2f, 1.0f);
    
    return track;
}

// Arctic Ribbon: Cub 2 (actor 2)
inline SkateTrack arcticRibbon_Cub2(double time, uint32_t seed) {
    SkateTrack track{};
    float lapTime = std::fmod(time, 32.0f);  // Same as Cub 1
    float progress = lapTime / 32.0f;
    
    // Cub stays offset right, slightly behind mother
    if (progress < 0.5f) {
        float seg = progress * 2.0f;
        track.pos = glm::vec3(2.0f, 0.0f, 10.0f - seg * 20.0f - 1.5f);
        track.yaw = 0.0f;
    } else {
        float seg = (progress - 0.5f) * 2.0f;
        track.pos = glm::vec3(2.0f, 0.0f, -10.0f + seg * 20.0f + 1.5f);
        track.yaw = 3.14159f;
    }
    
    uint32_t figureHash = hashSeed(seed ^ (uint32_t)(lapTime * 2));
    track.figure = figureHash % 6;
    track.figurePhase = std::fmod(lapTime * 1.2f, 1.0f);
    
    return track;
}

// Frozen Pond: 4 parallel lanes, skaters distributed
// Actors 3-11: 9 skaters total (2-3 per lane)
inline SkateTrack frozenPond_Skater(int actor, double time, uint32_t seed) {
    // Actor 3-5: Lane 0 (left)
    // Actor 6-7: Lane 1
    // Actor 8-9: Lane 2
    // Actor 10-11: Lane 3 (right)
    
    SkateTrack track{};
    
    int laneIdx = (actor - 3) / 3;      // Which lane: 0-3
    int posInLane = (actor - 3) % 3;    // Position within lane: 0-2
    
    // Lane geometry: parallel lanes 1.5m apart, 20m length
    float laneCenterX = -2.25f + laneIdx * 1.5f;  // -2.25, -0.75, 0.75, 2.25
    float xOffset = (posInLane - 1.0f) * 0.2f;    // -0.2, 0, +0.2 for stagger
    
    // Each skater has own lap time (variation)
    float lapTime = std::fmod(time + posInLane * 2.0f, 25.0f);  // 25-sec lap
    float progress = lapTime / 25.0f;
    
    // Figure-8 or loop pattern within lane
    // Simplified: back-and-forth
    if (progress < 0.5f) {
        float seg = progress * 2.0f;
        track.pos = glm::vec3(laneCenterX + xOffset, 0.0f, 10.0f - seg * 15.0f);
        track.yaw = 0.0f;
    } else {
        float seg = (progress - 0.5f) * 2.0f;
        track.pos = glm::vec3(laneCenterX + xOffset, 0.0f, -7.5f + seg * 15.0f);
        track.yaw = 3.14159f;
    }
    
    // Variety of figures
    uint32_t figureHash = hashSeed(seed ^ (uint32_t)(lapTime * 2.5f));
    track.figure = figureHash % 7;  // More figure diversity
    track.figurePhase = std::fmod(lapTime * 1.4f, 1.0f);
    
    return track;
}

// Superior: Large formation with 4 actors (mother + 2 cubs + 1 background)
// Actors 12-15
inline SkateTrack superior_Formation(int actor, double time, uint32_t seed) {
    // Actor 12: Mother (center, slow)
    // Actor 13: Cub 1 (left front)
    // Actor 14: Cub 2 (right front)
    // Actor 15: Background (rear center, holds distance)
    
    SkateTrack track{};
    
    float lapTime = std::fmod(time, 35.0f);  // 35-sec lap (formation timing)
    float progress = lapTime / 35.0f;
    
    // Formation traces a large oval or figure-8
    // Radius approximately 8m x 12m ellipse
    float angle = progress * 6.28318f;  // Full rotation
    float radiusX = 8.0f;
    float radiusZ = 12.0f;
    
    glm::vec3 centerPos = glm::vec3(
        radiusX * std::cos(angle),
        0.0f,
        radiusZ * std::sin(angle)
    );
    
    if (actor == 12) {
        // Mother: at center of formation
        track.pos = centerPos;
        track.yaw = angle;
    } else if (actor == 13) {
        // Cub 1: left flanking (1.2m offset)
        glm::vec3 perpLeft = glm::vec3(-std::sin(angle), 0.0f, std::cos(angle));
        track.pos = centerPos + perpLeft * 1.2f;
        track.yaw = angle;
    } else if (actor == 14) {
        // Cub 2: right flanking (1.2m offset)
        glm::vec3 perpRight = glm::vec3(std::sin(angle), 0.0f, -std::cos(angle));
        track.pos = centerPos + perpRight * 1.2f;
        track.yaw = angle;
    } else if (actor == 15) {
        // Background: 2m behind mother
        glm::vec3 behind = glm::vec3(-std::cos(angle), 0.0f, -std::sin(angle)) * 2.0f;
        track.pos = centerPos + behind;
        track.yaw = angle;
    }
    
    // Figures: mix of smooth strokes and spirals
    uint32_t figureHash = hashSeed(seed ^ (uint32_t)(lapTime * 1.2f));
    if (actor == 12) {
        track.figure = figureHash % 2;  // Mother: mainly strokes/edges (0-1)
    } else {
        track.figure = (figureHash + actor) % 4;  // Cubs: more variety
    }
    track.figurePhase = std::fmod(lapTime * 0.8f, 1.0f);
    
    return track;
}

// Main skating track dispatcher (supports all rinks)
// Actors are assigned per-postcard based on rink type:
// - Arctic Ribbon (Postcard 1): Actors 0-2 (mother + 2 cubs)
// - Frozen Pond (Postcard X): Actors 3-11 (9 skaters, 4 lanes)
// - Superior Formation (Postcard Y): Actors 12-15 (mother + 2 cubs + background)
inline SkateTrack skateTrack(int actor, double time, uint32_t seed, int rinkType = 0) {
    // rinkType: 0 = Arctic Ribbon, 1 = Frozen Pond, 2 = Superior Formation
    
    if (rinkType == 0 && actor <= 2) {
        if (actor == 0) {
            return arcticRibbon_Mother(time, seed);
        } else if (actor == 1) {
            return arcticRibbon_Cub1(time, seed);
        } else {
            return arcticRibbon_Cub2(time, seed);
        }
    } else if (rinkType == 1 && actor >= 3 && actor <= 11) {
        return frozenPond_Skater(actor, time, seed);
    } else if (rinkType == 2 && actor >= 12 && actor <= 15) {
        return superior_Formation(actor, time, seed);
    }
    
    // Fallback for other actors
    SkateTrack track{};
    track.pos = glm::vec3(0, 0, 0);
    track.yaw = 0;
    track.figure = 0;
    track.figurePhase = 0;
    return track;
}

// === SKATING FIGURE CHOREOGRAPHY ===
// Each figure has entry, peak, exit phases encoding joint angles

struct SkateFigureData {
    // Joint positions relative to root during figure execution
    // (Phase 0-1 interpolates from entry → peak → exit)
    glm::vec3 leftFootPos;
    glm::vec3 rightFootPos;
    glm::vec3 leftKneePos;
    glm::vec3 rightKneePos;
    glm::vec3 torsoOffset;
    float torsoTilt;
    bool bladeContact;  // True if blade should be on ice
};

inline SkateFigureData getFigureData(uint8_t figure, float phase) {
    SkateFigureData fd{};
    
    // Normalize phase to entry/peak/exit:
    // 0.0-0.33: entry
    // 0.33-0.67: peak
    // 0.67-1.0: exit
    
    float t = phase;  // 0-1
    
    if (figure == Stroke) {
        // Stroke: strong push-off, extension, recovery
        if (t < 0.33f) {
            // Entry: both feet together, weight settled
            float s = t / 0.33f;
            fd.leftFootPos = glm::vec3(-0.15f, 0.0f, s * -0.2f);
            fd.rightFootPos = glm::vec3(0.15f, 0.0f, s * 0.2f);
            fd.bladeContact = true;
        } else if (t < 0.67f) {
            // Peak: one leg extended, one knee bent (power phase)
            float s = (t - 0.33f) / 0.33f;
            fd.leftFootPos = glm::vec3(-0.15f, 0.0f, -0.5f - s * 0.3f);
            fd.rightFootPos = glm::vec3(0.15f, 0.0f, 0.5f + s * 0.2f);
            fd.leftKneePos = glm::vec3(-0.1f, -0.3f, -0.3f);
            fd.rightKneePos = glm::vec3(0.1f, -0.1f, 0.3f);
            fd.bladeContact = true;
        } else {
            // Exit: recovery, weight transfer
            float s = (t - 0.67f) / 0.33f;
            fd.leftFootPos = glm::mix(glm::vec3(-0.15f, 0.0f, -0.8f), glm::vec3(-0.15f, 0.0f, 0.0f), s);
            fd.rightFootPos = glm::mix(glm::vec3(0.15f, 0.0f, 0.7f), glm::vec3(0.15f, 0.0f, 0.0f), s);
            fd.bladeContact = true;
        }
    } else if (figure == EdgeChange) {
        // Edge transition: shift weight side to side
        float swing = std::sin(t * 3.14159f) * 0.4f;
        fd.leftFootPos = glm::vec3(-0.2f + swing * 0.3f, 0.0f, -0.3f);
        fd.rightFootPos = glm::vec3(0.2f - swing * 0.3f, 0.0f, 0.3f);
        fd.torsoTilt = swing * 0.1f;  // Lean into turn
        fd.bladeContact = true;
    } else if (figure == Corner) {
        // Corner: tight turn, inside leg plants, outside leg swings
        float turnAngle = t * 1.57f;  // 0 to ~90 degrees
        fd.leftFootPos = glm::vec3(-0.15f, 0.0f, -0.2f);  // Inside plant
        fd.rightFootPos = glm::vec3(0.15f + t * 0.3f, 0.0f, t * 0.5f);  // Outside sweep
        fd.torsoTilt = t * 0.2f;
        fd.bladeContact = true;
    } else if (figure == Pivot) {
        // Pivot: spinning stop, increasing rotation
        fd.leftFootPos = glm::vec3(-0.1f, 0.0f, 0.0f);
        fd.rightFootPos = glm::vec3(0.1f, 0.0f, 0.0f);
        // Rotation handled separately in skatePose
        fd.bladeContact = true;
    } else if (figure == Spiral) {
        // Spiral: continuous turn with radius increase
        float radius = 2.0f + t * 2.0f;  // Growing spiral
        float angle = t * 6.28318f;  // Full rotation
        fd.leftFootPos = glm::vec3(
            radius * std::cos(angle) - 0.15f,
            0.0f,
            radius * std::sin(angle) - 0.3f
        );
        fd.rightFootPos = glm::vec3(
            radius * std::cos(angle + 0.3f) + 0.15f,
            0.0f,
            radius * std::sin(angle + 0.3f) + 0.3f
        );
        fd.bladeContact = true;
    } else if (figure == Jump) {
        // Jump: crouch, airborne, landing
        if (t < 0.33f) {
            // Crouch
            float s = t / 0.33f;
            fd.torsoOffset = glm::vec3(0, -0.3f * s, 0);
            fd.leftKneePos = glm::vec3(-0.1f, -0.5f * s, 0);
            fd.rightKneePos = glm::vec3(0.1f, -0.5f * s, 0);
            fd.bladeContact = true;
        } else if (t < 0.67f) {
            // Airborne
            float s = (t - 0.33f) / 0.33f;
            fd.torsoOffset = glm::vec3(0, 0.5f * s, 0);
            fd.leftFootPos = glm::vec3(-0.1f, 0.3f, -0.1f);
            fd.rightFootPos = glm::vec3(0.1f, 0.3f, 0.1f);
            fd.bladeContact = false;
        } else {
            // Landing
            float s = (t - 0.67f) / 0.33f;
            fd.leftFootPos = glm::vec3(-0.1f, -0.3f * s, -0.2f * s);
            fd.rightFootPos = glm::vec3(0.1f, -0.3f * s, 0.2f * s);
            fd.torsoOffset = glm::vec3(0, 0.5f * (1.0f - s), 0);
            fd.bladeContact = s > 0.5f;
        }
    } else if (figure == ShootDuck) {
        // Shoot-duck: legs extend forward in acceleration crouch
        float crouch = std::sin(t * 3.14159f) * 0.2f;
        fd.torsoOffset = glm::vec3(0, -crouch, 0);
        fd.leftFootPos = glm::vec3(-0.15f, -0.1f, 0.4f - t * 0.2f);
        fd.rightFootPos = glm::vec3(0.15f, -0.1f, 0.4f - t * 0.2f);
        fd.bladeContact = true;
    } else if (figure == TravelingLunge) {
        // Lunge: forward reach with extended leg
        float extend = std::sin(t * 3.14159f);
        fd.leftFootPos = glm::vec3(-0.1f, 0.0f, -0.1f - extend * 0.5f);
        fd.rightFootPos = glm::vec3(0.1f, 0.0f, 0.4f + extend * 0.3f);
        fd.rightKneePos = glm::vec3(0.1f, -0.2f * extend, 0.3f);
        fd.bladeContact = true;
    } else if (figure == SpreadEagle) {
        // Spread-eagle: both legs extended wide, gliding
        fd.leftFootPos = glm::vec3(-0.5f - t * 0.2f, 0.0f, -0.2f);
        fd.rightFootPos = glm::vec3(0.5f + t * 0.2f, 0.0f, 0.2f);
        fd.torsoOffset = glm::vec3(0, 0.1f, 0);
        fd.bladeContact = true;
    } else {
        // TwoFootSlalom: zigzag with both feet in contact
        float zigzag = std::sin(t * 6.28318f) * 0.3f;
        fd.leftFootPos = glm::vec3(-0.15f + zigzag, 0.0f, t * -0.4f);
        fd.rightFootPos = glm::vec3(0.15f - zigzag, 0.0f, t * -0.4f);
        fd.bladeContact = true;
    }
    
    return fd;
}

// Convert track to articulated pose
inline Pose skatePose(const Skeleton&, int actor, const SkateTrack& track) {
    Pose p{};
    p.bones.resize(Skeleton::COUNT);
    p.world = track.pos;
    p.yaw = track.yaw;
    
    // Get figure choreography
    SkateFigureData fd = getFigureData(track.figure, track.figurePhase);
    
    // Initialize all bones to neutral
    for (size_t i = 0; i < Skeleton::COUNT; i++) {
        p.bones[i].pos = glm::vec3(0, 0, 0);
        p.bones[i].rot = glm::quat(1, 0, 0, 0);
    }
    
    // Apply figure data to skeleton
    if (Skeleton::Root < Skeleton::COUNT) {
        p.bones[Skeleton::Root].pos = fd.torsoOffset;
    }
    
    if (Skeleton::Spine < Skeleton::COUNT) {
        p.bones[Skeleton::Spine].pos = fd.torsoOffset * 0.5f;
        // Tilt along X axis (forward/back lean)
        float tilt = fd.torsoTilt;
        p.bones[Skeleton::Spine].rot = glm::quat(std::cos(tilt * 0.5f), std::sin(tilt * 0.5f), 0, 0);
    }
    
    // Left leg
    if (Skeleton::LeftHip < Skeleton::COUNT) {
        p.bones[Skeleton::LeftHip].pos.x = -0.15f;
    }
    if (Skeleton::LeftThigh < Skeleton::COUNT) {
        p.bones[Skeleton::LeftThigh].pos = glm::vec3(0, 0, fd.leftFootPos.z * 0.5f);
    }
    if (Skeleton::LeftCalf < Skeleton::COUNT) {
        p.bones[Skeleton::LeftCalf].pos = fd.leftKneePos + glm::vec3(0, 0, fd.leftFootPos.z * 0.5f);
    }
    if (Skeleton::LeftFoot < Skeleton::COUNT) {
        p.bones[Skeleton::LeftFoot].pos = fd.leftFootPos;
    }
    
    // Right leg
    if (Skeleton::RightHip < Skeleton::COUNT) {
        p.bones[Skeleton::RightHip].pos.x = 0.15f;
    }
    if (Skeleton::RightThigh < Skeleton::COUNT) {
        p.bones[Skeleton::RightThigh].pos = glm::vec3(0, 0, fd.rightFootPos.z * 0.5f);
    }
    if (Skeleton::RightCalf < Skeleton::COUNT) {
        p.bones[Skeleton::RightCalf].pos = fd.rightKneePos + glm::vec3(0, 0, fd.rightFootPos.z * 0.5f);
    }
    if (Skeleton::RightFoot < Skeleton::COUNT) {
        p.bones[Skeleton::RightFoot].pos = fd.rightFootPos;
    }
    
    // Extra rotation for spins (Pivot figure)
    if (track.figure == Pivot) {
        float spinAngle = track.figurePhase * 6.28318f * 2.0f;  // 2 full rotations during figure
        p.yaw += spinAngle;
    }
    
    return p;
}

// === Walking Gaits ===
enum WalkRole : uint8_t {
    AdultNormal = 0,
    ChildSmall = 1,
    SledPullerLoaded = 2,
    WorkerElf = 3,
};

struct WalkTrack {
    glm::vec3 pos;
    float yaw;
    uint8_t stride;      // Which leg is forward
    float stridePhase;   // 0–1 within stride
};

inline WalkTrack walkTrack(WalkRole role, double time, uint32_t seed, const glm::vec3& route_start, const glm::vec3& route_end) {
    WalkTrack track{};
    
    // Role determines stride period: adult 0.9s, child 0.65s, loaded 1.05s, elf 0.67s
    float stridePeriod = role == AdultNormal ? 0.9f : (role == ChildSmall ? 0.65f : (role == SledPullerLoaded ? 1.05f : 0.67f));
    
    // Progress along route
    float routeTime = std::fmod(time, 30.0f);  // 30-second walk loop
    float progress = routeTime / 30.0f;
    
    track.pos = glm::mix(route_start, route_end, progress);
    track.yaw = std::atan2(route_end.z - route_start.z, route_end.x - route_start.x);
    
    float strideTime = std::fmod(time, stridePeriod);
    track.stride = std::fmod(time / stridePeriod, 2.0f) > 1.0f ? 1 : 0;
    track.stridePhase = strideTime / stridePeriod;
    
    return track;
}

inline Pose walkPose(const Skeleton&, WalkRole role, const WalkTrack& track) {
    Pose p{};
    p.bones.resize(Skeleton::COUNT);
    p.world = track.pos;
    p.yaw = track.yaw;
    
    for (size_t i = 0; i < Skeleton::COUNT; i++) {
        p.bones[i].pos = glm::vec3(0, 0, 0);
        p.bones[i].rot = glm::quat(1, 0, 0, 0);
    }
    
    // Stride animation: sinusoidal leg swing
    float strideAmplitude = 0.3f;  // Forward reach
    float swing = std::sin(track.stridePhase * 3.14159f);
    
    // Role-specific variations
    float strideLength = 1.0f;
    float armSwing = 0.2f;
    float headBobAmount = 0.05f;
    float torsoHeight = 0.0f;
    
    if (role == AdultNormal) {
        strideLength = 0.6f;
        armSwing = 0.2f;
        headBobAmount = 0.05f;
        torsoHeight = 0.0f;
    } else if (role == ChildSmall) {
        strideLength = 0.4f;  // Shorter strides
        armSwing = 0.25f;     // More exaggerated
        headBobAmount = 0.03f;
        torsoHeight = -0.3f;  // Shorter overall
    } else if (role == SledPullerLoaded) {
        strideLength = 0.5f;  // Shorter (laden)
        armSwing = 0.1f;      // Dampened (holding rope)
        headBobAmount = 0.04f;
        torsoHeight = -0.1f;  // Bent forward
    } else if (role == WorkerElf) {
        strideLength = 0.35f; // Even shorter
        armSwing = 0.3f;      // Quick arm movement
        headBobAmount = 0.04f;
        torsoHeight = -0.4f;  // Elf is shorter
    }
    
    // Apply torso height offset
    if (Skeleton::Root < Skeleton::COUNT) {
        p.bones[Skeleton::Root].pos.y = torsoHeight;
    }
    
    // Leading leg extends forward, trailing leg extends back
    uint8_t leadLeg = track.stride;
    uint8_t trailLeg = 1 - track.stride;
    
    if (Skeleton::LeftThigh < Skeleton::COUNT && Skeleton::RightThigh < Skeleton::COUNT) {
        if (leadLeg == 0) {
            // Left leg leads
            p.bones[Skeleton::LeftThigh].pos.z = swing * strideAmplitude;
            p.bones[Skeleton::LeftCalf].pos.z = swing * strideAmplitude * 0.5f;
            p.bones[Skeleton::RightThigh].pos.z = -swing * strideAmplitude * 0.5f;
            p.bones[Skeleton::RightCalf].pos.z = -swing * strideAmplitude * 0.3f;
        } else {
            // Right leg leads
            p.bones[Skeleton::RightThigh].pos.z = swing * strideAmplitude;
            p.bones[Skeleton::RightCalf].pos.z = swing * strideAmplitude * 0.5f;
            p.bones[Skeleton::LeftThigh].pos.z = -swing * strideAmplitude * 0.5f;
            p.bones[Skeleton::LeftCalf].pos.z = -swing * strideAmplitude * 0.3f;
        }
    }
    
    // Arm swing (opposite to leading leg)
    if (Skeleton::LeftArm < Skeleton::COUNT && Skeleton::RightArm < Skeleton::COUNT) {
        if (leadLeg == 0) {
            // Left leg forward → right arm forward
            p.bones[Skeleton::RightArm].pos.z = swing * armSwing;
            p.bones[Skeleton::LeftArm].pos.z = -swing * armSwing;
        } else {
            // Right leg forward → left arm forward
            p.bones[Skeleton::LeftArm].pos.z = swing * armSwing;
            p.bones[Skeleton::RightArm].pos.z = -swing * armSwing;
        }
    }
    
    // Head bobs with stride rhythm
    if (Skeleton::Head < Skeleton::COUNT) {
        p.bones[Skeleton::Head].pos.y = std::sin(track.stridePhase * 3.14159f) * headBobAmount;
    }
    
    // Bent stance for loaded sled puller or elf crouching
    if (role == SledPullerLoaded || role == WorkerElf) {
        if (Skeleton::Spine < Skeleton::COUNT) {
            p.bones[Skeleton::Spine].pos.y = -0.1f;
            // Slight forward tilt
            p.bones[Skeleton::Spine].rot = glm::quat(std::cos(0.1f), std::sin(0.1f), 0, 0);
        }
    }
    
    return p;
}

// === Scene-Specific Choreography ===
// Snowball throws, builder crouch, elf ladder work, sled descent, etc.
// (Scaffolded for Phase 2b implementation)

struct SceneAction {
    enum Type : uint8_t {
        SnowballThrow = 0,
        SnowballCatch = 1,
        BuilderCrouch = 2,
        SledPull = 3,
        ElfClimb = 4,
        YetiStomp = 5,
    };
};

// Placeholder for scene-specific poses (expanded in Phase 2b)
inline Pose sceneActionPose(const Skeleton& skeleton, SceneAction::Type action, double time, uint32_t seed) {
    Pose p{};
    p.bones.resize(Skeleton::COUNT);
    for (size_t i = 0; i < Skeleton::COUNT; i++) {
        p.bones[i].pos = glm::vec3(0, 0, 0);
        p.bones[i].rot = glm::quat(1, 0, 0, 0);
    }
    // TODO: Implement per-action choreography (Phase 2b)
    return p;
}

// === SNOWBALL PLAY ===
// 5 courts with active throws, catches, dodges, stamping

enum SnowballCourt : uint8_t {
    NearGate = 0,     // Court 1: near main gate
    LeftMarket = 1,   // Court 2: left of market
    CentralPlaza = 2, // Court 3: central plaza
    RightPath = 3,    // Court 4: right path
    FarGarden = 4,    // Court 5: far garden
    COUNT_COURTS = 5
};

struct SnowballTrack {
    glm::vec3 pos;              // Thrower position
    float yaw;                  // Facing direction
    uint8_t action;             // SnowballAction
    float actionPhase;          // 0-1 within action (wind-up, throw, follow-through)
    glm::vec3 ballTrajPos;      // Ball position (if in flight)
    bool ballInHand;            // True if holding ball, false if thrown
    float dodgeIntensity;       // Dodge urgency (0-1)
};

enum SnowballAction : uint8_t {
    WindUp = 0,        // Preparing to throw (3 frames)
    Throw = 1,         // Ball release (1 frame peak)
    FollowThrough = 2, // Post-throw (2 frames)
    Catch = 3,         // Receiving ball
    Dodge = 4,         // Evading incoming ball
    Stamp = 5,         // Celebratory or frustration stomp
};

// Generate snowball action for given actor and time
inline SnowballTrack snowballTrack(int actorId, double time, uint32_t seed, SnowballCourt court) {
    SnowballTrack track{};
    
    // Court positions (approximate)
    glm::vec3 courtCenters[] = {
        glm::vec3(-3.0f, 0.0f, 5.0f),   // NearGate
        glm::vec3(-6.0f, 0.0f, 0.0f),   // LeftMarket
        glm::vec3(0.0f, 0.0f, 0.0f),    // CentralPlaza
        glm::vec3(6.0f, 0.0f, -2.0f),   // RightPath
        glm::vec3(2.0f, 0.0f, -8.0f),   // FarGarden
    };
    
    glm::vec3 courtCenter = courtCenters[court];
    
    // Actors distribute around court (2-3 per court)
    int actorInCourt = (actorId % 3);  // 0, 1, 2
    float angleOffset = (actorInCourt * 2.0944f);  // 120° spacing
    float courtRadius = 2.0f;
    
    track.pos = courtCenter + glm::vec3(
        courtRadius * std::cos(angleOffset),
        0.0f,
        courtRadius * std::sin(angleOffset)
    );
    
    // Action cycle: 8-second loop
    float cycleTime = std::fmod(time, 8.0f);
    uint32_t actionHash = hashSeed(seed ^ (uint32_t)(time * 2));
    
    // Action sequence
    if (cycleTime < 1.0f) {
        // Wind up (0-1s)
        track.action = WindUp;
        track.actionPhase = cycleTime;
        track.ballInHand = true;
        track.yaw = angleOffset + 1.57f;  // Face toward center
    } else if (cycleTime < 1.2f) {
        // Throw (1.0-1.2s)
        track.action = Throw;
        track.actionPhase = (cycleTime - 1.0f) / 0.2f;
        track.ballInHand = false;
        // Ball trajectory: simple parabola toward center
        float ballProgress = track.actionPhase;
        float ballDist = ballProgress * 3.0f;
        float ballHeight = std::sin(ballProgress * 3.14159f) * 0.5f;
        track.ballTrajPos = track.pos + glm::vec3(
            (courtCenter.x - track.pos.x) * ballProgress * 0.5f,
            ballHeight,
            (courtCenter.z - track.pos.z) * ballProgress * 0.5f
        );
    } else if (cycleTime < 2.0f) {
        // Follow-through (1.2-2.0s)
        track.action = FollowThrough;
        track.actionPhase = (cycleTime - 1.2f) / 0.8f;
        track.ballInHand = false;
    } else if (cycleTime < 3.5f) {
        // Idle/reposition (2.0-3.5s)
        track.action = (actionHash % 100 < 60) ? Stamp : Catch;
        track.actionPhase = std::fmod(cycleTime - 2.0f, 1.5f) / 1.5f;
        track.ballInHand = (actionHash % 100 < 70);
    } else if (cycleTime < 5.0f) {
        // Dodge or catch incoming (3.5-5.0s)
        uint32_t incomingHash = hashSeed(seed ^ actorId);
        track.action = (incomingHash % 100 < 40) ? Dodge : Catch;
        track.actionPhase = std::fmod(cycleTime - 3.5f, 1.5f) / 1.5f;
        
        if (track.action == Dodge) {
            track.dodgeIntensity = std::sin(track.actionPhase * 3.14159f);
            // Dodge sideways
            track.pos += glm::vec3(track.dodgeIntensity * 0.5f, 0.0f, 0.0f);
        } else {
            track.ballInHand = true;
        }
    } else {
        // Reset to wind-up
        track.action = WindUp;
        track.actionPhase = (cycleTime - 5.0f) / 3.0f;
        track.ballInHand = true;
    }
    
    return track;
}

// === CONTACT ENFORCEMENT ===
// Measure and validate blade-ice contact throughout skating motion

struct ContactPoint {
    glm::vec3 worldPos;
    float gap;              // Distance from ice surface (0 = on ice, >0 = gap)
    bool isBladeContact;    // True for blades, false for other body parts
    bool penetrating;       // True if gap < 0 (sinking into ice)
};

inline ContactPoint getBladeContact(const Pose& pose, const SkateFigureData& fd) {
    ContactPoint cp{};
    
    // Both blades contact ice when foot is on ground
    // Model: blade tip is 0.01m (1cm) below foot position
    
    // Left blade
    glm::vec3 leftBladeWorld = pose.world + glm::rotateY(pose.bones[Skeleton::LeftFoot].pos, pose.yaw);
    cp.worldPos = leftBladeWorld;
    cp.gap = leftBladeWorld.y - 0.01f;  // Ice surface at Y=0; blade 1cm below foot
    cp.isBladeContact = fd.bladeContact;
    cp.penetrating = cp.gap < 0;
    
    // Tolerance: gap should be 0 ± 1.3mm when blade is in contact
    if (fd.bladeContact && cp.gap > 0.0013f) {
        // Gap too large; adjust skating pose
        // In practice, would trigger pose adjustment
    }
    
    return cp;
}

inline glm::vec3 rotateY(glm::vec3 v, float yaw) {
    return glm::vec3(
        v.x * std::cos(yaw) - v.z * std::sin(yaw),
        v.y,
        v.x * std::sin(yaw) + v.z * std::cos(yaw)
    );
}

// Generate pose for snowball actions
inline Pose snowballActionPose(const Skeleton&, const SnowballTrack& track) {
    Pose p{};
    p.bones.resize(Skeleton::COUNT);
    p.world = track.pos;
    p.yaw = track.yaw;
    
    for (size_t i = 0; i < Skeleton::COUNT; i++) {
        p.bones[i].pos = glm::vec3(0, 0, 0);
        p.bones[i].rot = glm::quat(1, 0, 0, 0);
    }
    
    if (track.action == WindUp) {
        // Crouch and wind up for throw
        float windup = track.actionPhase;
        if (Skeleton::Root < Skeleton::COUNT) {
            p.bones[Skeleton::Root].pos.y = -0.2f * windup;
        }
        // Raise arm back
        if (Skeleton::RightArm < Skeleton::COUNT) {
            p.bones[Skeleton::RightArm].pos = glm::vec3(0.2f, 0.3f * windup, -0.4f * windup);
        }
        if (Skeleton::RightForearm < Skeleton::COUNT) {
            p.bones[Skeleton::RightForearm].pos = glm::vec3(0, 0, -0.3f * windup);
        }
    } else if (track.action == Throw) {
        // Explosive throw motion
        float throwPhase = track.actionPhase;
        if (Skeleton::Root < Skeleton::COUNT) {
            p.bones[Skeleton::Root].pos.y = -0.1f * (1.0f - throwPhase);
        }
        // Arm extends forward explosively
        if (Skeleton::RightArm < Skeleton::COUNT) {
            p.bones[Skeleton::RightArm].pos = glm::vec3(
                0.3f * throwPhase,
                0.2f * (1.0f - throwPhase),
                0.5f * throwPhase
            );
        }
        if (Skeleton::RightForearm < Skeleton::COUNT) {
            p.bones[Skeleton::RightForearm].pos = glm::vec3(
                0.2f * throwPhase,
                0,
                0.3f * throwPhase
            );
        }
    } else if (track.action == FollowThrough) {
        // Settle after throw
        float settle = track.actionPhase;
        if (Skeleton::RightArm < Skeleton::COUNT) {
            p.bones[Skeleton::RightArm].pos = glm::vec3(
                0.3f * (1.0f - settle),
                0.1f * (1.0f - settle),
                0.5f * (1.0f - settle)
            );
        }
    } else if (track.action == Catch) {
        // Hands up to catch
        if (Skeleton::LeftArm < Skeleton::COUNT) {
            p.bones[Skeleton::LeftArm].pos = glm::vec3(-0.2f, 0.3f, 0.3f);
        }
        if (Skeleton::RightArm < Skeleton::COUNT) {
            p.bones[Skeleton::RightArm].pos = glm::vec3(0.2f, 0.3f, 0.3f);
        }
    } else if (track.action == Dodge) {
        // Dodge away from incoming
        float dodge = track.actionPhase;
        float evasion = std::sin(dodge * 3.14159f);
        
        if (Skeleton::Root < Skeleton::COUNT) {
            // Lean away
            p.bones[Skeleton::Root].pos.x = evasion * 0.3f;
            p.bones[Skeleton::Root].pos.y = evasion * 0.2f;
        }
        if (Skeleton::Spine < Skeleton::COUNT) {
            // Twist torso
            float twist = evasion * 0.15f;
            p.bones[Skeleton::Spine].rot = glm::quat(
                std::cos(twist * 0.5f), std::sin(twist * 0.5f), 0, 0
            );
        }
    } else if (track.action == Stamp) {
        // Foot stamp (celebration or frustration)
        if (Skeleton::RightFoot < Skeleton::COUNT) {
            float stomp = std::sin(track.actionPhase * 3.14159f);
            p.bones[Skeleton::RightFoot].pos.y = -0.3f * stomp;
        }
    }
    
    return p;
}

#endif
