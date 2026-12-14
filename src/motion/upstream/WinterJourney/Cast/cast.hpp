#pragma once
#include "../show_types.hpp"
#include "../Street/avenue.hpp"
#include "walk_style.hpp"

namespace winter::town {
inline constexpr unsigned Claudia=7; // East lantern keeper and the courier's neighbor.
constexpr Bind joints[]{
#include "Build/cast_bind.inc"
};
inline float curve(float t,float a,float b){return ease((t-a)/(b-a));}
inline float yawTo(V d){return std::atan2(d.x,d.z);}
struct Path{V p;float yaw;};
struct Rig{
    unsigned id;Pose pose;float scale=1;
    std::array<V,2> soles,tip;
    // Biomechanical adult walking state populated by walkFoot() (Session 21, studies/r1/s21/adult-walking-motion-study.md):
    std::array<bool,2> hasWalkFoot{{false,false}};
    std::array<V,2> walkAnkleLocal{};
    std::array<Rot,2> walkFootRot{};
    std::array<float,2> walkSupportW{{1.f,1.f}};
    std::array<float,2> walkLoadYield{{0.f,0.f}};

    Rig(unsigned model,V pos,float angle,float sz=1):id(model),scale(sz){pose.world=pos;pose.yaw=angle;}
    V world(V q)const{return pose.world+ry(pose.yaw)(q*scale);}
    V local(V p)const{return ry(-pose.yaw)(p-pose.world)*(1/scale);}

