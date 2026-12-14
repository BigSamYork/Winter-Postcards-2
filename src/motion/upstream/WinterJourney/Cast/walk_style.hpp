#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace postcard_walk {
enum class Kind { Adult, Child, Loaded, Elf };
struct Style {
    float period,offset,otherFoot,duty,lift,arm,sway,lag;
    float cycles(float at)const{return at/period+offset;}
    struct Step {float mark,swing;};
    Step step(float at,int foot)const{
        // Derive the stance mark from the integer strike index, not the current
        // root. It stays bit-identical throughout support, even around a turn.
        float shift=offset+foot*otherFoot,clock=at/period+shift,index=std::floor(clock);
        return {(index-shift+.5f*duty)*period,std::clamp((clock-index-duty)/(1-duty),0.f,1.f)};
    }
    float beat(float at,float speed)const{
        float a=6.283185307f*(cycles(at)-lag);
        return -(.94f*std::cos(a)+.06f*std::cos(2*a+.40f))*speed;
    }
};
inline uint32_t mixBits(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
inline Style style(Kind kind,uint32_t actor,uint32_t visit){
    uint32_t identity=mixBits(actor+0x9e3779b9u),key=mixBits(identity^visit^0x735c47adu);
    auto byte=[](uint32_t x,int shift){return float((x>>shift)&255)/255.f;};
    auto trait=[&](int n){return .72f*byte(identity,n)+.28f*byte(key,n);};
    bool child=kind==Kind::Child,elf=kind==Kind::Elf,load=kind==Kind::Loaded;
    return {(child?.60f:elf?.61f:load?1.02f:.96f)+(elf?.14f:child?.15f:.17f)*trait(0),
        byte(key,8)*.96f,.485f+.030f*trait(16),.565f+.036f*trait(8),
        (child?.039f:elf?.038f:load?.036f:.042f)+.012f*trait(24),
        (load?.50f:elf?.63f:child?.72f:.59f)+(child?.27f:.32f)*trait(8),
        .56f+.39f*trait(16),.037f+.039f*trait(24)};
}
}
