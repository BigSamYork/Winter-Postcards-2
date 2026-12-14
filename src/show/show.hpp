#pragma once
// Show model: the 41-card deck, shuffle, journey clock (holds, 3.2 s crossfade),
// guest visits and wildlife calls. Ported from Winter Postcards 1.4.5
// (route.hpp / visits.hpp / show_types.hpp, MIT licence, (c) BigSamYork) so the
// playback rules match the original exactly.
#include "../core/random.hpp"
#include "../render/frame.hpp"
#include "transitions.hpp"
#include <vector>
#include <random>
#include <algorithm>
#include <string>

namespace wp {

enum class Story { Quiet, Bears, Deer, Snowballs, Yeti, Santa, Sleigh, Market, Wreath, Express, Cutter, Sled, Nativity, Owl, Snowman, Rink, Elves, Lantern, Peek, Gifts, Pond, Village, ShoreSkate, SkiHill, Workshop, Count };
enum class Guest { None, Bears, Deer, Yeti, Elves, Nativity, Cutter, Sled };

const char* title(Story s);
inline int setting(int plate) { if (plate == 2 || plate == 29) return 2; if ((plate >= 5 && plate <= 9) || plate == 15) return 5; return plate; }
Lens lensFor(int plate, Story story);

constexpr double kTrailSeconds = 40.;
constexpr double kElfStarSeated = 309.65, kElfFarewell = kElfStarSeated + 30.;

struct Card { Story story = Story::Quiet; int plate = 2; uint32_t seed = 0; };
// The 41 cards of a round, in the original's order (before the shuffle).
const std::vector<Card>& deckCards();

struct Visits { Guest cast = Guest::None; V3 fire{}; bool owl = false; };
Visits visits(Story story, int plate, uint32_t seed);
inline bool isAnimal(Guest g) { return g == Guest::Deer || g == Guest::Bears || g == Guest::Yeti; }
inline double arrivalStart(uint32_t seed) { return 3.5 + double(shuffleKey(seed ^ 0x462ac55u) % 43) * .1; }

class Route {
    uint32_t key, index = 0, round = 0; int previous = -1; std::vector<Card> deck;
    uint64_t seen = 0;
    std::vector<Card> history;
    void deal();
public:
    explicit Route(uint32_t seed, uint64_t initialSeen = 0);
    Card next(int avoidSetting = -1);
    uint64_t seenMask() const { return seen; }
    void markSeen(Card c);
};

struct Playing { Card card; double clock = 0, holdAge = 0; double bearStart = -1, yetiStart = -1; };

struct JourneyClock {
    static constexpr double fadeSeconds = 3.2;
    Route route; Playing now{}, incoming{};
    bool fading = false; double phase = 0, weather = 0, elfBookmark = 0;
    int settingSeconds = -1; uint32_t key, visit = 0, elfPlot = 0; bool bearPending = false, yetiPending = false;
    FadePlan fade{};
    Transition recent[5]{}; int recentCount = 0; uint32_t fadeCount = 0;
    explicit JourneyClock(uint32_t seed, uint64_t initialSeen = 0) : route(seed, initialSeen), key(seed) { now = play(route.next()); }
    Playing play(Card c) const;
    double hold() const;
    void cue();
    void finish();
    void cut() { if (!fading) cue(); finish(); }
    void dispatchCalls();
    void call(Story kind) { (kind == Story::Bears ? bearPending : yetiPending) = true; dispatchCalls(); }
    // mayCue=false holds the current card past its hold (the player waits for the next card's meshes).
    void tick(double delta, bool mayCue = true);
    // Developer helper: jump straight to a particular card.
    void force(Story s, int plate, uint32_t seed);
};

} // namespace wp
