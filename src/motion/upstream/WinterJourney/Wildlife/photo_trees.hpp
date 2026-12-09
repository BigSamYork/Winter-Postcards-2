#pragma once
#include "../show_types.hpp"

namespace winter {
struct PhotoTree {unsigned model; Pose pose; float scale;};
inline PhotoTree photoTreeAt(const Camera& cam,unsigned model,float x,float y,float height){
    PhotoTree t{model,{},height};
    t.pose.world=cam.ground(x,y);
    t.pose.yaw=std::atan2(-t.pose.world.x,-t.pose.world.z);
    return t;
}
inline PhotoTree cathedralTree(const Camera& cam,int hand){
    return hand==0?photoTreeAt(cam,2,1137,568,1.78f):photoTreeAt(cam,3,518,545,1.50f);
}
inline PhotoTree meadowTree(const Camera& cam,int hand,bool court){
    return hand==0?photoTreeAt(cam,1,court?1114.f:974.f,488,1.38f):
                   photoTreeAt(cam,0,court?202.f:584.f,545,1.56f);
}
inline PhotoTree cabinTree(const Camera& cam){return photoTreeAt(cam,1,731,556,1.28f);}
inline V photoLeader(const PhotoTree& t){
    // Position of the highest half-covered needle in the packed alpha map,
    // not the empty top of the rectangular donor crop.
    constexpr V tips[]={{.0121107f,.9867359f,0},{.0059524f,.9255952f,0},
                        {.01302f,.93359f,0},{.00629f,.91981f,0}};
    return t.pose.world+ry(t.pose.yaw)(tips[t.model]*t.scale);
}
inline V cathedralLeader(const PhotoTree& t){return photoLeader(t);}

// Winter Postcards 2 (3D): each card stands in the 3D sets as a round fir as wide as the card (the spans in
// forest_check.cpp, as a fraction of the height), so its boughs reach about .53 * aspect * height from the trunk.
inline float firReach(const PhotoTree& t){
    constexpr float aspect[]={91/128.f,23/56.f,94/289.f,66/106.f};
    return .53f*aspect[t.model]*t.scale;
}
// Winter Postcards 2 (3D): how far toward the lens (+z) a lane at depth z must bend near x for a body of half-width
// w and half-length l to pass in front of the fir (75 % as deep as wide toward the lens, so about .8 of its reach
// along z): fully within the fir's reach plus l (firSpan 1), easing out over 2 m more.
inline float firNeed(const PhotoTree& t,float z,float w){return std::max(0.f,t.pose.world.z+.8f*firReach(t)+w+.06f-z);}
inline float firSpan(const PhotoTree& t,float x,float l){return 1-ease((std::abs(x-t.pose.world.x)-firReach(t)-l)/2.f);}
inline float firBend(const PhotoTree& t,float x,float z,float w,float l){return firNeed(t,z,w)*firSpan(t,x,l);}
// Winter Postcards 2 (3D): a bear's body in rig metres (half-width, half-length).
inline float bearHalfWidth(unsigned model){return model==0?.30f:.22f;}
inline float bearHalfLength(unsigned model){return model==0?1.f:.75f;}

// The two booleans opt the host postcard into woodland guest scenery.
// Native backdrop species only: do not put these trees on ice or in a canyon.
inline void photoTrees(const Scene&s,bool bearTrail,bool yetiTrail,std::vector<PhotoTree>&out){
    bool visit=bearTrail||yetiTrail||(s.plate==29&&(s.story==Story::Bears||s.story==Story::Yeti))||
        (s.plate==4&&(s.story==Story::Deer||s.story==Story::Yeti));
    if(!visit)return;
    if(s.plate==29){
        bool rally=s.story==Story::Snowballs||s.meadowCourt;
        out.push_back(meadowTree(s.cam,1,rally));out.push_back(meadowTree(s.cam,0,rally));
    }else if(s.plate==4){
        out.push_back(cathedralTree(s.cam,1));out.push_back(cathedralTree(s.cam,0));
    }else if(s.plate==2){
        // Alternate print of the cabin negative. Keep the trail opening clear.
        out.push_back(cabinTree(s.cam));
    }
}
}
