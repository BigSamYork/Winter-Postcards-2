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
