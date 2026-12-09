#pragma once
#include "wildlife.hpp"

namespace winter::fauna {
// A renderer-only slot. Both children still use Cub throughout posing, IK,
// tracks and contact. Query by identity in the ORIGINAL unsorted draw list,
// including when replaying it for reflections, shadows or translucent draws.
inline unsigned wardrobeModel(const Draw& d,const std::vector<Draw>& actors){
    if(d.group!=Group::Wildlife||d.model!=Cub)return d.model;
    bool firstSeen=false;
    for(auto& actor:actors){
        if(&actor==&d)return firstSeen?9u:unsigned(Cub);
        if(actor.group!=Group::Wildlife)continue;
        if(actor.model==Sow)firstSeen=false;
        if(actor.model==Cub)firstSeen=true;
    }
    return d.model;
}
}
