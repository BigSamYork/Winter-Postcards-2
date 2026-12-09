#pragma once
#include "../Cast/cast.hpp"

namespace winter::village31 {
inline constexpr Camera camera{375.f,930.f,1.85f};
namespace detail {
using town::Path;
using town::Rig;
constexpr float routeLoop=6188.f;
inline town::Style gaitFor(unsigned id,uint32_t seed){
    auto gait=town::walkStyle(id,seed);
    // The child's offset puts them mid-stride at the long clock wrap. Fit an
    // integer number of cycles so a planted boot stays locked over that seam.
    gait.period=routeLoop/std::round(routeLoop/gait.period);
    return gait;
}
inline float phase(float t,float period){return t-period*std::floor(t/period);}
inline float span(float t,float a,float b){return ease((t-a)/(b-a));}
inline float turn(float a,float b,float f){return a+std::remainder(b-a,2*pi)*f;}
inline float travel(float t,float start,float stop){
    constexpr float accel=.86f;
    return (rampIntegral(t-start,accel)-rampIntegral(t-stop+accel,accel))/(stop-start-accel);
}
inline V meeting(const Camera& cam){return cam.ground(620,525);}
inline Path road(const Camera& cam,int who,float t){
    const float beat=phase(t,26.f);
    V center=meeting(cam),home=who?cam.ground(1030,498):cam.ground(251,548);
    V mark=center+V{who?.475f:-.475f,0,who?-.018f:.018f};
    V d=mark-home;
    float face=town::yawTo(d),back=town::yawTo(d*-1),across=who?-pi*.5f:pi*.5f;
    float u=travel(beat,who?1.9f:.4f,who?9.3f:8.2f)-travel(beat,who?16.2f:15.4f,who?24.2f:23.3f);
    float yaw=turn(face,across,span(beat,who?9.0f:7.8f,who?9.95f:9.05f));
    yaw=turn(yaw,back,span(beat,who?14.8f:14.1f,who?16.1f:15.4f));
    yaw=turn(yaw,face,span(beat,24.3f,25.85f));
    return {mix(home,mark,sat(u)),yaw};
}
template<class Route>
inline Rig walk(unsigned id,float t,float size,const town::Style& gait,Route route,float nod,float look){
    Path p=route(t);
    float speed=sat(len(route(t+.06f).p-route(t-.06f).p)/(.12f*1.02f));
    float arm=gait.sway*gait.beat(t,speed);
    Rig r(id,p.p,p.yaw,size);
    V l=r.local(town::walkSole(route,t,0,gait,.091f*size)),rr=r.local(town::walkSole(route,t,1,gait,.091f*size));
    r.begin(l,rr,.037f,.03f+.047f*speed,.065f*arm,look-.05f*arm,nod,.67f*arm,true);
    float beat=gait.arm*gait.beat(t,speed);
    r.palm(0,r.walkHand(0,beat));r.palm(1,r.walkHand(1,beat));
    return r;
}
inline Rig resident(const Scene& s,int who,float t){
    float beat=phase(t,26.f),greet=span(beat,who?9.f:7.8f,who?9.7f:8.7f)*(1-span(beat,who?10.2f:9.4f,who?11.1f:10.4f));
    float reach=span(beat,10.15f,11.95f)*(1-span(beat,13.72f,15.10f));
    auto route=[&](float at){return road(s.cam,who,at);};
    auto id=who?town::Claudia:6;
    Rig r=walk(id,t,1.f,gaitFor(id,s.seed),route,.04f+.12f*reach+.11f*greet,
               .18f*std::sin((2*pi/17.f)*t+who)*(.4f+.6f*greet));
    const int hand=who?0:1,free=1-hand;
    bool carrying=((int(std::floor(t/26))+(beat>=12.85f))&1)==who;
    // Both inside hands approach the same world-space bail from opposite sides.
    // Smooth reach/release envelopes hide the ownership switch during the hold.
    V carry=r.local(r.tip[hand])+r.pose.bones[1].r({hand?-.047f:.047f,.045f,.055f});
    V empty=r.local(r.tip[hand]);
    V bail=meeting(s.cam)+V{0,1.10f,.16f};
    r.palm(hand,mix(carrying?carry:empty,r.local(bail),reach));
    r.palm(free,mix(r.local(r.tip[free]),r.shoulder(free)+V{free?-.19f:.19f,.108f+.033f*std::sin(t*5.7f),.18f},greet));
    return r;
}
inline Path parcelRoad(const Camera& cam,float t){
    float beat=phase(t,34.f);
    V west=cam.ground(333,511),east=cam.ground(1007,486),d=east-west;
    float face=town::yawTo(d),back=town::yawTo(d*-1);
    float yaw=turn(face,back,span(beat,14.7f,16.3f));yaw=turn(yaw,face,span(beat,31.4f,33.4f));
    return {mix(west,east,sat(travel(beat,1,14.5f)-travel(beat,17.4f,30.9f))),yaw};
}
}
inline void perform(const Scene& s,std::vector<Draw>& out){
    if(s.story!=Story::Village||s.plate!=31)return;
    using namespace detail;
    float t=float(std::fmod(s.time,routeLoop));
    Rig a=resident(s,0,t),b=resident(s,1,t);a.emit(out);b.emit(out);
    float beat=phase(t,26.f);
    bool east=((int(std::floor(t/26))+(beat>=12.85f))&1)!=0;
    auto& carrier=east?b:a;V pin=carrier.tip[east?0:1];
    auto& lantern=town::prop(out,10,pin,1.24f,carrier.pose.yaw);
    float moving=sat(len(road(s.cam,int(east),t+.04f).p-road(s.cam,int(east),t-.04f).p)/.08f);
    auto gait=gaitFor(carrier.id,s.seed);
    lantern.pose.bones[0].r=rx(.13f*moving*std::sin(2*pi*gait.cycles(t)-.39f));
    float ct=t+3.f+float(s.seed%19)*.22f;
    auto route=[&](float at){return parcelRoad(s.cam,at);};
    Rig child=walk(5,ct,1.0f,gaitFor(5,s.seed),route,.16f+.07f*std::sin(ct*(2*pi/26.f)),.19f*std::sin(ct*(2*pi/17.f)));
    V box{0,child.shoulder(0).y-.22f,.237f};
    V l=child.palm(0,box+V{.126f,0,0}),r=child.palm(1,box+V{-.126f,0,0});
    child.emit(out);town::prop(out,16,(l+r)*.5f-V{0,.063f,0},.72f,child.pose.yaw);
}
}
