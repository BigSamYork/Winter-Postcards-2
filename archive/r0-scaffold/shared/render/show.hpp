// Winter Postcards Show Player
// Deterministic postcard sequence, fade timing, keyboard control, offline launch

#pragma once
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>
#include <string>
#include <memory>
#include <random>
#include "fade.hpp"

namespace Show {

// === Route & Shuffle ===

enum class Story : uint8_t {
    Quiet = 0,
    Bears = 1,
    Deer = 2,
    Snowballs = 3,
    Yeti = 4,
    Santa = 5,
    Sleigh = 6,
    Market = 7,
    Wreath = 8,
    Express = 9,
    Cutter = 10,
    Sled = 11,
    Nativity = 12,
    Owl = 13,
    Snowman = 14,
    Rink = 15,
    Elves = 16,
    Lantern = 17,
    Peek = 18,
    Gifts = 19,
    Pond = 20,
    Village = 21,
    ShoreSkate = 22,
    COUNT = 23
};

struct Postcard {
    Story story;
    int plate;
    uint32_t seed;
    
    int setting() const {
        // setting(plate): groups plates that share scenery
        if (plate == 2 || plate == 29) return 2;
        if (plate >= 5 && plate <= 9) return 5;
        return plate;
    }
};

// Deterministic Fisher-Yates shuffle
inline uint32_t shuffleKey(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    return x ^ (x >> 16);
}

class Route {
    uint32_t key_, index_ = 0, round_ = 0;
    int previousSetting_ = -1;
    std::vector<Postcard> deck_;
    
    void deal() {
        uint32_t r = round_++;
        
        // Build 41-card deck: 23 stories + 18 quiet plates
        deck_.clear();
        
        // Active stories (one each per round)
        deck_.push_back({Story::Bears, 23, 0});
        deck_.push_back({Story::Deer, 4, 0});
        deck_.push_back({Story::Snowballs, 29, 0});
        deck_.push_back({Story::Santa, 11, 0});
        deck_.push_back({Story::Rink, 13, 0});
        deck_.push_back({Story::Elves, 22, 0});
        deck_.push_back({Story::Express, 24, 0});
        deck_.push_back({Story::Market, 25, 0});
        deck_.push_back({Story::Wreath, 28, 0});
        deck_.push_back({Story::Cutter, 26, 0});
        deck_.push_back({Story::Sled, 26, 0});
        deck_.push_back({Story::Snowman, 4, 0});
        deck_.push_back({Story::Nativity, 4, 0});
        deck_.push_back({Story::Gifts, 11, 0});
        deck_.push_back({Story::Sleigh, 5, 0});
        deck_.push_back({Story::Owl, 14, 0});
        deck_.push_back({Story::Lantern, 11, 0});
        deck_.push_back({Story::Pond, 30, 0});
        deck_.push_back({Story::Village, 31, 0});
        deck_.push_back({Story::ShoreSkate, 20, 0});
        deck_.push_back({Story::Yeti, 29, 0});
        deck_.push_back({Story::Bears, 29, 0});
        deck_.push_back({Story::Peek, 21, 0});
        
        // Quiet-only plates
        for (int p : {1, 2, 3, 5, 6, 7, 8, 9, 10, 12, 14, 15, 16, 17, 18, 19, 20, 21}) {
            deck_.push_back({Story::Quiet, p, 0});
        }
        
        // Assign seeds
        for (auto& card : deck_) {
            card.seed = shuffleKey(key_ + (++index_) * 0x9e3779b9u);
        }
        
        // Shuffle with no adjacent setting repeats
        std::mt19937 rng(shuffleKey(key_ ^ r));
        bool valid = false;
        do {
            std::shuffle(deck_.begin(), deck_.end(), rng);
            
            // Ensure first card != previous round's last setting
            if (r == 0 || deck_[0].setting() != previousSetting_) {
                // Check no adjacent repeats
                valid = true;
                for (size_t i = 1; i < deck_.size(); i++) {
                    if (deck_[i].setting() == deck_[i-1].setting()) {
                        valid = false;
                        break;
                    }
                }
            }
        } while (!valid);
        
        previousSetting_ = deck_.back().setting();
    }
    
public:
    explicit Route(uint32_t seed) : key_(seed) {}
    
