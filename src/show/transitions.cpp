#include "transitions.hpp"
#include "show.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

namespace wp {

const char* transitionName(Transition t) {
    static const char* names[] = {
        "Classic crossfade",
        "Whiteout snowfall",
        "Frost wipe",
        "Christmas bokeh",
        "Candlelight ember",
        "Postcard slide-in",
        "Golden starburst",
        "Storybook page turn",
        "Gift-wrap ribbon",
        "Snow globe shake",
        "Match-cut zoom",
        "Claudia walk-past",
        "Horse and sleigh wipe",
        "Santa's sled sweep",
        "Galloping deer wipe",
        "Polar bear wipe",
        "Swooping owl wipe"
    };
    int i = int(t);
    return (i >= 0 && i < int(Transition::Count)) ? names[i] : "Classic crossfade";
}

const char* transitionKey(Transition t) {
    static const char* keys[] = {
        "crossfade", "whiteout", "frost", "bokeh", "ember",
        "slide", "starburst", "pageturn", "ribbon", "snowglobe",
        "matchcut", "claudia", "horse", "santa", "deer", "bear", "owl"
    };
    int i = int(t);
    return (i >= 0 && i < int(Transition::Count)) ? keys[i] : "crossfade";
}

const char* categoryName(TransitionCategory c) {
    switch (c) {
    case TransitionCategory::Atmospheric: return "Atmospheric";
    case TransitionCategory::ActorWipe: return "ActorWipe";
    default: return "MatchCut/Postcard";
    }
}

const char* anchorName(AnchorCategory a) {
    switch (a) {
    case AnchorCategory::Present: return "Present";
    case AnchorCategory::Tree: return "Tree";
    case AnchorCategory::Animal: return "Animal";
    default: return "Water";
    }
}

TransitionCategory transitionCategory(Transition t) {
    int i = int(t);
    if (i <= int(Transition::Ember)) return TransitionCategory::Atmospheric;
    if (i >= int(Transition::WipeClaudia)) return TransitionCategory::ActorWipe;
    return TransitionCategory::MatchCutPostcard;
}

bool isActorWipe(Transition t) {
    return transitionCategory(t) == TransitionCategory::ActorWipe;
}

int parseTransition(const char* s) {
    if (!s || !*s) return -1;
    bool digits = true;
    for (const char* p = s; *p; ++p) if (!std::isdigit(static_cast<unsigned char>(*p)) && !(p == s && *p == '-')) { digits = false; break; }
    if (digits) {
        int v = std::atoi(s);
        if (v >= -1 && v < int(Transition::Count)) return v;
        return -1;
    }
    std::string lo;
    for (const char* p = s; *p; ++p) lo += char(std::tolower(static_cast<unsigned char>(*p)));
    if (lo == "styleswitch" || lo == "style") return -1;
    for (int i = 0; i < int(Transition::Count); ++i) {
        if (lo == transitionKey(Transition(i))) return i;
    }
    return -1;
}

std::vector<FocalAnchor> cardAnchors(Story story, int plate) {
    std::vector<FocalAnchor> a;
    auto add = [&](AnchorCategory cat, float px, float py, float z = 3.5f) {
        a.push_back({cat, std::clamp(px / 1280.f, 0.12f, 0.88f), std::clamp(py / 600.f, 0.15f, 0.85f), z});
    };

    // Plate-level scenery anchors (verified against sets.cpp and docs/spec/scenes.md).
    switch (plate) {
    case 1:  // Yellowstone Falls: river & plunge fall, grand tree at left
        add(AnchorCategory::Water, 610, 390, 3.6f);
        add(AnchorCategory::Tree, 175, 340, 3.2f);
        break;
    case 2:  // Blue-hour clearing: spruce & lit cabin trees
        add(AnchorCategory::Tree, 730, 410, 3.4f);
        break;
    case 3:  // Lantern Court: grand tree & presents at (640, 525)
        add(AnchorCategory::Tree, 640, 385, 3.5f);
        add(AnchorCategory::Present, 640, 515, 3.6f);
        break;
    case 4:  // Cathedral Valley: two lit spruces E (1137,568) & W (518,545)
        add(AnchorCategory::Tree, 518, 410, 3.4f);
        break;
    case 5:  // Canyon at night: decorated treetop (405, 554) & river
        add(AnchorCategory::Tree, 405, 360, 3.4f);
        add(AnchorCategory::Water, 660, 520, 3.5f);
        break;
    case 6:  // Canyon river crop + grand tree & presents
        add(AnchorCategory::Water, 640, 480, 3.5f);
        add(AnchorCategory::Tree, 430, 370, 3.4f);
        add(AnchorCategory::Present, 430, 510, 3.6f);
        break;
    case 7:  // Canyon river crop + tree
        add(AnchorCategory::Water, 640, 480, 3.5f);
        add(AnchorCategory::Tree, 390, 380, 3.4f);
        break;
    case 8:  // Canyon river + grand tree & presents
        add(AnchorCategory::Water, 680, 490, 3.5f);
        add(AnchorCategory::Tree, 240, 360, 3.3f);
        add(AnchorCategory::Present, 240, 470, 3.5f);
        break;
    case 9:  // Canyon river crop + grand tree & presents
        add(AnchorCategory::Water, 640, 490, 3.5f);
        add(AnchorCategory::Tree, 420, 370, 3.4f);
        add(AnchorCategory::Present, 420, 510, 3.6f);
        break;
    case 10: // Wreath Cabin: snowy evergreens beside porch
        add(AnchorCategory::Tree, 310, 340, 3.2f);
        break;
    case 11: // Mountain Avenue: lit street spruces
        add(AnchorCategory::Tree, 420, 400, 3.3f);
        break;
    case 13: // Ribbon Rink: glossy pond ice + grand tree at (845, 27m)
        add(AnchorCategory::Water, 640, 465, 3.5f);
        add(AnchorCategory::Tree, 845, 290, 3.4f);
        break;
    case 14: // Lighthouse / Owl night: sea water + cliff spruce
        add(AnchorCategory::Water, 640, 430, 3.5f);
        add(AnchorCategory::Tree, 230, 320, 3.2f);
        break;
    case 15: // Canyon river wide + grand tree & presents
        add(AnchorCategory::Water, 690, 480, 3.5f);
        add(AnchorCategory::Tree, 390, 350, 3.4f);
        add(AnchorCategory::Present, 390, 465, 3.5f);
        break;
    case 16: // Sunlit clearing: grand tree & presents at (820, 560)
        add(AnchorCategory::Tree, 820, 405, 3.5f);
        add(AnchorCategory::Present, 820, 540, 3.6f);
        break;
    case 17: // Aurora night: lit grand tree by cabin at (320)
        add(AnchorCategory::Tree, 320, 380, 3.4f);
        break;
    case 18: // Desert / salt flats: grand tree & presents at (480, 560)
        add(AnchorCategory::Tree, 480, 405, 3.5f);
        add(AnchorCategory::Present, 480, 540, 3.6f);
        break;
    case 19: // Desert night: grand tree & presents at (200, 598)
        add(AnchorCategory::Tree, 220, 420, 3.4f);
        add(AnchorCategory::Present, 220, 545, 3.5f);
        break;
    case 20: // Superior Shore: Lake Superior water / frozen ice + shore spruces
        add(AnchorCategory::Water, 640, 460, 3.6f);
        add(AnchorCategory::Tree, 240, 340, 3.2f);
        break;
    case 21: // Driftless town: festive storefront tree
        add(AnchorCategory::Tree, 400, 380, 3.2f);
        break;
    case 22: // Glacier Alpenglow Clearing: Lake McDonald ice + Glacier Christmas fir
        add(AnchorCategory::Tree, 908, 345, 3.6f);
        add(AnchorCategory::Water, 440, 415, 3.5f);
        break;
    case 23: // Arctic Shore: pack ice & open lead
        add(AnchorCategory::Water, 640, 375, 3.6f);
        break;
    case 24: // Evergreen Station: spruce forest
        add(AnchorCategory::Tree, 980, 320, 3.3f);
        break;
    case 25: // Lantern Market (Candle & Clove): large hero blinking Christmas tree at (488, 360) + stall gifts
        add(AnchorCategory::Tree, 488, 360, 3.5f);
        add(AnchorCategory::Present, 693, 470, 3.5f);
        break;
    case 26: // Cutter Lane: Cathedral spruces
        add(AnchorCategory::Tree, 760, 360, 3.4f);
        break;
    case 28: // Wreath Door: wreath & porch evergreen
        add(AnchorCategory::Tree, 934, 240, 3.3f);
        break;
    case 29: // Meadow: foreground firs
        add(AnchorCategory::Tree, 584, 410, 3.4f);
        break;
    case 30: // Lantern Pond: reflective pond ice + cabin spruces
        add(AnchorCategory::Water, 640, 455, 3.6f);
        add(AnchorCategory::Tree, 320, 330, 3.3f);
        break;
    case 31: // Lantern Village: two lit spruces
        add(AnchorCategory::Tree, 320, 380, 3.4f);
        break;
    case 32: // Downhill Skiing: alpine evergreens framing the ski run
        add(AnchorCategory::Tree, 260, 320, 3.4f);
        break;
    case 33: // Santa's Workshop: indoor decorated tree & toys/presents
        add(AnchorCategory::Tree, 980, 320, 3.4f);
        add(AnchorCategory::Present, 640, 460, 3.5f);
        break;
    default:
        add(AnchorCategory::Tree, 640, 360, 3.3f);
        break;
    }

    // Story-level focal anchors (animals and presents carried or staged by the cast).
    switch (story) {
    case Story::Bears:
        add(AnchorCategory::Animal, plate == 23 ? 640.f : 560.f, 485.f, 3.4f);
        break;
    case Story::Deer:
        add(AnchorCategory::Animal, 740.f, 520.f, 3.4f);
        break;
    case Story::Sleigh:
        add(AnchorCategory::Animal, 640.f, 220.f, 3.2f);
        add(AnchorCategory::Present, 580.f, 220.f, 3.2f);
        break;
    case Story::Cutter:
        add(AnchorCategory::Animal, 640.f, 475.f, 3.4f);
        break;
    case Story::Owl:
        add(AnchorCategory::Animal, 860.f, 165.f, 3.2f);
        break;
    case Story::Nativity:
        add(AnchorCategory::Animal, 835.f, 525.f, 3.3f);
        add(AnchorCategory::Present, 879.f, 520.f, 3.4f);
        break;
    case Story::Yeti:
        add(AnchorCategory::Animal, 640.f, 470.f, 3.3f);
        break;
    case Story::Gifts:
    case Story::Santa:
        add(AnchorCategory::Present, 625.f, 495.f, 3.4f);
        break;
    default:
        break;
    }
    return a;
}

bool matchAnchorPair(const Card& from, const Card& to, uint32_t seed, FocalAnchor& outA, FocalAnchor& outB) {
    auto aList = cardAnchors(from.story, from.plate);
    auto bList = cardAnchors(to.story, to.plate);
    struct Pair { FocalAnchor a, b; int priority; };
    std::vector<Pair> matches;
    for (const auto& a : aList) {
        for (const auto& b : bList) {
            if (a.category == b.category) {
                // Prefer distinctive matches (Present / Animal / Water) slightly over ubiquitous Tree when both match.
                int prio = (a.category == AnchorCategory::Tree) ? 1 : 2;
                matches.push_back({a, b, prio});
            }
        }
    }
    if (matches.empty()) return false;
    int totalW = 0;
    for (const auto& m : matches) totalW += m.priority;
    int r = int(shuffleKey(seed ^ 0x4d435554u) % uint32_t(totalW));
    for (const auto& m : matches) {
        if (r < m.priority) { outA = m.a; outB = m.b; return true; }
        r -= m.priority;
    }
    outA = matches[0].a; outB = matches[0].b;
    return true;
}

FadePlan makeFadePlan(Transition id, const Card& from, const Card& to, uint32_t seed) {
    FadePlan fp;
    fp.id = id;
    fp.seed = seed;
    // Normalized seed in [0, 1000) so float precision in HLSL hash12 stays clean.
    fp.shaderSeed = float(shuffleKey(seed ^ 0x73656564u) % 100000u) * 0.01f;
    fp.wipeDir = (shuffleKey(seed ^ 0x64697231u) & 1u) ? 1.f : -1.f;
    if (id == Transition::MatchCut) {
        FocalAnchor a, b;
        if (matchAnchorPair(from, to, seed, a, b)) {
            fp.extra[0] = a.u; fp.extra[1] = a.v;
            fp.extra[2] = b.u; fp.extra[3] = b.v;
            fp.anchorCategory = int(a.category);
        } else {
            // Forced MatchCut in wp-tool without a shared category: use each card's primary anchor.
            auto al = cardAnchors(from.story, from.plate);
            auto bl = cardAnchors(to.story, to.plate);
            a = al.empty() ? FocalAnchor{AnchorCategory::Tree, 0.5f, 0.5f, 3.5f} : al[0];
            b = bl.empty() ? FocalAnchor{AnchorCategory::Tree, 0.5f, 0.5f, 3.5f} : bl[0];
            fp.extra[0] = a.u; fp.extra[1] = a.v;
            fp.extra[2] = b.u; fp.extra[3] = b.v;
            fp.anchorCategory = int(a.category);
        }
    } else if (isActorWipe(id)) {
        fp.extra[0] = fp.wipeDir > 0 ? -0.25f : 1.25f;
        fp.extra[1] = fp.wipeDir;
        fp.extra[2] = 0.085f;
        fp.extra[3] = (id == Transition::WipeSantaSleigh) ? 1.f : 0.f;
    }
    return fp;
}

FadePlan pickTransition(const Card& from, const Card& to, uint32_t seed, const Transition* recent, int recentCount) {
    // Check if MatchCut is eligible (shared anchor category AND previous transition was not MatchCut).
    FocalAnchor ma, mb;
    bool hasAnchorMatch = matchAnchorPair(from, to, seed, ma, mb);
    Transition prev = recentCount > 0 ? recent[recentCount - 1] : Transition::Crossfade;
    bool prevWasWipe = recentCount > 0 && isActorWipe(prev);
    bool prevWasMatchCut = recentCount > 0 && prev == Transition::MatchCut;

    auto recentlyUsed = [&](Transition t) {
        int win = std::min(recentCount, 5);
        for (int i = recentCount - win; i < recentCount; ++i) {
            if (recent[i] == t) return true;
        }
        return false;
    };

    // Base weights per category (~50% Atmospheric, ~25% ActorWipe, ~25% MatchCut & Postcard).
    // When a category is blocked (e.g. ActorWipe right after an ActorWipe), its share naturally
    // distributes to the remaining eligible categories. Over a long route, slightly higher raw
    // ActorWipe weight (~33 before consecutive-ban filtering) yields ~25% actual frequency!
    struct Candidate { Transition id; int weight; };
    const Candidate all[] = {
        // Atmospheric & Light
        {Transition::Whiteout,        26},
        {Transition::FrostWipe,       24},
        {Transition::Bokeh,           20},
        {Transition::Ember,           16},
        {Transition::Crossfade,       14},
        // 3D Actor Wipes (Santa's sled sweep is retired from the show, session 16: at ~15 ms of extra GPU work per
        // fade frame on Iris Xe it cost ~4 ms more than any other wipe; it stays available to wp-tool).
        {Transition::WipeClaudia,     18},
        {Transition::WipeHorseSleigh, 18},
        {Transition::WipeDeer,        16},
        {Transition::WipeBear,        15},
        {Transition::WipeOwl,         15},
        // Match-Cut & Tactile Postcard
        {Transition::MatchCut,        32},
        {Transition::SlideIn,         16},
        {Transition::PageTurn,        15},
        {Transition::Starburst,       13},
        {Transition::SnowGlobe,       12},
        {Transition::Ribbon,          12},
    };

    std::vector<Candidate> byCat[3];
    int catSum[3] = {};
    auto fillPools = [&](bool useRecentWindow) {
        for (int k = 0; k < 3; ++k) { byCat[k].clear(); catSum[k] = 0; }
        for (const auto& c : all) {
            if (useRecentWindow && recentlyUsed(c.id)) continue;
            if (isActorWipe(c.id) && prevWasWipe) continue;
            if (c.id == Transition::MatchCut && (prevWasMatchCut || !hasAnchorMatch)) continue;
            int cat = int(transitionCategory(c.id));
            byCat[cat].push_back(c);
            catSum[cat] += c.weight;
        }
    };
    fillPools(true);
    if (catSum[0] + catSum[1] + catSum[2] == 0) fillPools(false);

    // Stationary share ~50% Atmospheric / ~25% ActorWipe / ~25% MatchCut+Postcard under the no-consecutive-wipe rule:
    // After a non-wipe: 45 / 33 / 22; after a wipe (wipe ineligible): 67 / 0 / 33.
    int catW[3] = {
        catSum[0] > 0 ? (prevWasWipe ? 67 : 45) : 0,
        catSum[1] > 0 ? 33 : 0,
        catSum[2] > 0 ? (prevWasWipe ? 33 : 22) : 0
    };
    int totalCatW = catW[0] + catW[1] + catW[2];
    int chosenCat = 0;
    if (totalCatW > 0) {
        int rCat = int(shuffleKey(seed ^ 0x43415431u) % uint32_t(totalCatW));
        for (int k = 0; k < 3; ++k) {
            if (rCat < catW[k]) { chosenCat = k; break; }
            rCat -= catW[k];
        }
    }

    Transition chosen = Transition::Crossfade;
    if (catSum[chosenCat] > 0) {
        int roll = int(shuffleKey(seed ^ 0x5452414eu) % uint32_t(catSum[chosenCat]));
        for (const auto& c : byCat[chosenCat]) {
            if (roll < c.weight) { chosen = c.id; break; }
            roll -= c.weight;
        }
    }
    return makeFadePlan(chosen, from, to, seed);
}

} // namespace wp
