#pragma once
#include "../RibbonRink/skating.hpp"
#include <stdexcept>
#include <vector>

namespace winter {
using namespace rink;
using rink::pi;
inline uint32_t shuffleKey(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
enum class Story {Quiet,Bears,Deer,Snowballs,Yeti,Santa,Sleigh,Market,Wreath,Express,Cutter,Sled,Nativity,Owl,Snowman,Rink,Elves,Lantern,Peek,Gifts,Pond,Village,ShoreSkate};
enum class Group {Wildlife,Village,Cast,Workshop};
struct Camera {
    float horizon=165,focal=1050,eye=2.15f;
    V at(float px,float py,float depth)const{return {(px-640)*depth/focal,eye+(horizon-py)*depth/focal,-depth};}
    V ground(float px,float py)const{
        if(py<=horizon)throw std::runtime_error("Ground mark above horizon");
        auto p=at(px,py,focal*eye/(py-horizon));p.y=0;return p;
    }
    V project(V p)const{return {640+p.x*focal/(-p.z),horizon+(eye-p.y)*focal/(-p.z),-p.z};}
};
struct Scene {Story story=Story::Quiet;int plate=2;double time=0;uint32_t seed=0;Camera cam{};bool crossing=false,meadowCourt=false;};
inline constexpr double trailSeconds=40.;
struct Draw {Group group=Group::Cast;unsigned model=0;Pose pose{};float scale=1,opacity=1;bool shadow=true;unsigned member=0;};
inline V flightAnchor(const Scene& s){
    double x=std::fmod(s.time,45.)*40.-270;float u=float((x+270)/1800.);
    // Clear the decorated treetop with the runners as well as the leading
    // pair. The mountain photograph is behind the team, never a sky stencil.
    float hill=float((x-335)/275.),clear=std::exp(-hill*hill*hill*hill);
    return s.cam.at(float(x),mix(164.f,78.f,clear)+3.f*std::sin(9.f*u),36.f);
}
}
