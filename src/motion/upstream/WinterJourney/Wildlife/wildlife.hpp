#pragma once
#include "../show_types.hpp"
#include "photo_trees.hpp"

namespace winter { namespace fauna {
enum Model : unsigned { Sow, Cub, Hind, Calf, Walker, Snowy, Harnessed, Trace, CrownStar };
inline constexpr Bind rigs[] = {
#include "Build/rigs.inc"
};
struct Lane {float left=0,right=0,y=0,depth=0;};
inline Lane groundLane(int plate) {
    switch(plate){
    case 1:return {54,185,577,1.6f};case 2:return {660,780,582,1.3f};
    case 3:return {601,668,345,1};case 4:return {445,1220,542,9};
    case 6:return {824,1160,550,3.5f};case 8:return {775,891,586,1};
    case 9:return {909,1114,581,1.4f};case 10:return {597,719,588,1};
    case 11:return {383,870,550,4.5f};case 15:return {790,1100,561,3.2f};
    case 16:return {991,1160,520,2};case 18:return {718,854,539,1.5f};
    case 19:return {661,1227,515,6};case 22:return {100,1180,544,9};
    case 23:return {48,1232,494,22};case 24:return {90,1190,512,10};
    case 25:return {404,833,561,4};case 26:return {90,1190,524,11};
    case 28:return {784,1010,561,2};case 29:return {75,1210,489,14};default:return {};
    }
}
inline Lane skyLane(int plate) {
    switch(plate) {
    case 1:return {340,681,21,2};case 2:return {307,748,25,3};
    case 5:return {561,1242,85,12};case 7:return {616,961,23,3};
    case 9:return {863,890,20,1};case 12:return {558,1229,82,9};
    case 14:return {792,1234,83,8};case 15:return {640,926,23,3};
    case 17:return {18,66,21,1};case 18:return {584,785,22,2};
    case 19:return {452,1227,24,3};case 20:return {748,1240,36,4};
    case 21:return {387,1228,24,3};case 22:return {50,1230,76,17};
    case 23:return {34,1246,81,24};case 26:return {30,1250,109,14};default:return {};
    }
}
inline float hash01(uint32_t u) {
    u ^= u>>16;u*=0x7feb352du;u^=u>>15;u*=0x846ca68bu;u^=u>>16;
    return float(u>>8)*(1.f/16777216.f);
}
inline float gate(float t,float a,float b,float c,float d) {
    return ease((t-a)/(b-a))*(1-ease((t-c)/(d-c)));
}
inline double wrap(double x,double d){return x-d*std::floor(x/d);}
struct Score {
    double path;
    float restTime,rest;
};
inline double visitClock(double t,uint32_t seed){return t*(.95+.10*hash01(seed^4908))+.65*hash01(seed^81);}
inline Score score(double t,uint32_t seed) {
    t=visitClock(t,seed);
    constexpr float cycle=30,brake=1.15f,stop=6.8f,resume=17.6f;
    double lap=std::floor(t/cycle);float u=float(wrap(t,cycle));
    double dist=lap*(cycle-resume+stop)+u-rampIntegral(u-stop,brake)+rampIntegral(u-resume,brake);
    return {dist,u,gate(u,stop,stop+brake,resume,resume+brake)};
}
struct Actor {unsigned model;int ordinal;float scale;Lane lane;float cadence=0;};
inline uint32_t personality(uint32_t seed,int k,unsigned salt){
    return seed^((uint32_t(k)+1)*0x9e3779b9u)^salt;
}
inline uint32_t herdSeed(uint32_t seed,const Actor&a){
    return (a.model==Hind||a.model==Calf)?seed^0xfb7ec2a5u:seed;
}
inline Score familyScore(double t,uint32_t seed,const Actor&a){
    if(a.model==Walker)return score(t,seed);
    auto key=personality(herdSeed(seed,a),a.ordinal,0x7711);
    // Each track has its own phase, cruising speed, rest length and braking distance.
    double tempo=.80+.31*hash01(key),cycle=23.+8.*hash01(key^512);
    double beat=t*tempo+cycle*wrap(.29*a.ordinal+.52*hash01(key^415),1.);
    double lap=std::floor(beat/cycle);float u=float(wrap(beat,cycle));
    float stop=6.8f,brake=.80f+.86f*hash01(key^171),rest=6.7f+4.7f*hash01(key^146);
    float go=stop+rest;
    double path=lap*(cycle-rest)+u-rampIntegral(u-stop,brake)+rampIntegral(u-go,brake);
    float cue=u<stop?u:u<go?stop+(u-stop)*10.8f/rest:17.6f+u-go;
    return {1.16*path,cue,gate(u,stop,stop+brake,go,go+brake)};
}
// Integral of a smooth speed dip followed by a longer, shallower recovery.
// The clock stops for `hold`, rejoins its original time with zero velocity
// change, and never runs backwards (essential for fixed planted feet).
inline double passingClock(double t,double start,float hold,float brake,float recovery){
    if(t<=start||t>=start+2*brake+hold+2*recovery)return t;
    float u=float(t-start);
    auto pulse=[&](float x,float width,float ramp){return rampIntegral(x,ramp)-rampIntegral(x-width,ramp);};
    float w=brake+hold;
    return t-pulse(u,w,brake)+(w/recovery)*pulse(u-w-brake,recovery,recovery);
}
inline double shorePause(double t,double start,float hold){
    constexpr float brake=.43f,catchup=1.23f;
    float w=hold+brake,mid=2*catchup;
    if(t<=start||t>=start+2*mid+w+brake)return t;
    float u=float(t-start);
    auto pulse=[](float x,float width,float r){return rampIntegral(x,r)-rampIntegral(x-width,r);};
    // Share the lost distance on either side of the pause: the cub can
    // linger for a second without ever falling a full body length behind.
    return t+.5*w/catchup*(pulse(u,catchup,catchup)+pulse(u-mid-w-brake,catchup,catchup))
        -pulse(u-mid,w,brake);
}
inline float attention(double t,uint32_t seed,int k){
    auto key=personality(seed,k,2739);float per=5.2f+4.5f*hash01(key);
    double x=t+per*hash01(key^117);float u=float(wrap(x,per));
    uint32_t n=uint32_t(int64_t(std::floor(x/per)));
    return (hash01(key^n)>.5f?1.f:-1.f)*(.21f+.21f*hash01(key^n^22))*gate(u,.04f,.79f,1.79f,2.85f);
}
inline Actor actor(const Scene&s,Lane l,unsigned model,int k) {
    if(s.plate==4&&model==Walker&&s.story==Story::Yeti)return {Walker,0,.90f,l,.94f};
    if(s.plate==29&&!s.meadowCourt&&model==Walker&&s.story==Story::Yeti)return {Walker,0,s.crossing?.97f:.84f,l};
    if(s.crossing){
        // Metres in the actual body rig. Distance to the host lens, not a
        // second miniature-stage transform, determines the projected size.
        float size=model==Sow?1.12f:model==Cub?(k==1?.76f:.68f):
                   model==Hind?.98f:model==Calf?(k==1?.80f:.72f):.94f;
        // The tall cabin negative is framed much tighter than its meadow crop.
        // Keep a single near-trail visitor readable without filling the postcard.
        return {model,k,s.plate==2?size*.70f:size,l};
    }
    bool main=(s.story==Story::Bears&&s.plate==23)||(s.story==Story::Deer&&s.plate==4)||
              (s.story==Story::Yeti&&(s.plate==29||s.plate==22));
    float scale=(model==Sow?.81f:model==Cub?(k==1?.50f:.44f):model==Hind?.70f:
                 model==Calf?(k==1?.48f:.41f):.67f);
    if(!main)scale*=.78f;
    float metrePerPixel=len(s.cam.ground(641,l.y)-s.cam.ground(640,l.y));
    float w=l.right-l.left;
    scale=std::min(scale,w*metrePerPixel*(model==Walker?.27f:.14f));
    // On narrow bank cameos limit front-to-back excursions as well as width.
    if(l.depth<6)scale=std::min(scale,metrePerPixel*(l.depth*13+22));
    return {model,k,scale,l};
}
struct Mark {V p;float yaw;};
inline bool nursery(const Scene&s){return s.story==Story::Bears&&s.plate==23;}
inline float tapBeat(float u,int who){
    return who==1?gate(u,8.35f,9.28f,9.84f,10.62f):gate(u,11.50f,12.43f,13.12f,13.98f);
}
inline float caress(float u){return gate(u,16.8f,18.22f,20.14f,21.41f);}
struct ShoreBeat {bool west;int nearCub;float play,rub;};
inline ShoreBeat shoreBeat(double t){
    bool west=wrap(t,60)>=30;float u=float(wrap(t,30));
    return {west,west?2:1,u-(west?6.15f:0),u+(west?9.4f:0)};
}
inline Mark shoreRoute(const Scene&s,int k,double time){
    double t=visitClock(time,s.seed);
    // Independent choices on the free arc, never warp an invitation or rub.
    double pass=std::floor((t-22.3)/30);
    auto key=personality(s.seed,k,0x8753)^uint32_t(int64_t(pass))*0x31472d9bu;
    double start=pass*30+22.35+(k==0?3.60:k==1?7.25:.10)+.35*hash01(key);
    t=shorePause(t,start,.68f+.21f*hash01(key^914));
    double lap=std::floor(t/30);
    auto beat=shoreBeat(t);
    float u=float(wrap(t,30)),stop=6.8f,resume=22.4f,brake=1.15f;
    float d=u-rampIntegral(u-stop,brake)+rampIntegral(u-resume,brake);
    float th=float(wrap(lap,2))*pi+(d-stop-brake*.5f)*(pi/(30-resume+stop));
    float sn=std::sin(th),cs=std::cos(th);
    float social=gate(u,4.8f,7.8f,20.9f,24.2f),turn=gate(u,6.1f,8.18f,20.2f,23.1f);
    float home=gate(beat.rub,14.15f,17.40f,20.54f,23.28f);
    float close=std::max(tapBeat(beat.play,1),tapBeat(beat.play,2));
    // Let the younger cub take the inside mark on the walk back. Follow
    // two separate arcs, not a draw-order exchange or a crossing of bodies.
    // Start *after* departure and complete the pass on the moving back arc.
    float pt=float(wrap(t-23.55,60));
    constexpr float passTime=11.2f,spur=.40f;
    float swap=pt<30?ease(pt/passTime):1-ease((pt-30)/passTime);
    float outsideLane=k==1?swap:1-swap;
    float along=k?mix(.245f-(beat.west?.34f:.25f)*home,1.51f-.21f*social-.21f*close,outsideLane):-1.37f;
    float stagger=k?mix(.016f,.104f,outsideLane):-.095f;
    float flank=k?(k==1?-spur:spur)*std::sin(pi*swap):0;
    V p=s.cam.ground(640,494)+V{(1.72f+flank)*sn+along*cs,0,(.81f+flank)*cs-.88f*along*sn+stagger};
    // Mirror the acting marks, not the animals, on the return circuit.
    // They turn in small planted steps, using the view-facing half-circle.
    float dx=(1.72f+flank)*cs-along*sn,dz=-(.81f+flank)*sn-.88f*along*cs;
    float pp=float(wrap(pt,30))/passTime;
    if(k&&pp<1){
        // Heading is the tangent of this cub's own changing track. Even
        // the one yielding the inside lane must not sideslip around a turn.
        float ds=(pt<30?1.f:-1.f)*6*pp*(1-pp)/passTime;
        float df=(k==1?ds:-ds),da=(1.51f-.245f)*df;
        float dl=(k==1?-spur:spur)*pi*std::cos(pi*swap)*ds;
        dx=dx*(pi/14.4f)+dl*sn+da*cs;
        dz=dz*(pi/14.4f)+dl*cs-.88f*da*sn+.088f*df;
    }
    float yaw=std::atan2(dx,dz);
    float side=wrap(lap,2)<1?1.f:-1.f;
    float face=side*(k==0?1.49f:k==1?1.50f:1.44f);
    if(k==beat.nearCub)face=mix(face,-side*1.48f,home);
    if(k==3-beat.nearCub)face=mix(face,-side*1.50f,turn);
    yaw+=std::remainder(face-yaw,2*pi)*social;
    return {p,yaw};
}
inline constexpr V crownSocket{2.11672f,2.640f,-8.23171f};
inline Mark crownRoute(double time) {
    float t=float(time);V home{1.57f,0,-8.71f};
    float a=ease((t-163.0f)/9.6f),exit=ease((t-178.2f)/8.6f);
    // Approach from beyond the right edge, behind the trunk and away from
    // the elves' WORKING side. Turn while the planted feet can step around.
    V entrance{6.24f,0,-8.97f};V p=mix(mix(entrance,home,a),entrance,exit);
    float yaw=mix(-pi*.5f,.32f,ease((t-170.95f)/2.15f));
    yaw=mix(yaw,1.624f,ease((t-177.50f)/2.25f));
    return {p,yaw};
}
#include "forest_routes.inl"

inline Mark crossingRoute(const Scene& s,const Actor& a,double time){
    unsigned key=personality(s.seed,a.ordinal,0x293f);
    float clock=float(time)-a.ordinal*3.1f;
    float u=(clock+.31f*std::sin(.58f*clock+5*hash01(key)))/31.5f;
    if((a.model==Hind||a.model==Calf||a.model==Walker)&&(s.plate==2||s.plate==4||s.plate==29))
        return forestCrossing(s,a,u);
    float row=s.plate==2?575.f:s.plate==4?530.f:s.plate==23?490.f:s.plate==26?454.f:446.f;
    float lateral=a.ordinal==1?-.30f:a.ordinal==2?.27f:0;
    V center=s.cam.ground(640,row);
    if(s.plate==4){
        // The large photographed spruce blocks the western edge. Enter
        // from the east, round a planted U-turn on the snow, leave east.
        // Winter Postcards 2 (3D): the firs are round, not cards. Each bear pivots far enough east to round the
        // west fir, and bends its way out in front of the east fir (half-width w, half-length l in rig metres).
        auto west=cathedralTree(s.cam,1),east=cathedralTree(s.cam,0);
        float w=bearHalfWidth(a.model)*a.scale,l=bearHalfLength(a.model)*a.scale;
        V pivot=s.cam.ground(700,row);
        float radius=.77f+lateral,edge=s.cam.ground(1670,row-26).x;
        // At the apex the body runs along z, but the head swings out through the turn: keep 15 cm more.
        pivot.x=std::max(pivot.x,west.pose.world.x+firReach(west)+.21f+radius+w);
        float straight=edge-pivot.x,distance=u*(2*straight+pi*radius);
        if(distance<straight)return {{edge-distance,0,center.z-radius},-pi*.5f};
        if(distance>straight+pi*radius){
            float x=pivot.x+distance-straight-pi*radius,lane=center.z+radius;
            float slope=(firBend(east,x+.01f,lane,w,l)-firBend(east,x-.01f,lane,w,l))/.02f;
            return {{x,0,lane+firBend(east,x,lane,w,l)},std::atan2(1.f,slope)};
        }
        float turn=(distance-straight)/radius;
        return {{pivot.x-radius*std::sin(turn),0,center.z-radius*std::cos(turn)},turn-pi*.5f};
    }
    float side=(s.seed&1)?1.f:-1.f;
    float half=s.cam.ground(1700,row-20).x;
    float z=center.z+lateral+.075f*std::sin(2*pi*u+hash01(key)*4);
    // At the cabin, go around the near side of the photographed stump.
    float x=side*half*(2*u-1),dz=.075f*2*pi*std::cos(2*pi*u+hash01(key)*4);
    if(s.plate==2){
        float stump=s.cam.ground(449,589).x,q=(x-stump)/1.15f,hump=.36f*std::exp(-q*q);
        z+=hump;dz-=hump*2*q/1.15f*(2*side*half);
        // Winter Postcards 2 (3D): and in front of the round cabin fir (the lane's own sway fades where it bends).
        auto fir=cabinTree(s.cam);float w=bearHalfWidth(a.model)*a.scale,l=bearHalfLength(a.model)*a.scale;
        float need=firNeed(fir,z,w),span=firSpan(fir,x,l),slope=(firSpan(fir,x+.01f,l)-firSpan(fir,x-.01f,l))/.02f;
        z+=need*span;if(need>0)dz=dz*(1-span)+need*slope*(2*side*half);
    }
    return {{x,0,z},std::atan2(2*side*half,dz)};
}
inline Mark route(const Scene&s,const Actor&a,double t) {
    if(s.story==Story::Yeti&&s.plate==4)return placingRoute(s.cam,t);
    if(s.story==Story::Yeti&&s.plate==29&&!s.meadowCourt)return meadowPlacingRoute(s,a,t);
    if(s.crossing)return crossingRoute(s,a,t);
    if(nursery(s))return shoreRoute(s,a.ordinal,t);
    if(s.story==Story::Elves&&a.model==Walker)return crownRoute(t);
    bool young=a.model==Cub||a.model==Calf;
    auto sc=familyScore(t,s.seed,a);
    auto l=a.lane;float w=l.right-l.left;
    double th=sc.path*(2.*pi/38.4)-1.22+.32*(hash01(s.seed^176)-.5);
    bool family=a.model!=Walker&&w>270;
    th-=a.ordinal*(family?.075:.40);
    // Youngsters brake later than the mother. Modulating distance, not wall
    // time, lets them catch up without walking backwards or drifting apart.
    if(young)th+=.083*std::sin(sc.path*(a.model==Calf?.91:.56)+a.ordinal);
    const float sn=float(std::sin(th)),cs=float(std::cos(th));
    float rx=w*(w>650?.334f:.25f),rz=l.depth;
    float mid=(l.left+l.right)*.5f;
    if(family){
        // Lay out separate sibling corridors. The youngest can overtake in
        // depth but never walks through its mother's body at a hairpin turn.
        bool trio=w>650;
        mid=l.left+w*(trio?(a.ordinal==0?.790f:a.ordinal==1?.452f:.169f):(a.ordinal==0?.735f:.255f));
        rx=w*(trio?(a.ordinal==0?.10f:a.ordinal==1?.087f:.077f):.108f);
    }
    float y=l.y+rz*cs+(a.ordinal==1?-1:a.ordinal==2?1:0)*rz*.48f;
    float x=mid+rx*sn;
    if(s.plate==2&&(a.model==Walker||a.model==Hind||a.model==Calf)){
        mid=680;rx=15;x=mid+rx*sn;
    }
    if(s.plate==29&&a.model==Walker)return forestLoop(s,a,th*.81);
    if(s.plate==29&&(a.model==Hind||a.model==Calf))y-=40.f;
    auto p=s.cam.ground(x,y);
    // A line on the ground remains a line in this projection. A longer
    // tangent probe avoids sub-pixel yaw quantisation at the ellipse ends.
    auto q=s.cam.ground(x+rx*cs*.075f,y-rz*sn*.075f);
    return {p,std::atan2(q.x-p.x,q.z-p.z)};
}
inline float period(const Actor&a){return a.cadence>0?a.cadence:a.model==Walker?1.09f:a.model==Calf?.72f:a.model==Cub?.85f:a.model==Hind?1.10f:1.28f;}
inline float stridePeriod(const Scene&s,const Actor&a){
    return period(a)*(a.model==Walker?1.f:(nursery(s)?.71f:.86f)+.15f*hash01(personality(herdSeed(s.seed,a),a.ordinal,872)));
}
inline float strideOffset(const Scene&s,const Actor&a){
    return a.model==Walker?0.f:hash01(personality(herdSeed(s.seed,a),a.ordinal,671));
}
inline float onset(const Actor&a,int k) {
    if(a.model==Walker)return k*.50f;
    // A lateral-sequence four-beat walk: hind contact just precedes the
    // ipsilateral front. Calves retain the sequence, with a shorter duty cycle.
    constexpr float offset[]={.83f,.33f,0,.5f};return offset[k];
}
inline float duty(const Actor&a){return a.model==Walker?.62f:a.model==Calf?.57f:.66f;}
inline bool forestSoles(const Scene&s){return s.story==Story::Yeti&&(s.plate==2||s.plate==4||s.plate==29);}
struct Step {V sole;float swing,span,yaw;};
inline Step step(const Scene&s,const Actor&a,int k,double t){
    const float per=stridePeriod(s,a),stance=duty(a);
    float phase=float(wrap(t/per+onset(a,k)+strideOffset(s,a),1)),u=sat((phase-stance)/(1-stance));
    double landing=t+(.5*stance-phase)*per;
    V foot=rigs[a.model][5+k*3];foot.y=0;
    auto a0=route(s,a,landing),a1=route(s,a,landing+per);
    auto at=[&](Mark m){return m.p+ry(m.yaw)(foot*a.scale);};
    V x=at(a0),z=at(a1);float travel=len(z-x)/a.scale;
    float lift=std::min(a.model==Walker?.155f:a.model==Calf?.19f:.135f,travel*.37f);
    float arc=std::sin(pi*u);V p=mix(x,z,ease(u));p.y+=a.scale*lift*arc*arc;
    return {p,arc,travel,a0.yaw+ease(u)*std::remainder(a1.yaw-a0.yaw,2*pi)};
}
inline void chain(Pose&p,const Bind& j,int i,V root,V end,V bend,Rot foot) {
    V a=j[i],b=j[i+1],c=j[i+2];float l=len(b-a),r=len(c-b);
    V u=unit(end-root),v=unit(bend-u*dot(bend,u));
    float distance=std::clamp(len(end-root),std::abs(l-r)+.0001f,l+r-.0001f);
    float along=(l*l-r*r+distance*distance)/(2*distance);
    V mid=root+u*along+v*std::sqrt(std::max(0.f,l*l-along*along));
    p.bones[i]=attach(a,root,aim(b-a,mid-root));
    p.bones[i+1]=attach(b,mid,aim(c-b,end-mid));
    p.bones[i+2]=attach(c,end,foot);
}
inline float blink(double t,uint32_t seed,int k){
    float interval=3.2f+1.31f*hash01(seed+k*177);
    float u=float(wrap(t+.5+2.8*hash01(seed^uint32_t(41*k+18)),interval));
    return gate(u,0,.067f,.097f,.181f);
}
inline Draw walk(const Scene&s,const Actor&a) {
    const Bind&j=rigs[a.model];double t=s.time;float beat=float(wrap(t/stridePeriod(s,a)+strideOffset(s,a),1))*2*pi;
    float clock=float(wrap(t,1800)),shift=hash01(s.seed^(a.ordinal+28))*2*pi;
    auto sc=s.crossing?Score{t,-1,0}:nursery(s)?score(t,s.seed):familyScore(t,s.seed,a);auto m=route(s,a,t);
    bool biped=a.model==Walker,bear=a.model==Sow||a.model==Cub,young=a.model==Cub||a.model==Calf;
    Draw d;d.group=Group::Wildlife;d.model=a.model;d.scale=a.scale;
    auto&p=d.pose;p.world=m.p;p.yaw=m.yaw;
    int count=biped?2:4;Step feet[4]{};V soles[4];float energy=0;
    for(int k=0;k<count;k++){
        feet[k]=step(s,a,k,t);soles[k]=ry(-m.yaw)(feet[k].sole-m.p)*(1/a.scale);
        energy=std::max(energy,sat(feet[k].span/.34f));
    }
    float stand=a.model==Sow?gate(sc.restTime,8.6f,10.8f,14.7f,16.6f):0;
    float graze=a.model==Hind?gate(sc.restTime,8.2f,10.0f,15.8f,17.35f):
                a.model==Calf?gate(sc.restTime,9.f,11.6f,14.5f,16.6f)*.65f:0;
    float sniff=bear?gate(sc.restTime,7.3f,8.15f,9.2f,10.5f)+.23f*(1-sc.rest)*(.5f+.5f*std::sin(clock*1.31f+shift)):0;
    ShoreBeat shore{};
    if(!s.crossing&&nursery(s)){
        shore=shoreBeat(visitClock(t,s.seed));
        if(a.model==Sow&&shore.west){
            stand=gate(sc.restTime,12.20f,14.40f,18.70f,20.75f);
            sniff=gate(sc.restTime,10.95f,11.97f,12.55f,13.94f);
        }
        if(a.model==Cub)sniff*=shore.west?0:1-gate(sc.restTime,7.65f,8.31f,14.32f,15.12f);
    }
    float playClock=float(wrap(t+2.42*a.ordinal,10.9));
    float play=a.model==Calf?gate(playClock,1.15f,1.55f,1.85f,2.22f)*(1-sc.rest):0;
    float hop=a.model==Calf?std::sin(pi*sat((playClock-1.52f)/.47f))*(1-sc.rest):0;
    hop=std::max(0.f,hop);p.air=hop*.155f*a.scale;p.world.y+=p.air;
    for(int k=0;k<count;k++)soles[k].y+=hop*(k<2?.085f:.049f);
    float breath=.007f*std::sin(clock*1.50f+shift);
    float ask=0,answer=0;
    if(nursery(s)&&a.model==Cub){ask=tapBeat(shore.play,a.ordinal);answer=tapBeat(shore.play,3-a.ordinal);}
    Rot body=rz(energy*(biped?.043f:.019f)*std::sin(beat)+.008f*std::sin(clock+shift))
             *rx(-1.20f*stand+.024f*energy*std::cos(beat*2)-.098f*play-.165f*ask+.065f*answer);
    V pivot=stand>0?mix(j[0],(j[9]+j[12])*.5f,stand):j[0];
    V root=pivot+V{(biped?.031f:.014f)*energy*std::sin(beat),-.038f+breath+
                    energy*.018f*std::cos(2*beat)+.025f*play,-.145f*stand};
    // Preserve limb lengths and sole locations simultaneously. Lower the
    // whole moving body just far enough for the most extended support limb.
    for(int k=0;k<count;k++){
        if(k<2&&stand>.01f)continue;
        int i=3+3*k;V h=root+body(j[i]-pivot),e=soles[k]+V{0,j[i+2].y,0};
        if(forestSoles(s)){
            Rot sole=ry(feet[k].yaw-m.yaw)*rx(-.14f*feet[k].swing*energy);
            e=soles[k]+sole({0,j[i+2].y,0});
        }
        float reach=(len(j[i+1]-j[i])+len(j[i+2]-j[i+1]))*.998f;
        float dx=h.x-e.x,dz=h.z-e.z;
        root.y-=std::max(0.f,h.y-e.y-std::sqrt(std::max(.0001f,reach*reach-dx*dx-dz*dz)));
    }
    p.bones[0]=attach(pivot,root,body);
    float seek=.105f*std::sin(.79f*clock+shift)+.07f*std::sin(.39f*clock+shift);
    if(!biped)seek+=attention(t,herdSeed(s.seed,a),a.ordinal)*(nursery(s)?1-gate(sc.restTime,5,7.5f,21,24):1.f);
    float neckTilt=biped?.038f:bear?.35f*sniff+.32f*stand:1.90f*graze;
    Rot neckAim=body*ry(seek*(graze>.02f?.18f:.44f));
    float look=seek+.32f*stand*std::sin(clock*1.44f)+.20f*young*std::sin(clock*.61f);
    if(biped){
        auto ahead=route(s,a,t+.48);
        // Lead a turn without reversing the head on a westbound walk; glance
        // occasionally toward the lens in local, not screen, coordinates.
        float lens=std::remainder(std::atan2(-m.p.x,-m.p.z)-m.yaw,2*pi);
        // Avoid the +/-pi sign flip when the actor has its back to the lens.
        // Hold a 3/4 glance over several footfalls, then recover to the path.
        float glance=gate(float(wrap(t+1.05+hash01(s.seed^661u)*.6,9.7)),.45f,1.90f,4.35f,5.95f);
        float cameraTurn=std::clamp(lens,-.78f,.78f)*ease((pi-std::abs(lens))/.65f);
        look=seek*.52f+cameraTurn*(.13f+.87f*glance)+
             .32f*std::clamp(std::remainder(ahead.yaw-m.yaw,2*pi),-.68f,.68f);
        neckAim=body*ry(.32f*look);
    }
    float headTilt=biped?.015f:bear?.45f*sniff+.84f*stand:.85f*graze;
    Rot faceAim=body*ry(look*(1-.62f*graze));
    if(nursery(s)&&a.model==Cub){
        neckTilt+=.080f*answer-.21f*ask;headTilt+=.07f*answer-.25f*ask;
        if(a.ordinal==shore.nearCub){
            float lean=caress(shore.rub)*(.76f+.24f*std::cos((shore.rub-19.2f)*3.1f));
            neckTilt-=.18f*lean;headTilt-=.27f*lean;
        }
        float attend=std::max(std::max(ask,answer),caress(shore.rub));
        faceAim=body*ry(look*(1-.83f*attend));
    }
    headTilt+=.041f*energy*std::cos(beat*2)+graze*.028f*std::sin(clock*3.1f)-.11f*play;
    if(graze>.45f){
        // Solve both pitches together for the actual muzzle. Crouch, scale
        // and breath can change the required angle even in the same hold.
        V base=p.bones[0](j[1]),snout=V{0,-.138f,.373f}*(a.model==Calf?.91f:1.f);
        auto height=[&](float g){return (base+(neckAim*rx(neckTilt*g))(j[2]-j[1])+
                    (faceAim*rx(headTilt*g))(snout)).y;};
        float target=.057f+.008f*std::sin(clock*2.83f);
        if(height(1)<target){float lo=0,hi=1;for(int i=0;i<12;i++){
            float mid=(lo+hi)*.5f;if(height(mid)>target)lo=mid;else hi=mid;
        }neckTilt*=lo;headTilt*=lo;}
    }
    Rot neck=neckAim*rx(neckTilt),head=faceAim*rx(headTilt);
    p.bones[1]=attach(j[1],p.bones[0](j[1]),neck);
    p.bones[2]=attach(j[2],p.bones[1](j[2]),head);
    auto lid=p.bones[2];lid.offset=lid.offset+head({0,-.038f*blink(t,s.seed,a.ordinal),0});p.bones[15]=lid;
    Rot tuft=ry(.17f*std::sin(clock*2.1f+shift));
    if(bear){
        // Short real tails do not sweep like dogs': lift at the root, flick
        // laterally and tuck back. Each animal starts and settles separately.
        float u=float(wrap(t+hash01(s.seed^1787)*1.04+a.ordinal*1.14,4.93+.43*a.ordinal));
        float flick=gate(u,.06f,.41f,2.15f,2.66f);
        float w=u*(7.5f+a.ordinal*.71f);
        tuft=rx(-.09f+flick*(.45f+.49f*std::sin(w)))*ry(flick*.59f*std::sin(w+.55f));
    }
    p.bones[16]=attach(j[16],p.bones[0](j[16]),body*tuft);
    for(int k=0;k<count;k++){
        int i=3+3*k;float f=feet[k].swing;
        V h=p.bones[0](j[i]);Rot paw=rx(-.14f*f*energy);
        if(!biped||forestSoles(s))paw=ry(feet[k].yaw-m.yaw)*paw;
        V e=soles[k]+paw({0,j[i+2].y,0});
        if(k<2&&stand>0){
            V tuck=p.bones[0](j[i]+V{(k?-.035f:.035f),-.48f,.021f})+V{0,-.08f,.12f};
            e=mix(e,tuck,stand);paw=rx(.63f*stand);
            float reach=(len(j[i+1]-j[i])+len(j[i+2]-j[i+1]))*.997f;
            if(len(e-h)>reach)e=h+unit(e-h)*reach;
        }
        V pole{0,0,biped||k>=2?1.f:-1.f};chain(p,j,i,h,e,pole,paw);
    }
    if(biped)for(int k=0;k<2;k++){
        int i=9+3*k;float side=k?-1.f:1.f;
        V h=p.bones[0](j[i]);float swing=.21f*energy*std::cos(beat+k*pi);
        V e=p.bones[0](j[i+2])+V{side*.023f,.018f*energy,swing};
        chain(p,j,i,h,e,{side*.3f,-.1f,-1},body*rx(-swing*.9f));
    }
    return d;
}

inline V site(const Draw&d,int bone,V bind){
    return d.pose.world+ry(d.pose.yaw)(d.pose.bones[bone](bind)*d.scale);
}
inline V localSite(const Draw&d,V point){return ry(-d.pose.yaw)(point-d.pose.world)*(1/d.scale);}
inline int nearFore(const Draw&d){return std::sin(d.pose.yaw)>0?1:0;}
inline V cubChin(const Draw&d){return rigs[Cub][2]+V{nearFore(d)?-.059f:.059f,-.046f,.268f};}
inline V cubToe(int k){V v=rigs[Cub][5+k*3];v.y=.054f*.80f;v.z+=.216f*.80f;return v;}
inline V cubBrow(float u){
    // Along the dorsal curve of the forehead, toward the bridge, then back.
    float stroke=gate(u,18.25f,19.18f,19.35f,20.10f);
    return rigs[Cub][18]+V{0,-.022f*stroke,.070f*stroke};
}
inline void familyAct(const Scene&s,Draw&sow,Draw&one,Draw&two){
    auto beat=shoreBeat(visitClock(s.time,s.seed));
    for(int k=1;k<=2;k++){
        float f=tapBeat(beat.play,k);if(f<=0)continue;
        Draw &d=k==1?one:two,&friendCub=k==1?two:one;
        int side=nearFore(d),i=3+side*3;auto &p=d.pose;const auto&j=rigs[Cub];
        V old=p.bones[i+2].r({0,0,1});
        Rot paw=ry((1-f)*std::atan2(old.x,old.z))*rx(-.37f*f);V toe=cubToe(side);
        V h=p.bones[0](j[i]),goal=localSite(d,site(friendCub,2,cubChin(friendCub)))-paw(toe-j[i+2]);
        V end=mix(p.bones[i+2](j[i+2]),goal,f);
        float reach=(len(j[i+1]-j[i])+len(j[i+2]-j[i+1]))*.997f;
        if(len(end-h)>reach)end=h+unit(end-h)*reach;
        chain(p,j,i,h,end,{side?-.25f:.25f,-.4f,-1},paw);
    }
    float f=caress(beat.rub);if(f<=0)return;
    // Two rigid links, not a translating snout. The upper solution keeps
    // the poll above the brow and the dark nose visible against white hair.
    const auto&j=rigs[Sow];auto&p=sow.pose;V b=p.bones[0](j[1]);
    V tgt=localSite(sow,site(beat.nearCub==1?one:two,2,cubBrow(beat.rub)));
    V axis=unit(tgt-b),up=unit(V{0,1,0}-axis*axis.y);
    float l=len(j[2]-j[1]),r=len(j[17]-j[2]),d=std::clamp(len(tgt-b),std::abs(l-r)+.001f,l+r-.001f);
    float z=(l*l-r*r+d*d)/(2*d);V poll=b+axis*z+up*std::sqrt(std::max(0.f,l*l-z*z));
    auto follow=[&](Rot old,V src,V desired){
        V start=unit(old(src));return aim(start,unit(mix(start,unit(desired),f)))*old;
    };
    Rot neck=follow(p.bones[1].r,j[2]-j[1],poll-b),head=follow(p.bones[2].r,j[17]-j[2],tgt-poll);
    p.bones[1]=attach(j[1],b,neck);p.bones[2]=attach(j[2],p.bones[1](j[2]),head);
    p.bones[15]=p.bones[2];p.bones[15].offset=p.bones[15].offset+head({0,-.038f*blink(s.time,s.seed,0),0});
}

#include "meadow.inl"

inline constexpr V palmGrip{.542f,.799f,.085f},stemGrip{0,.057f,0};
#include "forest_stars.inl"
inline void topper(const Scene&s,std::vector<Draw>&out){
    if(s.story!=Story::Elves||s.plate!=22||s.time<163.)return;
    float t=float(s.time);
    Draw star;star.group=Group::Wildlife;star.model=CrownStar;star.pose.world=crownSocket;
    star.shadow=false;
    if(t>=186.8f){out.push_back(star);return;}
    Actor a{Walker,0,1.22f,{}};Draw d=walk(s,a);auto&p=d.pose;const auto&j=rigs[Walker];
    float raise=ease((t-172.90f)/2.90f),seat=ease((t-175.80f)/.85f);
    float release=ease((t-176.85f)/1.32f);
    V shoulder=p.bones[0](j[9]),wrist=j[11];Rot basePalm=p.bones[11].r;
    Rot palm=basePalm*rx(-mix(.85f,2.15f,raise)*(1-release));
    V carry=shoulder+V{.135f,-.334f,.370f};V hold=carry+palm(palmGrip-wrist);
    V target=crownSocket+V{0,(1-seat)*.068f,0}+stemGrip;
    V local=ry(-p.yaw)(target-p.world)*(1/d.scale);
    V reached=mix(hold,local,raise)-palm(palmGrip-wrist);
    V end=mix(reached,p.bones[11](wrist),release);
    chain(p,j,9,shoulder,end,{.63f,-.19f,.87f},palm);
    // Look at the socket, not the camera, during the lift and the small
    // seating motion. Keep the eyelid offset inside the final head frame.
    float watch=gate(t,171.8f,173.9f,177.35f,178.65f);
    if(watch>0){
        V eye=p.bones[2](j[2]);V to=local-eye;
        float yaw=std::clamp(std::atan2(to.x,to.z),-.88f,.88f);
        float pitch=-std::clamp(std::atan2(to.y,std::hypot(to.x,to.z)),-.32f,.62f);
        V forward=p.bones[2].r({0,0,1});float old=std::atan2(forward.x,forward.z);
        Rot face=ry(old+std::remainder(yaw-old,2*pi)*watch)*rx(mix(-std::asin(std::clamp(forward.y,-1.f,1.f)),pitch,watch));
        p.bones[2]=attach(j[2],eye,face);p.bones[15]=p.bones[2];
        p.bones[15].offset=p.bones[15].offset+face({0,-.038f*blink(s.time,s.seed,0),0});
    }
    if(t<176.65f){
        Rot tilt=ry(-.49f*(1-raise))*rz(-.26f*(1-raise));star.pose.bones[0].r=tilt;
        V hand=p.world+ry(p.yaw)(p.bones[11](palmGrip)*d.scale);
        star.pose.world=hand-tilt(stemGrip);
    }
    out.push_back(d);out.push_back(star);
}

inline void flight(const Scene&s,std::vector<Draw>&out) {
    V anchor=flightAnchor(s);const auto&j=rigs[Harnessed];
    V hitch[2]={anchor+V{.74f,.10f,-.28f},anchor+V{.74f,.10f,.28f}};
    for(int k=0;k<6;k++){
        int rank=k/2;float side=k%2?1.f:-1.f;
        float wing=float(wrap(s.time*1.13+rank*.216+k*.123,1))*2*pi;
        Draw d;d.group=Group::Wildlife;d.model=Harnessed;d.scale=.66f;d.shadow=false;
        auto&p=d.pose;
        p.world=anchor+V{2.04f+rank*1.90f+side*.20f,.11f*rank-.56f+
                          .067f*std::sin(wing),side*.58f};
        p.yaw=pi*.5f+side*.045f;
        Rot body=rx(-.095f+.060f*std::sin(wing));p.bones[0]=attach(j[0],j[0],body);
        Rot n=body*rx(-.065f);p.bones[1]=attach(j[1],p.bones[0](j[1]),n);
        Rot head=n*ry(.04f*std::sin(wing));p.bones[2]=attach(j[2],p.bones[1](j[2]),head);
        p.bones[15]=p.bones[2];p.bones[16]=p.bones[0];
        for(int a=0;a<4;a++){
            int i=3+a*3;bool fore=a<2;
            float ph=wing+(a%2)*.74f+(fore?0.f:2.63f);
            V root=p.bones[0](j[i]),to=root+V{0,-.60f+.18f*std::cos(ph),.32f*std::sin(ph)};
            chain(p,j,i,root,to,{0,0,fore?-1.f:1.f},rx(.39f+.43f*std::cos(ph)));
        }
        out.push_back(d);
        V collar=p.world+ry(p.yaw)(p.bones[0]({-side*.221f,1.13f,.48f})*d.scale);
        V from=hitch[k%2],diff=collar-from;hitch[k%2]=collar;
        Draw trace;trace.group=Group::Wildlife;trace.model=Trace;trace.shadow=false;
        trace.scale=len(diff);trace.pose.world=from;
        trace.pose.bones[0].r=aim({0,0,1},unit(diff));
        out.push_back(trace);
    }
}
inline constexpr float townOrbitStart=5.4f,townOrbitPeriod=14.4f,townFlightSeconds=24.f;
struct WingCycle {float lift,beats;};
inline WingCycle wingCycle(double t){
    float u=float(wrap(t,5.7));
    if(u<3.15f)return {ease(u/3.15f)-.5f,ease(u/.38f)*ease((3.15f-u)/.48f)};
    return {.5f-ease((u-3.15f)/2.55f),0};
}
struct OwlArc{V p;float yaw,bank;WingCycle wing;};
inline OwlArc owlArc(const Scene& s){
    auto l=skyLane(s.plate);float w=l.right-l.left,t=float(s.time);
    bool town=s.crossing&&s.plate==21;
    float home=l.y,phase=hash01(s.seed^934),size=std::min(.65f,l.depth*.025f);
    if(s.crossing&&!town){
        float side=(s.seed&1)?1.f:-1.f;
        auto wing=wingCycle(s.time);
        float depth=24-size*wing.lift;
        V p=s.cam.at(640+side*(2*t/16-1)*760,home,depth);
        p.y=s.cam.at(640,home,24).y+wing.lift*std::clamp(l.depth*.039f,.095f,.46f);
        return {p,side*pi*.5f,.035f*std::sin(t*.49f+phase),wing};
    }
    float period=town?townOrbitPeriod:25.f+2.f*phase;
    float local=town?t-townOrbitStart:float(wrap(s.time+period*phase,period));
    float rad=town?3.65f+.35f*phase:w*.40f*26/s.cam.focal;
    float mid=town?27.f:26.f;
    float cx=s.cam.at(town?856.f+40*phase:(l.right+l.left)*.5f,0,mid).x;
    float u=std::clamp(local/period,0.f,1.f),a=u*(2*pi),farDepth=mid+rad;
    V p{cx+rad*std::sin(a),0,-(mid+rad*std::cos(a))};
    float lift=-.5f*std::cos(a);
    WingCycle wing{lift,ease(u/.038f)*ease((.5f-u)/.043f)};
    float speed=rad*2*pi/period;
    if(town&&(local<0||local>period)){
        float dt=local<0?local:local-period,span=local<0?townOrbitStart:townFlightSeconds-townOrbitStart-period;
        float sign=dt<0?-1.f:1.f,edge=s.cam.at(dt<0?-145.f:1425.f,0,farDepth).x;
        float f=std::abs(dt)/span;
        p.x=cx+speed*dt+(edge-cx-sign*speed*span)*f*f*f;
        wing=wingCycle(dt);
    }
    p.y=s.cam.at(640,town?59.f:home,mid).y+wing.lift*(town?.42f:std::clamp(l.depth*.045f,.14f,.54f));
    float heading=local,bank=.23f;
    if(town){
        // Anticipate curvature by half a wingbeat; meet the tangents without
        // snapping from a straight neck to a fully banked body in one frame.
        heading=rampIntegral(local+.45f,.9f)-rampIntegral(local-period+.45f,.9f);
        bank=.31f*ease((local+.75f)/1.50f)*ease((period+.75f-local)/1.50f);
    }
    return {p,pi*.5f-heading*(2*pi/period),bank,wing};
}
inline V townOwlPoint(Scene s,float t){s.time=t;return owlArc(s).p;}
inline void bird(const Scene&s,std::vector<Draw>&out){
    auto l=skyLane(s.plate);if(l.right-l.left<60)return;
    auto arc=owlArc(s);auto wing=arc.wing;
    Draw d;d.group=Group::Wildlife;d.model=Snowy;d.shadow=false;
    d.scale=s.plate==21?.79f:l.y<30?.36f:l.right-l.left<200?.44f:.79f;
    auto&p=d.pose;p.world=arc.p;p.yaw=arc.yaw;
    float t=float(wrap(s.time,1000)),flap=std::sin(2*pi*2.18f*t+.8f);
    float glide=1-wing.beats;
    auto&j=rigs[Snowy];Rot bank=rz(arc.bank)*rx(-.065f*wing.lift);
    p.bones[0]=attach({}, {}, bank);p.bones[2]=attach(j[2],bank(j[2]),bank*ry(.07f*std::sin(.46f*t)));
    for(int k=0;k<2;k++){int i=3+k*3;float side=k?-1.f:1.f;
        Rot hum=bank*rz(side*(.14f+(1-glide)*.73f*flap));
        Rot feathers=hum*rz(side*(-.14f+(1-glide)*.46f*std::sin(2*pi*2.18f*t-.27f)));
        p.bones[i]=attach(j[i],bank(j[i]),hum);
        p.bones[i+1]=attach(j[i+1],p.bones[i](j[i+1]),feathers);p.bones[i+2]=p.bones[i+1];
    }
    out.push_back(d);
}
} // namespace fauna

// Opt-in, keyed by the caller for a whole workshop visit (not a new Story).
inline void yetiTopper(const Scene&s,std::vector<Draw>&out){fauna::topper(s,out);}
// Separate from the guest lifetime: after the walker leaves, both stars
// remain part of this postcard until the director cuts to a different one.
inline void forestStars(const Scene&s,std::vector<Draw>&out){
    if(s.story!=Story::Yeti||s.time<0||(s.plate!=4&&(s.plate!=29||s.meadowCourt)))return;
    if(s.time>=fauna::forestSeated[1]){
        for(int k=0;k<2;k++)out.push_back(fauna::forestStar(s,k));
    }else{
        auto d=fauna::walk(s,fauna::actor(s,fauna::groundLane(s.plate),fauna::Walker,0));
        fauna::placeStars(s,d,&out);
    }
}
inline void cathedralStars(const Scene&s,std::vector<Draw>&out){if(s.plate==4)forestStars(s,out);}

inline void wildlife(const Scene&s,std::vector<Draw>&out) {
    using namespace fauna;
    if(s.story==Story::Sleigh){flight(s,out);return;}
    if(s.story==Story::Owl){bird(s,out);return;}
    if(s.story!=Story::Bears&&s.story!=Story::Deer&&s.story!=Story::Yeti)return;
    auto l=groundLane(s.plate);if(l.right<=l.left)return;
    if(!s.crossing&&meadow(s)){meadowFamily(s,l,out);return;}
    bool bears=s.story==Story::Bears,solo=s.story==Story::Yeti;
    int family=solo?1:l.right-l.left>650?3:l.right-l.left>270?2:1;
    for(int k=0;k<family;k++){
        unsigned model=solo?Walker:bears?(k?Cub:Sow):(k?Calf:Hind);
        Draw d=walk(s,actor(s,l,model,k));
        if(solo&&(s.plate==4||(s.plate==29&&!s.meadowCourt)))placeStars(s,d,nullptr);
        out.push_back(d);
    }
    if(!s.crossing&&nursery(s)&&family==3){size_t n=out.size();familyAct(s,out[n-3],out[n-2],out[n-1]);}
}
} // namespace winter
