#include "show.hpp"

namespace wp {

const char* title(Story s) {
    static const char* names[] = {"Winter postcard", "Polar night", "Reindeer crossing", "Snowball meadow", "Mountain visitor", "Santa's walk", "Santa's flight",
                                  "Peppermint market", "A wreath for the door", "Evergreen Express", "Horse-drawn cutter", "Sledding hill", "A quiet Nativity", "Snowy owl",
                                  "Wishing tree snowman", "Ribbon Rink", "Glacier Elves", "Lantern walk", "Rooftop visitor", "The parcel courier", "Lantern pond",
                                  "Lantern Village", "Skating on Superior Shore", "Downhill skiing", "Santa's Workshop"};
    return names[int(s)];
}

Lens lensFor(int plate, Story story) {
    Lens l;
    switch (plate) {
    case 4: l = {275, 1020, 2.20f}; break;
    case 11: l = {344, 960, 2.03f}; break;
    case 14: l = {472, 1020, 2.14f}; break;
    case 23: l = {243, 1000, 2.0f}; break;
    case 24: l = {211, 900, 3.80f}; break;
    case 25: l = {355, 990, 1.60f}; break;
    case 26: l = {235, 960, 2.27f}; break;
    case 28: l = {153, 930, 1.56f}; break;
    case 29: l = {245, 1030, 1.96f}; break;
    case 30: l = {194, 920, 2.26f}; break;
    case 31: l = {375, 930, 1.85f}; break;
    case 32: l = {225, 960, 2.35f}; break;
    case 33: l = {248, 920, 1.92f}; break;
    case 13: case 22: l = {170, 1050, 2.25f}; break;
    default: l = {190, 1020, 2.14f}; break;
    }
    if (plate == 20 && story == Story::ShoreSkate) l = {359, 960, 3.24f};
    return l;
}

Visits visits(Story story, int plate, uint32_t seed) {
    Visits v;
    auto mixf = [](float a, float b, float t) { return a + (b - a) * t; };
    if (plate == 26 && story == Story::Sled) {
        if (shuffleKey(seed ^ 0x79e23b5du) % 8 < 3) v.fire = {90, 420, .20f};
        v.owl = (shuffleKey(seed ^ 0x83ed2781u) & 3) == 0; return v;
    }
    if (plate == 21) { v.owl = (shuffleKey(seed ^ 0x83ed2781u) & 3u) == 0; return v; }
    if (story == Story::Elves) {
        auto roll = shuffleKey(seed ^ 0xb4f30621u);
        if (plate == 22 && roll % 8 < 3) v.fire = {(roll & 256) ? 158.f : 217.f, 560, .43f};
        return v;
    }
    if (plate == 4 && story == Story::Deer) { v.cast = Guest::Yeti; return v; }
    if (story == Story::Rink || story == Story::Sleigh || story == Story::Peek || story == Story::SkiHill || story == Story::Workshop) return v;
    auto ticket = shuffleKey(seed ^ 0x379df781u); auto place = shuffleKey(seed ^ 0x79e23b5du);
    if ((place % 100) < 38) {
        bool left = (place & 256) != 0;
        switch (plate) {
        case 29: {
            float a = float((place >> 9) & 1023) / 1023.f, b = float(place >> 22) / 1023.f;
            float x = left ? mixf(166, 275, a) : mixf(647, 712, a);
            float y = left ? mixf(388, 397, b) : mixf(370, 384, b);
            v.fire = {x, y, .39f * (y - 245) / 211.f}; break;
        }
        case 2: v.fire = {455, 495, .26f}; break;
        case 26: v.fire = {643, 425, .29f}; break;
        case 4: if (story == Story::Snowman) v.fire = {578, 482, .28f}; break;
        case 16: v.fire = {1090, 517, .26f}; break;
        case 31: if (story == Story::Village) v.fire = {155, 576, .29f}; break;
        }
    }
    auto sky = shuffleKey(seed ^ 0x83ed2781u);
    bool open = plate == 1 || plate == 2 || plate == 19 || plate == 20 || plate == 23;
    v.owl = open && (sky % 13 == 0) && story != Story::Owl;
    if (ticket % 100 >= 54) return v;
    Guest pool[8]; unsigned count = 0;
    auto add = [&](Guest g) { pool[count++] = g; };
    if (plate == 2 || plate == 29 || plate == 26 || plate == 4) {
        if (story != Story::Deer && story != Story::Bears && story != Story::Nativity) {
            add(Guest::Deer);
            if ((ticket >> 8) & 1u) add(Guest::Bears);  // balanced guest-bear cadence (see yellowstone-frequency-study.md)
        }
        if (story != Story::Yeti && !(plate == 4 && story == Story::Nativity)) add(Guest::Yeti);  // see visits.hpp
    }
    if (plate == 29 || plate == 26 || (plate == 4 && story == Story::Snowman)) add(Guest::Elves);
    if ((plate == 29 || plate == 26 || plate == 2) && story != Story::Bears && story != Story::Deer) add(Guest::Nativity);
    if ((plate == 24 && story == Story::Express) || (plate == 29 && story == Story::Snowballs)) { add(Guest::Cutter); add(Guest::Sled); }
    if (count) v.cast = pool[shuffleKey(ticket) % count];
    if (plate == 2 && v.cast != Guest::None) v.fire = {};
    return v;
}

const std::vector<Card>& deckCards() {
    static const std::vector<Card> cards = [] {
        std::vector<Card> d = {{Story::Bears, 23}, {Story::Deer, 4}, {Story::Snowballs, 29}, {Story::Santa, 11}, {Story::Rink, 13}, {Story::Elves, 22}, {Story::Express, 24},
                               {Story::Market, 25}, {Story::Wreath, 28}, {Story::Cutter, 26}, {Story::Sled, 26}, {Story::Snowman, 4}, {Story::Nativity, 4}, {Story::Gifts, 11},
                               {Story::Sleigh, 5}, {Story::Owl, 14}, {Story::Lantern, 11}, {Story::Pond, 30}, {Story::Village, 31}, {Story::ShoreSkate, 20}, {Story::Yeti, 29},
                               {Story::Peek, 21}, {Story::SkiHill, 32}, {Story::Workshop, 33}};
        for (int plate : {1, 2, 3, 5, 6, 7, 8, 9, 10, 14, 15, 16, 17, 18, 19, 20, 21}) d.push_back({Story::Quiet, plate});
        return d;
    }();
    return cards;
}

void Route::deal() {
    uint32_t r = round++;
    deck = deckCards();
    std::mt19937 rng(shuffleKey(key ^ r));
    do {
        std::shuffle(deck.begin(), deck.end(), rng);
    } while (setting(deck.back().plate) == previous ||
             std::adjacent_find(deck.begin(), deck.end(), [](Card a, Card b) { return setting(a.plate) == setting(b.plate); }) != deck.end());
}

Card Route::next() {
    if (deck.empty()) deal();
    auto c = deck.back(); deck.pop_back(); previous = setting(c.plate);
    c.seed = shuffleKey(key + (++index) * 0x9e3779b9u);
    return c;
}

Playing JourneyClock::play(Card c) const {
    if (c.story == Story::Elves) c.seed = shuffleKey(key ^ 0xf1a2d4cbu ^ elfPlot);
    double time = c.story == Story::Elves ? elfBookmark : c.story == Story::Rink ? double(c.seed % 125) : 0.;
    return {c, time, 0};
}

double JourneyClock::hold() const {
    if (now.card.story == Story::Elves) return now.holdAge + std::max(0., kElfFarewell - now.clock);
    if (settingSeconds > 0) return settingSeconds;
    if (!settingSeconds) return 60 + now.card.seed % 61;
    if (now.card.plate == 21 && visits(now.card.story, 21, now.card.seed).owl) return 26.;
    switch (now.card.story) {
    case Story::Quiet: return now.card.plate == 1 ? (46 + now.card.seed % 19) : (19 + now.card.seed % 19);
    case Story::Peek: return 12;
    case Story::Sleigh: return 41;
    case Story::Rink: return 76 + now.card.seed % 19;
    case Story::Village: return 70 + now.card.seed % 11;
    default: return 48 + now.card.seed % 32;
    }
}

void JourneyClock::cue() {
    if (fading) return;
    Card c = route.next();
    if (setting(c.plate) == setting(now.card.plate)) c = route.next();
    incoming = play(c); phase = 0; fading = true;
    uint32_t tseed = shuffleKey(key ^ (++fadeCount * 0x9e3779b9u) ^ 0x51a7c0deu);
    fade = pickTransition(now.card, incoming.card, tseed, recent, recentCount);
    if (recentCount < 5) recent[recentCount++] = fade.id;
    else { for (int i = 0; i < 4; ++i) recent[i] = recent[i + 1]; recent[4] = fade.id; }
}

void JourneyClock::finish() {
    if (now.card.story == Story::Elves) {
        if (now.clock >= kElfFarewell - 1e-6) { elfBookmark = 0; ++elfPlot; } else elfBookmark = now.clock;
    }
    now = incoming; now.holdAge = 0; fading = false; phase = 0; ++visit; dispatchCalls();
}

void JourneyClock::dispatchCalls() {
    if (fading || hold() - now.holdAge < 1.5) return;
    const auto c = now.card;
    if (c.story == Story::Bears) bearPending = false;
    if (c.story == Story::Yeti) yetiPending = false;
    bool woodland = c.plate == 2 || c.plate == 4 || c.plate == 26 || c.plate == 29;
    auto cast = visits(c.story, c.plate, c.seed).cast;
    if (cast == Guest::Cutter || cast == Guest::Sled) return;
    if (bearPending && c.story != Story::Nativity && (woodland || c.plate == 23) && cast != Guest::Nativity) {
        if (now.bearStart < 0 || now.clock - now.bearStart >= kTrailSeconds) now.bearStart = now.clock;
        bearPending = false;
    }
    if (yetiPending && woodland && !(c.plate == 4 && c.story == Story::Nativity)) {  // the plate-4 Nativity takes no Yeti (visits.hpp)
        bool decorated = c.plate == 4 || (c.plate == 29 && c.story != Story::Snowballs);
        if (c.story != Story::Yeti && (now.yetiStart < 0 || (!decorated && now.clock - now.yetiStart >= kTrailSeconds))) now.yetiStart = now.clock;
        yetiPending = false;
    }
}

void JourneyClock::tick(double delta, bool mayCue) {
    weather += delta;
    while (delta > 0) {
        if (!fading && mayCue && now.holdAge >= hold()) cue();
        double step = std::min(delta, fading ? fadeSeconds - phase : mayCue ? hold() - now.holdAge : delta);
        step = std::max(step, 0.0);
        now.clock += step; now.holdAge += step; delta -= step;
        if (fading) { incoming.clock += step; phase += step; if (phase >= fadeSeconds - 1e-9) finish(); }
        else if (mayCue && now.holdAge >= hold() - 1e-9) cue();
        if (step <= 0 && !fading) break;
    }
}

void JourneyClock::force(Story s, int plate, uint32_t seed) {
    Card c{s, plate, seed};
    now = play(c); now.card.seed = (s == Story::Elves) ? now.card.seed : seed; fading = false; phase = 0;
}

} // namespace wp
