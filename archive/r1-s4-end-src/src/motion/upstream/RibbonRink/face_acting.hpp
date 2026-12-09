#pragma once
#include "skating.hpp"

namespace rink {
struct Acting {float yaw,pitch,blink,smile,brow;};
inline Acting faceAct(double time,uint32_t key){
    auto noise=[&](uint32_t tick,uint32_t salt){
        uint32_t v=key+0x9e3779b9u*tick+salt;v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;
        return (v>>8)*(1.f/16777216);
    };
    auto held=[&](float seconds,uint32_t salt,float turn){
        double phase=time/seconds+noise(0,salt^9831u)*2;
        auto n=uint32_t(std::floor(phase));float f=float(phase-std::floor(phase));
        return mix(noise(n,salt),noise(n+1,salt),ease((f-.52f)/turn));
    };
    double blinkPhase=time+3.8*noise(0,511);auto slot=uint32_t(std::floor(blinkPhase/3.8));
    float t=float(blinkPhase-slot*3.8)-.25f-2.9f*noise(slot,99);
    auto closure=[](float u){return ease(u/.074f)*(1-ease((u-.086f)/.131f));};
    float blink=closure(t);if(noise(slot,711)>.88f)blink+=closure(t-.32f);
    return {(.5f-held(3.9f,31,.18f))*.34f,(held(5.3f,41,.24f)-.5f)*.104f,
            blink,ease((held(4.7f,75,.34f)-.32f)/.56f),held(3.1f,81,.32f)-.5f};
}
}