    Postcard next() {
        if (deck_.empty()) deal();
        auto c = deck_.back();
        deck_.pop_back();
        return c;
    }
};

// === Playback Clock ===

struct PlayingCard {
    Postcard card;
    double clock = 0;
    double holdAge = 0;
};

struct JourneyClock {
    static constexpr double fadeSeconds = 3.2;
    
    Route route;
    PlayingCard now{}, incoming{};
    
    Fade::Crossfade fadeSystem;
    
    bool fading = false;
    double phase = 0;
    int settingSeconds = -1;  // -1: variable, 0: 60±60s, 1–9: 10–90s, (10+offset)*10s
    uint32_t key;
    int visit = 0;
    
    explicit JourneyClock(uint32_t seed) : route(seed), key(seed) {
        now = {route.next(), 0, 0};
    }
    
    double hold() const {
        // Hold duration by story
        switch (now.card.story) {
        case Story::Rink:         return 76 + (now.card.seed % 19);
        case Story::Elves:        return 158 + 30;  // showTime + farewell
        case Story::Village:      return 70 + (now.card.seed % 11);
        case Story::Peek:         return 12;
        case Story::Sleigh:       return 41;
        case Story::Quiet:        return 19 + (now.card.seed % 19);
        default:                  return 48 + (now.card.seed % 32);
        }
    }
    
    void cue() {
        if (fading) return;
        Postcard c = route.next();
        if (c.setting() == now.card.setting()) {
            c = route.next();  // Skip adjacent setting repeat
        }
        incoming = {c, 0, 0};
        phase = 0;
        fading = true;
        fadeSystem.start(Fade::SmoothStep);
    }
    
    void finish() {
        now = incoming;
        now.holdAge = 0;
        fading = false;
        phase = 0;
        ++visit;
    }
    
    void cut() {
        if (!fading) cue();
        finish();
    }
    
    void tick(double delta) {
        while (delta > 0) {
            if (!fading && now.holdAge >= hold()) {
                cue();
            }
            
            double step = std::min(delta, fading ? (fadeSeconds - phase) : (hold() - now.holdAge));
            now.clock += step;
            now.holdAge += step;
            delta -= step;
            
            if (fading) {
                incoming.clock += step;
                phase += step;
                fadeSystem.tick(step);
                
                if (phase >= fadeSeconds - 1e-9) {
                    finish();
                }
            }
        }
    }
};

// === Show Playback ===

class Player {
    JourneyClock clock_;
    bool paused_ = false;
    double lastTime_ = -1;
    
public:
    Player(uint32_t seed) : clock_(seed) {}
    
    void frame(double wallSeconds) {
        if (!std::isfinite(wallSeconds) || wallSeconds < 0) return;
        
        if (lastTime_ >= 0 && !paused_) {
            double delta = wallSeconds - lastTime_;
            clock_.tick(delta);
        }
        lastTime_ = wallSeconds;
    }
    
    void key(char k) {
        if (k >= 'a' && k <= 'z') k = k - 'a' + 'A';
        
        if (k == ' ' || k == 'N') {
            if (k == ' ') {
                clock_.cue();  // Fade to next
            } else {
                clock_.cut();   // Cut to next
            }
        } else if (k == 'P') {
            paused_ = !paused_;
            lastTime_ = -1;
        } else if (k == 'A') {
            clock_.settingSeconds = -1;  // Restore story timing
        } else if (k >= '0' && k <= '9') {
            int digit = k - '0';
            clock_.settingSeconds = digit;  // User hold choice
        }
    }
    
    const PlayingCard& now() const { return clock_.now; }
    bool fading() const { return clock_.fading; }
    double fadePhase() const { return clock_.phase / clock_.fadeSeconds; }
    float blendFactor() const { return clock_.fadeSystem.blendFactor(); }
    float blackFrameOpacity() const { return clock_.fadeSystem.blackFrameOpacity(); }
    std::string titleText() const;
};

}  // namespace Show

#endif
