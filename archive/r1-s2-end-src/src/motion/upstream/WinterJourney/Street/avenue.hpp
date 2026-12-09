#pragma once
#include "../show_types.hpp"

namespace winter {
// Both prints use the same street crop. Stay between the converging kerbs
// until reaching the near cross street, where lateral travel is possible.
struct AvenueTurn {
    V from,corner,edge,in,out;
    float approach,total,radius;
    AvenueTurn(Camera cam,V origin,float laneX,int side):from(origin),
        corner(cam.ground(laneX,591)),edge(cam.ground(side>0?1410.f:-130.f,591)),
        in(unit(corner-from)),out(unit(edge-corner)),approach(len(corner-from)),
        total(approach+len(edge-corner)),radius(std::min(.41f,approach*.28f)){}
    V at(float distance)const{
        return from+in*distance+(out-in)*rampIntegral(distance-approach+radius,2*radius);
    }
    float yaw(float distance)const{
        V v=mix(in,out,ease((distance-approach+radius)/(2*radius)));
        return std::atan2(v.x,v.z);
    }
};
}
