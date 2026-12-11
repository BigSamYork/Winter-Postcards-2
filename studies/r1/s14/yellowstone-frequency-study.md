# Yellowstone Falls Slideshow Frequency Study & Deck Rebalancing (Item 2.5)

**Date:** Session 14  
**Scope:** `src/show/show.cpp`, `src/motion/choreo.cpp`  
**Method:** 1,000-session Monte Carlo simulation of `Route::deal()`, `JourneyClock::hold()`, `visits()`, and 3.2 s crossfade transitions across 15-, 30-, and 60-minute viewing windows.

---

## 1. Root Cause Analysis (Baseline 42-Card Deck)

Inspecting `src/show/show.cpp` explains why a viewer watching the slideshow for an extended session can easily see **Polar Bears 3+ times** while **never seeing Yellowstone Falls**:

1. **Polar Bears are triple-favored:**
   - `{Story::Bears, 23}` was **hard-coded to always be Card #1 of Round 0** (`Route::deal()`), guaranteeing Polar Bears appeared at `t = 0` of every fresh launch.
   - Polar Bears had a **second full story card** `{Story::Bears, 29}` inside the same 42-card round (2× card count, each holding `48–79 s`).
   - Polar Bears **also spawn as `Guest::Bears` visits** on Plates 2, 4, 26, and 29 (`visits()` rolls guests 54% of the time), pushing total Polar Bear encounters to **~3.93× per hour**.
2. **Yellowstone Falls was severely under-weighted:**
   - Yellowstone (`{Story::Quiet, 1}`) appears only **once** in the 42-card deck.
   - A full 42-card round averaged **39.0 minutes** (`Story::Elves` alone holds `339.65 s` = 5.7 min, `Rink` ~85 s, `Village` ~75 s, other stories ~64 s).
   - Because Yellowstone is classified under `Story::Quiet`, its hold time was only **`19–37 s` (avg `28 s`)** — less than half of a peer story card — yielding just **1.09% of total screen time** in a 15-minute session and leaving **26.8% of 30-minute viewers** never seeing Yellowstone at all.

---

## 2. Quantitative Simulation Results (1,000 Sessions per Duration)

### 2.1 Baseline (`HEAD 17aea61`, 42 Cards)

| Session Length | Yellowstone Seen % | Yellowstone Avg Appearances | Yellowstone Screen Time (Share) | Polar Bears Appearances (Story / +Guest) | Polar Bears Screen Share | Peer Story Avg Seen % (Share) |
|---|---|---|---|---|---|---|
| **15 min** | **35.7%** | 0.36× | 9.8 s (**1.09%**) | 1.36× / **1.60×** | **9.57%** | 36.9% (2.44%) |
| **30 min** | **73.2%** | 0.73× | 20.0 s (**1.11%**) | 1.72× / **2.20×** | **6.04%** | 73.9% (2.49%) |
| **60 min** | 100.0% | 1.49× | 41.1 s (**1.14%**) | 3.00× / **3.93×** | **5.23%** | 100.0% (2.54%) |

*Polar Bears received **8.8× more screen time** than Yellowstone in 15-minute sessions and **4.6× more** over 60 minutes.*

---

## 3. Rebalancing Changes Implemented

1. **Remove Round-0 Card-#1 Polar Bear lock (`Route::deal()`):** Allow Round 0 to open cleanly from the fair shuffled deck (preserving all `setting(plate)` non-adjacency rules) so Polar Bears no longer consume the opening slot of every launch.
2. **Remove redundant `{Story::Bears, 29}` duplicate card (`deckCards()`):** Keep Polar Bears' signature Arctic sea-ice showcase `{Story::Bears, 23}` (41-card deck) while preserving `Guest::Bears` woodland visits (at a balanced 50% guest-slot cadence) and manual `B` hotkey calls.
3. **Give Yellowstone Falls signature landmark dwell time (`JourneyClock::hold()`):** Promote `plate == 1` (`Story::Quiet`) from `19–37 s` to **`46–64 s`** (avg `55 s`), matching peer featured stories so viewers can appreciate the animated waterfall and gorge river.

---

## 4. Post-Fix Verification (1,000 Sessions per Duration)

| Session Length | Yellowstone Seen % | Yellowstone Avg Appearances | Yellowstone Screen Time (Share) | Yellowstone Median 1st Seen | Polar Bears Appearances (Story / +Guest) | Polar Bears Screen Share | Peer Story Avg Seen % (Share) |
|---|---|---|---|---|---|---|---|
| **15 min** | **41.1%** | 0.41× | 22.1 s (**2.46%**) | 7.3 min | 0.40× / **0.54×** | **2.73%** | 38.9% (2.59%) |
| **30 min** | **76.5%** | 0.77× | 41.7 s (**2.32%**) | 14.2 min | 0.76× / **1.03×** | **2.63%** | 75.8% (2.55%) |
| **60 min** | **100.0%** | **1.52×** | 83.2 s (**2.31%**) | 18.5 min | 1.49× / **1.98×** | **2.60%** | 100.0% (2.58%) |

### Conclusion
Yellowstone Falls now matches peer scenes across every metric: **41.1% vs. 38.9%** (15 min), **76.5% vs. 75.8%** (30 min), **1.52× vs. 1.50× per hour**, and **2.31–2.46% screen share vs. 2.55–2.59%** peer average, while Polar Bears drop from an over-represented 3.93×/hr (9.57% in 15 min) to a natural, balanced 1.49× story / 1.98× total per hour (2.60–2.73% screen share).
