# Original choreography (ported)

These headers are the motion and choreography sources of Winter Postcards 1.4.5
(https://github.com/BigSamYork/Winter-Postcards, MIT licence, see LICENSE-upstream.txt).
They are kept verbatim (only include paths changed where noted) so every character in
Winter Postcards 2 moves exactly as in the original show. Only pure motion code is
included: no renderer, shader, photograph or asset. src/motion/choreo.cpp is the single
adapter that calls into this code.

Deliberate changes are marked `Winter Postcards 2` in the headers. Session 16 made adults
walk upright (`Cast/cast.hpp` `Rig::begin` and `Village/village.hpp` `walking`); see
studies/r1/s16/gait-study.md.
