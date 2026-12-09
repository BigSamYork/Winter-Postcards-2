#pragma once
#include "show_types.hpp"

namespace winter {
enum class Guest {None,Bears,Deer,Yeti,Elves,Nativity,Cutter,Sled};
struct Visits{
    Guest cast=Guest::None;
    V fire{}; // x, y in the active picture, scale of the original hearth
    bool owl=false;
};
inline Visits visits(const Scene& s){
    Visits v;
    if(s.plate==26&&s.story==Story::Sled){
        if(shuffleKey(s.seed^0x79e23b5du)%8<3)v.fire={90,420,.20f};
        v.owl=(shuffleKey(s.seed^0x83ed2781u)&3)==0;
        return v;
    }
    if(s.plate==21){
        v.owl=(shuffleKey(s.seed^0x83ed2781u)&3u)==0;
        return v;
    }
    if(s.story==Story::Elves){
        auto roll=shuffleKey(s.seed^0xb4f30621u);
        if(s.plate==22&&roll%8<3)v.fire={(roll&256)?158.f:217.f,560,.43f};
        return v;
    }
    if(s.plate==4&&s.story==Story::Deer){v.cast=Guest::Yeti;return v;}
    if(s.story==Story::Rink||s.story==Story::Sleigh||s.story==Story::Peek)return v;
    auto ticket=shuffleKey(s.seed^0x379df781u);auto place=shuffleKey(s.seed^0x79e23b5du);
    if((place%100)<38){
        bool left=(place&256)!=0;
        switch(s.plate){
        case 29:{
            // These two clear snow shelves are beyond both woodland trails,
            // away from the real stumps and the two foreground tree cards.
            float a=float((place>>9)&1023)/1023.f,b=float(place>>22)/1023.f;
            float x=left?mix(166,275,a):mix(647,712,a);
            float y=left?mix(388,397,b):mix(370,384,b);
            v.fire={x,y,.39f*(y-245)/211.f};break;
        }
        case 2:v.fire={716,581,.23f};break;
        case 26:v.fire={643,425,.29f};break;
        case 4:if(s.story==Story::Snowman)v.fire={555,546,.31f};break;
        case 16:v.fire={1090,517,.26f};break;
        case 31:if(s.story==Story::Village)v.fire={155,576,.29f};break;
        }
    }
    auto sky=shuffleKey(s.seed^0x83ed2781u);
    bool open=s.plate==1||s.plate==2||s.plate==12||s.plate==19||s.plate==20||s.plate==23;
    v.owl=open&&(sky%13==0)&&s.story!=Story::Owl;
    if(ticket%100>=54)return v;
    Guest pool[8];unsigned count=0;
    auto add=[&](Guest g){pool[count++]=g;};
    if(s.plate==2||s.plate==29||s.plate==26||s.plate==4){
        if(s.story!=Story::Deer&&s.story!=Story::Bears&&s.story!=Story::Nativity){add(Guest::Deer);add(Guest::Bears);}
        // Winter Postcards 2 (3D): the Nativity on plate 4 stands 0.8 m nearer the lens (choreo.cpp), on the Yeti's
        // star-placing route, so like the deer and bears he does not visit it there.
        if(s.story!=Story::Yeti&&!(s.plate==4&&s.story==Story::Nativity))add(Guest::Yeti);
    }
    if(s.plate==29||s.plate==26||(s.plate==4&&s.story==Story::Snowman)){add(Guest::Elves);}
    if((s.plate==29||s.plate==26||s.plate==2)&&s.story!=Story::Bears&&s.story!=Story::Deer){add(Guest::Nativity);}
    if((s.plate==24&&s.story==Story::Express)||(s.plate==29&&s.story==Story::Snowballs)){add(Guest::Cutter);add(Guest::Sled);}
    if(count)v.cast=pool[shuffleKey(ticket)%count];
    if(s.plate==2&&v.cast!=Guest::None)v.fire={}; // one narrow patch of approved snow
    return v;
}
inline bool isAnimal(Guest g){return g==Guest::Deer||g==Guest::Bears||g==Guest::Yeti;}
inline double arrivalStart(uint32_t seed){return 3.5+double(shuffleKey(seed^0x462ac55u)%43)*.1;}
inline float arrivalClock(const Scene& s){
    return float(s.time-arrivalStart(s.seed));
}
inline V stageMark(int plate,Guest g){
    switch(plate){
    case 2:return {724,583,.126f};
    case 4:return {624,519,.32f};
    case 26:return g==Guest::Elves?V{810,418,.41f}:V{673,414,.33f};
    default:return g==Guest::Elves?V{370,407,.35f}:V{947,424,.31f};
    }
}
inline void moveStage(std::vector<Draw>& draws,size_t first,V origin,V dest,float scale){
    for(size_t i=first;i<draws.size();i++){
        auto& d=draws[i];d.pose.world=dest+(d.pose.world-origin)*scale;d.scale*=scale;
    }
}
}
