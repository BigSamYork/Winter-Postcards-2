#pragma once
#include "../show_types.hpp"
#include "../Village/Build/models.inc"
#include "../Cast/walk_style.hpp"

namespace winter::depot {
inline constexpr Camera camera{211,900,3.8f};
inline constexpr float yaw=-.52f;
inline constexpr V origin{-.90f,0,-18.60f};
inline constexpr Bind cast[]={
#include "elf_bind.inc"
};
inline constexpr unsigned cableModel=village_art::Count, bulbsModel=cableModel+1, glassModel=cableModel+2;
inline constexpr int links=32, lamps=12, drops=4;
inline constexpr float wireAt=1.066f, wireFront=.311f;
inline float span(float t,float a,float b){return ease((t-a)/(b-a));}
inline V world(V p){return origin+ry(yaw)(p);}
inline V installed(float u){
    float wave=std::sin(pi*u*4);
    return world({mix(-3.23f,-1.55f,u),wireAt-.082f*wave*wave,wireFront+.018f*wave*wave});
}
inline V glassPin(int n){return world({.64f+n*.644f,1.083f,.319f});}
inline V glassRack(int n){return world({.64f+n*.644f,.687f,.310f});}
inline float progress(float t){
    float u=0;
    for(int k=0;k<4;k++)u+=.25f*span(t,1.5f+k*5,4.85f+k*5);
    return u;
}
inline V feedTarget(float u){
    float lift=std::pow(std::sin(pi*4*u),2.f);
    return installed(u)+ry(yaw)({.012f*lift,.082f*lift,.096f*lift});
}
inline float jewelerX(float t){
    float x=.64f;
    for(int k=1;k<drops;k++)x+=.644f*span(t,k*6-.7f,k*6+.86f);
    return x;
}
inline float swivel(float t,int who){
    float face=pi+(who?1.18f:-.57f);
    return yaw+face+(who?.86f:-.95f)*span(t,who?25.f:21.3f,who?27.2f:23.6f);
}
inline V mark(float t,int who){
    // Both workers move along the outside of the boxes, clear of the doorway
    // and its steps. The electrician works right-handed from the west end.
    float x=who?jewelerX(t)+.296f:mix(-3.23f,-1.55f,progress(t))-.154f;
    float retreat=span(t,who?25.6f:22.0f,who?28.1f:25.1f);
    return world({x+(who?.54f:-.63f)*retreat,0,(who?.495f:.595f)+.60f*retreat});
}
inline V step(float t,int who,int foot,uint32_t seed=0){
    auto gait=postcard_walk::style(postcard_walk::Kind::Elf,who+45,seed);
    auto strike=gait.step(t,foot);
    auto place=[&](float at){return mark(at,who)+ry(swivel(at,who))({foot?-.081f:.081f,0,foot?.030f:-.019f});};
    V a=place(strike.mark),b=place(strike.mark+gait.period);V p=mix(a,b,ease(strike.swing));
    p.y+=std::min(gait.lift,.34f*len(b-a))*std::sin(pi*strike.swing);return p;
}
struct Worker{
    const Bind& j;Draw d;std::array<V,2> hands{},soles{};
    V local(V p)const{return ry(-d.pose.yaw)(p-d.pose.world);}
    V global(V p)const{return d.pose.world+ry(d.pose.yaw)(p);}
    V solve(int k,V root,V target,V pole,bool arm){
        auto& bones=d.pose.bones;
        V a=j[k],b=j[k+1],c=j[k+2],end=c+(arm?unit(c-b)*.047f:V{});
        float la=len(b-a),lb=len(end-b);V dir=unit(target-root);
        float reach=std::clamp(len(target-root),std::abs(la-lb)+.0001f,la+lb-.00004f);
        float h=(reach*reach+la*la-lb*lb)/(2*reach);
        V mid=root+dir*h+unit(pole-dir*dot(pole,dir))*std::sqrt(std::max(0.f,la*la-h*h));
        Rot fore=aim(end-b,root+dir*reach-mid);
        bones[k]=attach(a,root,aim(b-a,mid-root));bones[k+1]=attach(b,mid,fore);
        bones[k+2]=attach(c,bones[k+1](c),arm?fore:Rot{});
        return global(bones[k+2](end));
    }
};
inline Worker crew(float t,int who,uint32_t seed=0){
    Worker w{cast[who]};auto& j=w.j;auto& p=w.d.pose;auto& b=p.bones;
    w.d.group=Group::Workshop;w.d.model=who;p.world=mark(t,who);p.yaw=swivel(t,who);
    V feet[2]={w.local(step(t,who,0,seed)),w.local(step(t,who,1,seed))};
    float u=progress(t),inspect=span(t,who?24.f:20.8f,who?27.6f:24.9f);
    int job=std::min(3,int(std::max(0.f,t)/6));float btime=t-job*6;
    float pick=span(btime,.90f,1.76f),lift=span(btime,2.06f,3.88f),release=span(btime,4.52f,5.50f);
    V aimAt=who?mix(glassRack(job),glassPin(job),lift):feedTarget(u);
    if(who)aimAt=aimAt+ry(yaw)({0,.013f*std::sin(pi*lift),.136f*std::sin(pi*lift)});
    float active=who?pick*(1-release):1.f-span(t,20.05f,21.3f);
    float dip=who?.17f*pick*(1-lift):.027f;
    float stride=sat(len(mark(t+.045f,who)-mark(t-.045f,who))/.048f);
    auto gait=postcard_walk::style(postcard_walk::Kind::Elf,who+45,seed);
    float swing=gait.beat(t,stride),sway=gait.sway*swing;
    V hip=(j[3]+j[9])*.5f;
    V root{.016f*sway,hip.y-j[17].y-.030f-dip+.0035f*std::cos(t*2.23f+who),-.030f*dip};
    for(int k=0;k<2;k++){
        int f=3+k*6;V ankle=feet[k]-(j[17+k]-j[f+2]),h=j[f]-hip;
        float r=.997f*(len(j[f+1]-j[f])+len(j[f+2]-j[f+1]));
        float x=root.x+h.x-ankle.x,z=root.z+h.z-ankle.z;
        root.y=std::min(root.y,ankle.y-h.y+std::sqrt(std::max(.0001f,r*r-x*x-z*z)));
    }
    float lean=.049f+.115f*active+.55f*dip;
    b[0]=attach(hip,root,rx(lean*.22f)*rz(-.024f*sway));b[1]=attach(j[1],b[0](j[1]),rx(lean)*ry((who?.10f:-.12f)*active));
    V neck=j[2]+V{0,-.038f,0};V look=w.local(aimAt)-b[1](neck);
    float direction=mix(std::clamp(std::atan2(look.x,look.z),-.62f,.62f),(who?-.40f:.42f)+.22f*std::sin(.67f*t),inspect);
    float nod=mix(std::clamp(-std::atan2(look.y,std::hypot(look.x,look.z)),-.5f,.66f),-.15f+.10f*std::sin(.83f*t),inspect);
    b[2]=attach(neck,b[1](neck),ry(direction)*rx(nod));
    int activeHand=who?0:1;
    for(int k=0;k<2;k++){
        int f=3+6*k,arm=f+3;float side=k?-1.f:1.f;
        w.solve(f,b[0](j[f]),feet[k]-(j[17+k]-j[f+2]),{side*.07f,0,1},false);
        w.soles[k]=w.global(b[f+2](j[17+k]));
        V sh=b[1](j[arm]),rest=sh+V{side*.047f,-.265f+.025f*std::cos(t*1.04f+k),.097f+side*.073f*gait.arm*swing};
        V target=rest;
        if(k==activeHand)target=mix(rest,w.local(aimAt),active);
        else{
            V attend=who?sh+V{side*.011f,-.17f,.20f}:w.local(aimAt)+V{side*.094f,-.105f,-.055f};
            target=mix(rest,attend,who?.80f*pick*(1-release):.86f*active);
            target.y+=.007f*std::sin(t*3.1f+k);
        }
        w.hands[k]=w.solve(arm,sh,target,{side*.65f,-.79f,-.36f},true);
    }
    for(int k=15;k<=16;k++){auto& parent=b[k==15?1:15];b[k]=attach(j[k],parent(j[k]),parent.r*rx(.073f+.051f*std::sin(t*2.7f+k)));}
    return w;
}
inline V stringPoint(float v,float u,V hand){
    if(u>=1.f)return installed(v);
    if(v<=u){
        float prev=std::floor(u*4)*.25f,amount=(v-prev)/std::max(.00001f,u-prev);
        return installed(v)+(hand-installed(u))*ease(amount);
    }
    // The full uninstalled length is stored in visible loops in the gloved
    // hand. Each paid-out vertex leaves the SAME coil, including its lamp.
    float rem=(v-u)*1.68f,angle=rem/.0615f;
    return hand+ry(yaw)({.016f*rem,.0615f*(std::cos(angle)-1.f),.0615f*std::sin(angle)});
}
inline Draw prop(unsigned model){Draw d;d.group=Group::Village;d.model=model;d.shadow=false;return d;}
inline void perform(const Scene& s,std::vector<Draw>& out){
    if(s.plate!=24||s.story!=Story::Express)return;
    // No wrapping the installation. Small idle motions keep running after the
    // last clip even on holds lasting hours; installed geometry stays locked.
    float t=float(std::min(std::max(s.time,0.),40.));
    if(s.time>40.)t=float(40.+std::fmod(s.time-40.,900.));
    auto a=crew(t,0,s.seed),b=crew(t,1,s.seed);out.push_back(a.d);out.push_back(b.d);
    float u=progress(t);V hand=a.hands[1];
    for(int batch=0;batch<2;batch++){
        Draw wire=prop(cableModel);
        for(int i=0;i<16;i++){
            float j=float(batch*16+i);V p=stringPoint(j/links,u,hand),q=stringPoint((j+1)/links,u,hand);
            V dx=q-p,w=unit(dx),z=unit(cross(w,std::abs(w.y)<.9f?V{0,1,0}:V{0,0,1})),y=cross(z,w);
            wire.pose.bones[i]={{dx,y,z},p};
        }
        out.push_back(wire);
    }
    Draw lights=prop(bulbsModel),glass=prop(glassModel);
    for(int i=0;i<lamps;i++)lights.pose.bones[i].offset=stringPoint((i+.5f)/lamps,u,hand);
    for(int i=0;i<drops;i++){
        float at=t-6*i;V p=at<1.88f?glassRack(i):at<4.19f?b.hands[0]:glassPin(i);
        float swing=.11f*std::exp(-std::max(0.f,at-4.19f)*1.7f)*std::sin(std::max(0.f,at-4.19f)*8);
        glass.pose.bones[i]={rz(swing),p};
    }
    out.push_back(lights);out.push_back(glass);
}
}
