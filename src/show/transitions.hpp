#pragma once
// Christmas scene transitions (Phase J, docs/spec/transitions.md).
// Deterministic seeded selection with category weights, anti-repetition rules,
// and per-card focal anchors for Match-Cut Object Zoom.
#include <cstdint>
#include <vector>

namespace wp {

enum class Story;
struct Card;

enum class Transition : int {
    Crossfade = 0,       // Classic Crossfade (baseline)
    Whiteout = 1,        // Whiteout Snowfall Surge (§2.1)
    FrostWipe = 2,       // Frost Wipe: Crystallize & Defrost (§2.2)
    Bokeh = 3,           // Christmas Bokeh Defocus Bloom (§5)
    Ember = 4,           // Candlelight Ember Dissolve (§5)
    SlideIn = 5,         // Postcard Slide-In / Deck Shuffle (§5)
    Starburst = 6,       // Golden Starburst / Bethlehem Iris (§5)
    PageTurn = 7,        // Storybook Page Turn (§5)
    Ribbon = 8,          // Gift-Wrap Ribbon Unwrap (§5)
    SnowGlobe = 9,       // Snow Globe Shake (§5)
    MatchCut = 10,       // Match-Cut Object Zoom (§3)
    WipeClaudia = 11,    // Claudia Walk-Past Wipe (§4.4)
    WipeHorseSleigh = 12,// Horse and Sleigh Cover Wipe (§4.2)
    WipeSantaSleigh = 13,// Santa's Sled Sweep Reveal (§4.3)
    WipeDeer = 14,       // Galloping Deer / Reindeer Wipe (§4.5)
    WipeBear = 15,       // Lumbering Polar Bear Wipe (§4.5)
    WipeOwl = 16,        // Swooping Snowy Owl Wipe (§4.5)
    Count = 17
};

enum class TransitionCategory : int {
    Atmospheric = 0,     // ~50%: Whiteout, FrostWipe, Bokeh, Ember, Crossfade
    ActorWipe = 1,       // ~25%: Claudia, Horse & Sleigh, Santa's Sled, Deer, Bear, Owl
    MatchCutPostcard = 2 // ~25%: MatchCut, SlideIn, PageTurn, Starburst, SnowGlobe, Ribbon
};

enum class AnchorCategory : int {
    Present = 0,
    Tree = 1,
    Animal = 2,
    Water = 3,
    Count = 4
};

struct FocalAnchor {
    AnchorCategory category = AnchorCategory::Tree;
    float u = 0.5f, v = 0.5f;   // normalized screen coordinates in 1280x600
    float maxZoom = 3.5f;
};

struct FadePlan {
    Transition id = Transition::Crossfade;
    uint32_t seed = 0;          // deterministic per-fade seed
    float shaderSeed = 0.f;     // normalized float seed for PS_Blend
    float extra[4] = {};        // MatchCut: (uv0.x, uv0.y, uv1.x, uv1.y); Wipe: (edgeX, dir, soft, sparkle)
    float wipeDir = 1.f;        // +1 left->right, -1 right->left
    int anchorCategory = -1;    // >=0 when MatchCut matched a category
};

const char* transitionName(Transition t);
const char* transitionKey(Transition t);
const char* categoryName(TransitionCategory c);
const char* anchorName(AnchorCategory a);
TransitionCategory transitionCategory(Transition t);
bool isActorWipe(Transition t);
// Parses either an integer id ("0".."16") or a key name ("whiteout", "frost", "claudia", etc.). Returns -1 if unknown.
int parseTransition(const char* s);

// Focal anchors for a card (story + plate) used by Match-Cut Object Zoom.
std::vector<FocalAnchor> cardAnchors(Story story, int plate);
// Finds a shared anchor pair between two cards, chosen deterministically from `seed`. Returns false if none match.
bool matchAnchorPair(const Card& from, const Card& to, uint32_t seed, FocalAnchor& a, FocalAnchor& b);

// Picks the next transition deterministically from `seed` under the spec weights (~50/25/25)
// and anti-repetition rules (no consecutive actor wipes, no consecutive match-cuts, no exact id within 5 cards).
FadePlan pickTransition(const Card& from, const Card& to, uint32_t seed, const Transition* recent, int recentCount);

// Builds a FadePlan for a specific forced transition id (used by wp-tool contact sheets).
FadePlan makeFadePlan(Transition id, const Card& from, const Card& to, uint32_t seed);

} // namespace wp