    // Biomechanical 4-stage adult walking foot & ankle solver (heel-strike -> flat mid-stance -> forefoot heel-off ->
    // 56-deg swing knee flexion, narrow step width under hips, C1-continuous transitions, zero planted-sole slip).
    template<class Travel>
    V walkFoot(Travel route,float t,int foot,const postcard_walk::Style& gait,float width){
        const auto& j=joints[id];
        if(j[2].y<1.3f){
            // Children keep their lively bouncy gait unchanged.
            auto strike=gait.step(t,foot);
            auto mark=[&](float at){auto p=route(at);return p.p+ry(p.yaw)({foot?-width:width,0,0});};
            V a=mark(strike.mark),b=mark(strike.mark+gait.period);
            V p=mix(a,b,ease(strike.swing));p.y+=std::min(gait.lift,.17f*len(b-a))*std::sin(pi*strike.swing);
            return local(p);
        }
        auto smoother5=[](float x){x=sat(x);return x*x*x*(10.f+x*(-15.f+6.f*x));};
        const int an=5+6*foot,so=17+foot;
        const float hs=(j[2].y-j[17].y)/1.54f;
        const float w=width*.88f; // natural narrow adult walking step base (~17.2 cm, inside hips yet separated!)
        const float shift=gait.offset+foot*gait.otherFoot,clock=t/gait.period+shift,idx=std::floor(clock);
        const float u=clock-idx,duty=gait.duty;
        const float markTime=(idx-shift+.5f*duty)*gait.period;
        auto sampleMark=[&](float at)->Path{auto s=route(at);return {s.p+ry(s.yaw)({foot?-w:w,0,0}),s.yaw};};
        const Path mA=sampleMark(markTime),mB=sampleMark(markTime+gait.period);
        const float stepDist=len(mB.p-mA.p);
        const float moveAmt=sat((stepDist/std::max(scale,.1f)-.015f)/.14f);

        const V soleOff=j[so]-j[an];
        const V heelOff=soleOff+V{0,0,-.092f*hs};
        const V ballOff=soleOff+V{0,0,+.042f*hs};
        const float toeOut=foot?-.055f:.055f;
        auto ankleAt=[&](const Path& m,float pitch)->V{
            const float fy=m.yaw+toeOut;
            const Rot fr=ry(fy)*rx(pitch);
            if(pitch<0.f){
                V heelW=m.p+ry(fy)({0,0,-.092f*hs*scale});
                return heelW-fr(heelOff*scale);
            }
            if(pitch>0.f){
                V ballW=m.p+ry(fy)({0,0,+.042f*hs*scale});
                return ballW-fr(ballOff*scale);
            }
            return m.p-fr(soleOff*scale);
        };

        V ankleW; float pitch=0.f,footYaw=mA.yaw+toeOut,supp=1.f,yieldY=0.f;
        if(u<duty){
            const float su=u/duty;
            if(su<.18f){
                // Phase 1: Crisp heel-strike (-19.5 deg toes-up) rolling smoothly onto flat sole around planted heel
                pitch=-.34f*moveAmt*(1.f-ease(su/.18f));
            }else if(su<.42f){
                // Phase 2: Mid-stance flat support (bit-identical planted mark, zero slip!)
                pitch=0.f;
            }else{
                // Phase 3: Early, clearly visible forefoot heel-off (+32 deg plantarflexion, ~8.5 cm heel rise!)
                pitch=+.56f*moveAmt*ease((su-.42f)/.58f);
            }
            ankleW=ankleAt(mA,pitch);
            supp=1.f-smoother5((su-.68f)/.32f);
            if(su<.32f)yieldY=.0065f*hs*moveAmt*std::sin(pi*su/.32f);
        }else{
            // Phase 4: Swing phase — brisk early hip advance + ~14 cm heel lift under hip (~65-68 deg swing knee fold!)
            const float sw=(u-duty)/(1.f-duty);
            const float p0=+.56f*moveAmt,p1=-.34f*moveAmt;
            const V a0=ankleAt(mA,p0),a1=ankleAt(mB,p1);
            const float adv=ease(std::pow(sw,.82f));
            const float bell=std::sin(pi*std::pow(sw,.86f));
            const float peakLift=std::min(.138f*hs*scale,.32f*stepDist)*moveAmt;
            footYaw=mA.yaw+std::remainder(mB.yaw-mA.yaw,2.f*pi)*adv+toeOut;
            // Subtle 2.6 cm outward mid-swing malleolus clearance so calves never cross over on curved turns!
            ankleW=mix(a0,a1,adv)+ry(footYaw)({(foot?-1.f:1.f)*.026f*bell*moveAmt*scale,0,0});
            ankleW.y=mix(a0.y,a1.y,ease(sw))+peakLift*std::pow(bell,1.20f);
            pitch=(sw<.54f)?mix(p0,-.35f*moveAmt,ease(sw/.54f)):mix(-.35f*moveAmt,p1,ease((sw-.54f)/.46f));
            supp=0.f;
        }
        hasWalkFoot[foot]=true;
        walkAnkleLocal[foot]=local(ankleW);
        walkFootRot[foot]=ry(footYaw-pose.yaw)*rx(pitch);
        walkSupportW[foot]=supp;
        walkLoadYield[foot]=yieldY;
        return walkAnkleLocal[foot]+soleOff;
    }

