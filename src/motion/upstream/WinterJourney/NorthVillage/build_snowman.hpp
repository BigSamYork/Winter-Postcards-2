#pragma once
#include "village31.hpp"

namespace winter::snowyard {
constexpr float size=.74f;
constexpr V pins[]={{0,.39f,0},{0,.89f,0},{0,1.32f,0},{0,1.535f,0},
                    {.25f,.98f,.02f},{-.25f,.98f,.02f}};
inline float cue(float t,float a,float b){return ease((t-a)/(b-a));}
struct Piece {V at;Rot r;float growth=1;};
inline Piece piece(int k,float t){
    if(k==0){
        float u=cue(t,.7f,8.4f),g=mix(.56f,1.f,u);
        return {{mix(-1.54f,0,u),size*pins[0].y*g,0},rz((1-u)*6.15f),g};
    }
    if(k==1){
        float u=cue(t,4.4f,12.7f),up=cue(t,13.0f,15.2f),across=cue(t,14.7f,17.0f),set=cue(t,16.95f,17.65f);
        float g=mix(.68f,1.f,u);V at{mix(1.95f,.64f,u)*(1-across),mix(size*.34f*g,pins[1].y*size+.075f,up)-.075f*set,-.15f*(1-u)};
        return {at,rz(-(1-u)*6.20f),g};
    }
    if(k==2||k==3){
        bool hat=k==3;float lift=hat?cue(t,25.2f,27.7f):cue(t,18.3f,21.8f);
        float across=hat?cue(t,27.7f,30.4f):cue(t,21.9f,25.9f);
        float seat=hat?cue(t,30.4f,31.2f):cue(t,25.9f,26.8f);
        constexpr float tilt=.56f;
        V floor=hat?V{.95f,.318f*size*std::sin(tilt)+.004f,-.70f}:V{-1.12f,.25f*size,-.70f};
        float easeDown=hat?.044f:.065f;
        V p=mix(floor,pins[k]*size,across);p.y=mix(floor.y,pins[k].y*size+easeDown,lift)-easeDown*seat;
        if(hat){float axis=town::yawTo({1,0,-.55f});return {p,ry(axis)*rx(-tilt*(1-lift))*ry(-axis)};}
        return {p,ry((1-across)*.60f)};
    }
    float side=k==4?1.f:-1.f;
    float lift=cue(t,36.1f,38),seat=cue(t,38.1f,40.5f);
    auto place=mix(V{side*.34f,.018f,.63f},pins[k]*size+V{side*.14f,0,.28f},lift);
    return {mix(place,pins[k]*size,seat),rz(side*.31f*(1-lift))*rx(-.60f*(1-lift))};
}
struct Task {int k;float grip;};
inline Task job(int who,float t){
    if(who==0){
        if(t<10)return {0,cue(t,-.50f,.7f)*(1-cue(t,8.4f,9.7f))};
        if(t<27.8f)return {2,cue(t,15.4f,18.2f)*(1-cue(t,26.8f,27.7f))};
    }else{
        if(t<21)return {1,cue(t,1.2f,4.3f)*(1-cue(t,17.65f,18.55f))};
        if(t<32)return {3,cue(t,23.75f,25.15f)*(1-cue(t,31.2f,31.94f))};
    }
    return {who==0?5:4,cue(t,34.45f,36.1f)*(1-cue(t,40.5f,42.1f))};
}
inline V outside(int who,int k){float side=who?1.f:-1.f;
    return unit(k<2?V{side,0,.06f}:k<4?V{side,0,-.55f}:V{side*.28f,0,1});}
inline V palms(int who,int hand,Piece p,int k){
    float s=who?1.f:-1.f,side=hand?-1.f:1.f;V out=outside(who,k),right{-out.z,0,out.x};
    if(k>=4){bool fork=side*s<0;float x=fork?.52f:.245f,y=fork?.256f:.39f*x;
        return p.at+p.r(V{s*x,y,0}*size)+out*(fork?.035f-.008f*cue(p.at.y,.20f,.52f):.024f);}
    if(k==3)return p.at+p.r(out*.232f+right*(side*.088f)+V{0,.016f,0});
    float radius=(k==0?.44f:k==1?.345f:.248f)*size*p.growth;
    return p.at+(out*(k==2?.82f:.65f)+right*(side*.48f)+V{0,k==2?mix(.29f,-.21f,cue(p.at.y,.25f,.76f)):.56f,0})*radius+out*(k==2?.040f:.023f)+V{0,.008f,0};
}
#include "builder_motion.inl"
inline void perform(const Scene& s,std::vector<Draw>& out){
    if(s.story!=Story::Village||s.plate!=31)return;
    float t=float(s.time);V origin=s.cam.ground(916,562);Draw snow;snow.model=30;snow.scale=size;snow.pose.world=origin;
    for(int k=0;k<6;k++){auto part=piece(k,t);Rot r=part.r;
        r.x=r.x*part.growth;r.y=r.y*part.growth;r.z=r.z*part.growth;
        snow.pose.bones[k]=attach(pins[k],part.at*(1/size),r);}
    out.push_back(snow);
    if(s.time>=gameStart)game::draw(game::yardPitch(origin,s.seed),s.time-gameStart,out);
    else {auto a=builder(0,t,origin,s.seed),b=builder(1,t,origin,s.seed);a.emit(out);b.emit(out);}
}
}