    void begin(V left,V right,float squat,float lean,float twist,float look,float nod,float sway,float walking=0){
        auto& j=joints[id];auto& b=pose.bones;
        V hip=(j[3]+j[9])*.5f;
        const bool adult=j[2].y>=1.3f;
        const bool bioWalk=adult&&(hasWalkFoot[0]||hasWalkFoot[1]);
        if(bioWalk){
            // Un-splayed standing hip height: bringing the wide skating A-pose ankles (+/-21.6 cm) inward under the
            // hips (+/-7.4 cm) adds ~6.8 mm of vertical limb length; using trueStandY lets stance knees extend to ~6 deg!
            const float la=len(j[4]-j[3]),lb=len(j[5]-j[4]),dx=std::max(0.f,std::abs(j[3].x)-.086f);
            const float trueStandY=(j[5].y-j[17].y)+std::sqrt(std::max(.01f,(la+lb)*(la+lb)-dx*dx));
            float deliberate=squat<=.08f?0.f:(squat-.08f)*sat((squat-.08f)/.10f);
            float baseY=trueStandY-.0015f-deliberate-(walkLoadYield[0]+walkLoadYield[1]);
            float leanWalk=lean<=.08f?.35f*lean:lean-.052f;
            V root{.014f*sway,baseY,-.08f*deliberate};
            Rot pelvis=ry(twist*.36f)*rz(.024f*sway)*rx(leanWalk*.22f);
            const float maxLeg=(la+lb)*.9988f; // ~3.9 deg crisp straight stance knee!
            float reqY=baseY;
            for(int k=0;k<2;k++){
                int f=3+6*k;
                V ankle=hasWalkFoot[k]?walkAnkleLocal[k]:((k?right:left)-(j[17+k]-j[f+2]));
                V d=pelvis(j[f]-hip);
                float x=root.x+d.x-ankle.x,z=root.z+d.z-ankle.z;
                float limY=ankle.y-d.y+std::sqrt(std::max(.0001f,maxLeg*maxLeg-x*x-z*z));
                float w=hasWalkFoot[k]?walkSupportW[k]:1.f;
                if(w>.001f&&limY<reqY)reqY=mix(reqY,limY,w);
            }
            root.y=std::min(root.y,reqY);
            b[0]=attach(hip,root,pelvis);
            b[1]=attach(j[1],b[0](j[1]),ry(twist)*rx(leanWalk)*rz(sway*.017f));
            V neck=j[2]+V{0,-.04f,0};b[2]=attach(neck,b[1](neck),ry(look)*rx(nod));
            for(int k=0;k<2;k++){
                int f=3+6*k;
                V ankle=hasWalkFoot[k]?walkAnkleLocal[k]:((k?right:left)-(j[17+k]-j[f+2]));
                Rot fRot=hasWalkFoot[k]?walkFootRot[k]:Rot{};
                // Clean sagittal knee tracking over the 2nd toe (replaces the wide +/-0.08 skating knee splay!)
                chain(f,b[0](j[f]),ankle,{k?-.015f:.015f,0,1},false,fRot);
                soles[k]=world(b[f+2](j[17+k]));
            }
            for(int k=15;k<=16;k++)b[k]=attach(j[k],b[1](j[k]),b[1].r);
            hasWalkFoot={false,false};
            return;
        }
        if(adult){float r=squat<=.06f?.75f*squat:.045f*sat(1-(squat-.06f)/.06f);squat-=r;}
        // A raised swing foot does not carry the pelvis. Leave some knee
        // flexion in reserve for the planted leg during weight transfer.
        squat+=walking*(adult?.00625f:.025f)*(hip.y-j[17].y);
        V root{.014f*sway,hip.y-j[17].y-squat+mix(.5f,.12f,walking)*(left.y+right.y),-.12f*squat};
        Rot pelvis=ry(twist*.32f)*rz(.022f*sway)*rx(lean*.25f);
        const V feet[]={left,right};
        for(int k=0;k<2;k++){int f=3+6*k;V ankle=feet[k]-(j[17+k]-j[f+2]);V d=pelvis(j[f]-hip);
            float x=root.x+d.x-ankle.x,z=root.z+d.z-ankle.z,leg=(len(j[f+1]-j[f])+len(j[f+2]-j[f+1]))*(adult?.990f:.996f);
            root.y=std::min(root.y,ankle.y-d.y+std::sqrt(std::max(.0001f,leg*leg-x*x-z*z)));}
        b[0]=attach(hip,root,pelvis);b[1]=attach(j[1],b[0](j[1]),ry(twist)*rx(lean)*rz(sway*.017f));
        V neck=j[2]+V{0,-.04f,0};b[2]=attach(neck,b[1](neck),ry(look)*rx(nod));
        for(int k=0;k<2;k++){int f=3+6*k;
            chain(f,b[0](j[f]),feet[k]-(j[17+k]-j[f+2]),{k?-.08f:.08f,0,1},false);
            soles[k]=world(b[f+2](j[17+k]));
        }
        for(int k=15;k<=16;k++)b[k]=attach(j[k],b[1](j[k]),b[1].r);
    }
    V shoulder(int k)const{return pose.bones[1](joints[id][6+k*6]);}
    V rest(int k,float swing=0)const{return shoulder(k)+V{k?-.055f:.055f,-(joints[id][2].y*.224f),.115f+swing};}
    V walkHand(int k,float beat)const{
        const auto& j=joints[id];int f=6+6*k;
        float reach=len(j[f+1]-j[f])+len(j[f+2]-j[f+1])+.034f*j[2].y;
        float side=k?-1.f:1.f,forward=.042f+side*.155f*beat;
        float sideSpace=id==2?.345f:.285f;
        return pose.bones[1](j[f]+V{side*sideSpace,-std::sqrt(.986f*.986f-forward*forward-sideSpace*sideSpace),forward}*reach);
    }
    V palm(int k,V target){
        int f=6+6*k;tip[k]=world(chain(f,shoulder(k),target,{k?-.63f:.63f,-.86f,-.44f},true));return tip[k];
    }
    V chain(int f,V root,V end,V pole,bool arm,Rot footEnd={}){
        auto& j=joints[id];V a=j[f],b=j[f+1],c=j[f+2],contact=c+(arm?unit(c-b)*(.034f*j[2].y):V{});
        float la=len(b-a),lb=len(contact-b),d=std::clamp(len(end-root),std::abs(la-lb)+.0001f,la+lb-.00005f);
        V u=unit(end-root),v=unit(pole-u*dot(u,pole));float along=(la*la+d*d-lb*lb)/(2*d);
        V middle=root+u*along+v*std::sqrt(std::max(0.f,la*la-along*along)),at=root+u*d;
        auto lower=aim(contact-b,at-middle);
        pose.bones[f]=attach(a,root,aim(b-a,middle-root));pose.bones[f+1]=attach(b,middle,lower);
        pose.bones[f+2]=attach(c,pose.bones[f+1](c),arm?lower:footEnd);
        return pose.bones[f+2](contact);
    }
    void emit(std::vector<Draw>& out,bool shadow=true){Draw d;d.model=id;d.pose=pose;d.scale=scale;d.shadow=shadow;out.push_back(d);}
};
inline Draw& prop(std::vector<Draw>& out,unsigned id,V at,float size=1,float angle=0){
    Draw d;d.model=id;d.pose.world=at;d.pose.yaw=angle;d.scale=size;out.push_back(d);return out.back();
}
template<class Travel> inline V step(Travel route,float t,int foot,float period,float width){
    float u=t/period+.5f*foot;u-=std::floor(u);float at=t+(.29f-u)*period;
    auto mark=[&](float tt){auto s=route(tt);return s.p+ry(s.yaw)({foot?-width:width,0,0});};
    V a=mark(at),b=mark(at+period);float f=sat((u-.58f)/.42f);V p=mix(a,b,ease(f));
    p.y+=std::min(.048f,.17f*len(b-a))*std::sin(pi*f);return p;
}
inline uint32_t hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
inline void dressClaudia(uint32_t seed,std::vector<Draw>& out){
    constexpr unsigned skirt=28,snowPants=29;
    const unsigned look=hash(seed^0x434c4155u)%3;
    if(!look)return; // The base model already wears black leggings.
    for(const Draw& d:out)if(d.group==Group::Cast&&d.model==Claudia){
        Draw garment=d;garment.model=look==1?skirt:snowPants;out.push_back(garment);return;
    }
}
inline float walkBeat(float t,float period,float speed){
    // At .58 of a stride the same-side boot is furthest aft, not forward.
    return -std::cos(2*pi*(t/period-.055f))*speed;
}
using postcard_walk::Kind;
using postcard_walk::Style;
inline Style walkStyle(unsigned id,uint32_t seed,bool loaded=false){
    return postcard_walk::style(joints[id][2].y<1.3f?Kind::Child:loaded?Kind::Loaded:Kind::Adult,id,seed);
}
template<class Travel> inline V walkSole(Travel route,float t,int foot,const Style& gait,float width){
    auto strike=gait.step(t,foot);
    auto mark=[&](float at){auto p=route(at);return p.p+ry(p.yaw)({foot?-width:width,0,0});};
    V a=mark(strike.mark),b=mark(strike.mark+gait.period);
    V p=mix(a,b,ease(strike.swing));p.y+=std::min(gait.lift,.17f*len(b-a))*std::sin(pi*strike.swing);
    return p;
}
#include "snowball_game.hpp"
inline Rig walker(unsigned model,Camera cam,float t,float x,float y,float dx,float dy,float size,float look,float wave){
    float d=std::hypot(dx,dy);auto route=[&](float tt){
        float u=(1-std::cos(tt*.105f))*.5f;float turn=std::tanh(std::sin(tt*.105f)*6);
        auto a=cam.ground(x,y),b=cam.ground(x+dx,y+dy);V p=mix(a,b,u);p.z+=.14f*std::sin(tt*.105f);
        float yaw=d>1?yawTo(b-a)+(1-turn)*pi*.5f:look;return Path{p,yaw};};
    auto path=route(t);Rig r(model,path.p,path.yaw,size);
    auto gait=walkStyle(model,0);
    float speed=sat(std::abs(std::sin(t*.105f))*d/305),arm=gait.sway*gait.beat(t,speed);
    r.begin(r.walkFoot(route,t,0,gait,.098f*size),r.walkFoot(route,t,1,gait,.098f*size),.031f,.067f,.071f*arm,look-.14f*arm,.018f*std::sin(.7f*t),arm,true);
    float beat=gait.arm*gait.beat(t,speed);
    r.palm(0,mix(r.walkHand(0,beat),r.shoulder(0)+V{.24f+.073f*std::sin(t*5),.17f,.12f},wave));
    r.palm(1,r.walkHand(1,beat));return r;
}
inline Rig roadWalker(const Scene& s,unsigned id,int lane,float t,float size,float wave=0){
    constexpr float lanes[]={449,534,625,738,838};
    float x=lanes[lane];int side=((s.seed>>(lane+2))^lane)&1?1:-1;
    AvenueTurn street(s.cam,s.cam.ground(611+(x-611)*.225f,405.f+lane*1.35f),x,side);
    float cycle=street.total*(3.12f+.13f*lane);
    auto gait=walkStyle(id,s.seed);
    auto travel=[&](float at){
        float phase=2*pi*at/cycle,u=(1-std::cos(phase))*.5f,d=street.total*u;
        return Path{street.at(d),street.yaw(d)+pi*.5f*(1-std::tanh(7.f*std::sin(phase)))};
    };
    auto p=travel(t);Rig r(id,p.p,p.yaw,size);
    float speed=sat(len(travel(t+.04f).p-travel(t-.04f).p)/.088f);
    float beat=gait.beat(t,speed),arm=gait.arm*beat,sway=gait.sway*beat;
    r.begin(r.walkFoot(travel,t,0,gait,.098f*size),r.walkFoot(travel,t,1,gait,.098f*size),
            .034f,.062f,.050f*sway,.1f-.085f*sway,.016f*std::sin(t*.72f),.65f*sway,true);
    r.palm(0,mix(r.walkHand(0,arm),r.shoulder(0)+V{.24f+.073f*std::sin(t*5),.17f,.12f},wave));
    r.palm(1,r.walkHand(1,arm));return r;
}
inline void santa(const Scene& s,std::vector<Draw>& out){
    float t=float(s.time)+float(s.seed%23)*.21f;
    if(s.story==Story::Santa){
        float wave=curve(std::fmod(t,17.f),3,4.3f)*(1-curve(std::fmod(t,17.f),7,8.2f));
        auto r=roadWalker(s,2,2,t+8,1.f,wave);r.emit(out);
    }else{
        V anchor=flightAnchor(s);prop(out,15,anchor,1.f).shadow=false;
        Rig r(2,anchor+V{.11f,.58f,0},pi*.5f,.83f);r.begin({.115f,-.54f,.30f},{-.115f,-.54f,.30f},.27f,.07f,0,.19f,-.04f,.10f*std::sin(t));
        r.palm(1,r.shoulder(1)+V{-.06f,-.21f,.27f});r.palm(0,r.shoulder(0)+V{.25f,.15f+.035f*std::sin(3*t),.10f});r.emit(out,false);
    }
}
#include "sheep.hpp"
inline void nativity(const Scene& s,std::vector<Draw>& out){
    float t=float(s.time);V center=s.cam.ground(879,542);float scale=.90f;
    auto offset=[&](V p){return center+p*scale;};
    prop(out,12,center,scale);auto& crib=prop(out,11,offset({0,0,.23f}),scale);
    crib.pose.bones[1].offset.y=.0028f*(1+std::sin(t*2.43f));
    V pillow{.145f,.504f,.011f};crib.pose.bones[2]=attach(pillow,pillow+crib.pose.bones[1].offset,ry(.021f*std::sin(.41f*t)));
    Rig mary(3,offset({-.49f,0,-.01f}),.73f,scale);
    mary.begin({.095f,0,.21f},{-.11f,0,.16f},.43f,.29f+.035f*std::sin(t*.24f),.06f,.31f,.42f,.12f);
    float soothe=.5f-.5f*std::cos(t*.48f);
    mary.pose.bones[15]={};mary.palm(0,mix(mary.shoulder(0)+V{.018f,-.33f,.25f},mary.local(offset({-.095f,.52f,.23f})),.75f*soothe));
    mary.palm(1,mary.rest(1,.073f+.032f*soothe));mary.emit(out);
    Rig joseph(4,offset({.60f,0,-.15f}),-.76f,scale);
    joseph.begin({.11f,0,.04f},{-.10f,0,-.08f},.039f,.074f,-.07f,-.19f+.11f*std::sin(t*.23f),.26f,.09f);
    auto hold=joseph.palm(0,joseph.shoulder(0)+V{.08f,-.21f,.23f});
    joseph.pose.bones[15]={};
    joseph.palm(1,mix(joseph.rest(1,.10f),joseph.shoulder(1)+V{.09f,-.165f,.23f},.5f+.5f*std::sin(t*.32f)));
    joseph.emit(out);
    prop(out,17,{hold.x,0,hold.z},scale);prop(out,10,offset({-.96f,1.61f,.28f}),1.28f*scale);
    sheep::draw(out,offset({1.92f,0,.71f}),.91f*scale,s.time);
    constexpr V visitors[]={{-1.63f,0,.67f},{-2.38f,0,.13f},{-3.18f,0,.36f}};
    for(unsigned k=0;k<3;k++){
        float beat=.5f+.5f*std::sin(t*.32f+k*2.11f);
        auto route=[&](float tm){
            float approach=curve(tm,1.f+k*1.85f,6.2f+k*1.85f);
            V at=offset(visitors[k]+V{-.84f*(1-approach),0,.12f*(1-approach)});
            return Path{at,yawTo(center-at)-.17f};
        };
        auto path=route(t);float offer=curve(t,7.2f+k*4,9.5f+k*4)*(1-curve(t,12.f+k*4,15.f+k*4));
        float bow=.047f+.17f*offer+.037f*beat+(k==0?.08f:0);
        Rig king(22+k,path.p,path.yaw,scale);
        auto gait=walkStyle(22+k,s.seed,true);
        king.begin(king.walkFoot(route,t,0,gait,.098f*scale),king.walkFoot(route,t,1,gait,.098f*scale),bow,.10f+.57f*bow,.045f,
                   .07f*std::sin(t*.29f+k),.19f+.73f*bow,.045f*beat);king.pose.bones[15]={};
        V parcel{0,king.shoulder(0).y-.285f+.038f*beat+.09f*offer,.285f+.032f*beat+.11f*offer};
        V a=king.palm(0,parcel+V{.090f,0,0}),b=king.palm(1,parcel+V{-.090f,0,0});
        king.emit(out);prop(out,25+k,(a+b)*.5f-V{0,.026f,0},scale,king.pose.yaw);
    }
}
#include "parcel_visit.hpp"
inline void incidental(const Scene& s,std::vector<Draw>& out){
    float t=float(s.time);
    if(s.story==Story::Snowman){auto& d=prop(out,14,s.cam.ground(972,538),1.04f,-.20f);
        for(int k=0;k<2;k++){float side=k?1.f:-1.f;V p{side*.24f,.98f,.02f};d.pose.bones[1+k]=attach(p,p,rz(side*.24f*std::sin(.72f*t+k)));}
        float smile=.5f-.5f*std::cos((2*pi/14)*t);
        for(int k=4;k<=10;k++)d.pose.bones[k].offset=joints[14][k]*smile;
        float blink=std::fmod(t+1.4f,5.37f);for(int k=0;k<2;k++){V p{k?.082f:-.082f,1.405f,.198f};Rot r;r.y.y=1-.92f*curve(blink,0,.09f)*(1-curve(blink,.14f,.28f));d.pose.bones[11+k]=attach(p,p,r);}
    }else if(s.story==Story::Lantern){
        auto r=roadWalker(s,5,1,t+12,1.08f);r.emit(out);prop(out,10,r.tip[1],.78f,r.pose.yaw);
    }else if(s.story==Story::Peek){
        // A brief look around the roofline; architectural occlusion is applied
        // from the plate's geometry mask, not a rectangular crop of the figure.
        float f=curve(t,2,3.5f)*(1-curve(t,7.1f,8.4f));
        if(f>0){V pos=s.cam.at(902,488-43*f,10);Rig r(8,pos,.38f,.62f);r.begin({.09f,0,0},{-.09f,0,.03f},.28f,.22f,0,.54f*std::sin(t),.12f,0);
            r.palm(0,r.rest(0));r.palm(1,r.rest(1));r.emit(out,false);}
    }else if(s.story==Story::Gifts){
        struct Stroll{unsigned id;float phase,size;};
        constexpr Stroll walkers[]={{0,2,1.0f},{1,44,1.02f},{5,14,1.01f},{8,51,.95f},{6,22,.95f}};
        for(int i=0;i<5;i++){
            auto path=walkers[i];
            auto extra=roadWalker(s,path.id,i,t+path.phase+(s.seed%19)*.21f,path.size);
            extra.emit(out);
            if(path.id==5)prop(out,10,extra.tip[1],.72f,extra.pose.yaw);
        }
        ParcelVisit(s).draw(out);
    }else if(s.story==Story::Market){
        prop(out,21,s.cam.ground(517,480),1.25f,-.22f);prop(out,21,s.cam.ground(875,476),1.25f,.29f);
    }
}
inline void pond(const Scene& s,std::vector<Draw>& out){
    for(unsigned k=0;k<2;k++){auto p=skate(joints[k],k,s.time+s.seed%29+15,s.seed);
        p.world={p.world.x*.80f-.10f,.038f+p.air,p.world.z*.80f-.19f};
        Draw d;d.model=k;d.pose=p;out.push_back(d);
        d.model=19+k;out.push_back(d);
    }
}
inline void perform(const Scene& s,std::vector<Draw>& out){
    switch(s.story){case Story::Snowballs:snowballs(s,out);break;case Story::Sleigh:case Story::Santa:santa(s,out);break;
    case Story::Nativity:nativity(s,out);break;default:incidental(s,out);break;}
}
}
