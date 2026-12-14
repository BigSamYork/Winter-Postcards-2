#pragma once
#include "../Village/village.hpp"
#include "../Cast/cast.hpp"

namespace winter::sled_hill {
namespace vp=village_pose;
namespace va=village_art;
inline bool active(const Scene& s){return s.story==Story::Sled&&s.plate==26&&!s.crossing;}
inline float beat(float t,float a,float b){return ease((t-a)/(b-a));}
struct Frame {
    V at;float yaw,scale;
    V point(V p)const{return at+ry(yaw)(p*scale);} // across, up, downhill
};
inline Frame route(const Scene& s,int lane,float u){
    // The t8 grooves and Village child already go from upper left to lower
    // right. Use two parallel-to-traffic, separated WORLD snow corridors.
    V a=lane?s.cam.ground(-225,392.35f):s.cam.ground(-165,541);
    V b=lane?s.cam.ground(1500,451):s.cam.ground(905,564);
    return {mix(a,b,u),town::yawTo(b-a),lane?.70f:.86f};
}
constexpr double rearPeriod=10.8,frontPeriod=3*rearPeriod;
constexpr float mount=3.70f,board=5.30f,brakeEnd=9.80f,off=11.85f,tow=15.25f,crest=28.70f;
constexpr float jogStride=.70f,walkStride=.85f,marshalStride=1.07f;
struct Clock {float t;int64_t lap;};
inline Clock clock(double at,double launch,double period){
    double lap=std::floor((at-launch)/period);
    return {float((at-launch)-lap*period),int64_t(lap)};
}
inline Clock frontClock(const Scene& s,double at){
    auto c=clock(at,-2.70+.10*(town::hash(s.seed)%5),frontPeriod);c.t-=3;return c;
}
inline Clock rearClock(const Scene& s,double at){return clock(at,3.8+.10*(town::hash(s.seed^53)%5),rearPeriod);}
inline bool jog(const Scene& s,Clock c){return !((uint32_t(c.lap)+s.seed)&1);}
inline unsigned rider(const Scene& s,Clock c){
    uint32_t key=town::hash(s.seed^0x72696465u),slot=uint32_t(c.lap)+(key&1);
    constexpr unsigned neighbors[]={6,1,0};
    return slot&1?neighbors[((slot>>1)+key/8)%3]:town::Claudia;
}
inline unsigned backRider(const Scene& s,Clock c){
    constexpr unsigned friends[]={va::PineBuyer,va::DriverActor,va::Guest,va::TrailHanger,va::Clerk};
    int i=int(c.lap%5)+int(town::hash(s.seed^0x746f7073u)%5);
    return friends[(i+5)%5];
}
inline Frame front(const Scene& s,float t){
    // The handoff happens beyond even a standing adult's long cast shadow.
    constexpr float backstage=-.315f,runout=.9985f;
    float u;
    if(t<-2)u=backstage+.0525f*sat(t+3)*sat(t+3);
    else if(t<4.6f)u=.0525f+.105f*(t-1);
    else if(t<7){float a=t-4.6f;u=.4305f+a*(.105f+.5f*(.17f-.105f)*a/2.4f);}
    else if(t<brakeEnd){float a=sat((brakeEnd-t)/(brakeEnd-7));u=runout-.238f*a*a;}
    else{
        // Empty sled is hauled stern-first by the aft crosspiece. It never
        // turns, changes lane, or runs downhill while the rider is on foot.
        constexpr float ramp=.90f,span=crest-tow;
        float a=std::clamp(t-tow,0.f,span),b=span-a;
        float haul=a<ramp?.5f*a*a/ramp:b<ramp?span-ramp-.5f*b*b/ramp:a-.5f*ramp;
        u=mix(runout,backstage,haul/(span-ramp));
    }
    return route(s,0,u/runout);
}
inline Frame rear(const Scene& s,float t){
    // Every wrap is behind the side mattes. No stopped rider reverses here.
    float u=sat(t/9.65f);return route(s,1,u*(.82f+.18f*u));
}
constexpr V seat{0,0,-.265f},flank{-.58f,0,-.265f},cleat{-.252f,.098f,-.61f};
constexpr float loadedChord=1.16f;
inline V deck(int k){return {k?-.122f:.124f,.087f,k?.126f:.167f};}
inline V towGlove(unsigned id){
    float h=town::joints[id][2].y*.585f-cleat.y;
    return cleat+V{-.032f,h,-std::sqrt(loadedChord*loadedChord-h*h-.032f*.032f)};
}
inline town::Path walkingPath(const Scene& s,unsigned id,float t){
    auto f=front(s,t);
    V g=towGlove(id),lead{g.x-.20f,0,g.z-.16f};
    float walk=beat(t,off+.12f,tow-.20f),turn=beat(t,off+.01f,off+1.62f);
    return {f.point(mix(flank,lead,walk)),f.yaw-pi*turn};
}
inline float jogHold(float touch){return mix(.33f,.58f,beat(touch,mount-.30f,mount));}
inline V jogSole(const Scene& s,float t,int k){
    float cycle=t/jogStride+.5f*k,phase=cycle-std::floor(cycle),touch=t-phase*jogStride;
    auto strike=[&](float at){
        auto f=front(s,at+.50f*jogHold(at)*jogStride);
        return f.point(flank+V{k?-.117f:.117f,0,0});
    };
    float sw=sat((phase-jogHold(touch))/(1-jogHold(touch)));
    V a=strike(touch),b=strike(touch+jogStride),foot=mix(a,b,ease(sw));
    foot.y+=std::min(.12f,.29f*len(b-a))*std::sin(pi*sw);return foot;
}
inline V lifted(V a,V b,float u,float rise){V p=mix(a,b,u);p.y+=rise*std::sin(pi*u);return p;}
inline town::Rig foreground(const Scene& s,Clock c){
    float t=c.t;auto f=front(s,t);unsigned id=rider(s,c);
    bool running=jog(s,c);
    float aboard=(running?beat(t,mount,board):1.f)*(1-beat(t,brakeEnd,off));
    auto walk=[&](float at){return walkingPath(s,id,at);};
    auto p=walk(t);town::Rig r(id,mix(p.p,f.point(seat),aboard),p.yaw,f.scale);
    V feet[2];
    const town::Style haulGait{walkStride,0.f,.5f,.58f,.048f,.65f,.65f,.055f};
    for(int k=0;k<2;k++){
        V target=f.point(deck(k)),plant;
        if(t>=off){
            feet[k]=r.walkFoot(walk,t,k,haulGait,.102f*f.scale);
            continue;
        }
        if(t>=brakeEnd){
            float q=k?beat(t,brakeEnd,brakeEnd+.96f):beat(t,brakeEnd+.96f,off);
            plant=town::step(walk,t,k,walkStride,.082f*f.scale);
            target=lifted(target,plant,q,.145f*f.scale);
        }else if(running&&t<board){
            // Inside boot boards first; the other keeps jogging alongside
            // the gently moving deck until its own last strike.
            float lift=k?mount+.90f:mount,land=k?board:mount+.69f;
            plant=jogSole(s,std::min(t,lift),k);
            target=lifted(plant,target,beat(t,lift,land),.14f*f.scale);
        }
        feet[k]=r.local(target);
    }
    float jogBeat=running?(1-beat(t,mount,board))*std::sin(2*pi*t/jogStride):0;
    float speed=t>=off?sat(len(walk(t+.04f).p-walk(t-.04f).p)/.065f):0;
    float stride=jogBeat+town::walkBeat(t,walkStride,speed);
    auto& j=town::joints[id];float deep=j[3].y-j[17].y+.087f-.256f;
    r.begin(feet[0],feet[1],mix(.045f,deep,aboard),mix(.065f+.03f*speed,.115f,aboard),.085f*aboard+.035f*stride,
            .18f+.23f*std::cos(.78f*t+.31f*(s.seed%7)),.024f*std::sin(t*.72f),.34f*stride,speed*(1.f-aboard));
    for(int k=0;k<2;k++){
        V riding={k?-.163f:.163f,.53f+.019f*std::sin(t*2.7f+k),k?.025f:.31f};
        V hand=mix(r.walkHand(k,stride),riding,aboard);
        if(t>=brakeEnd&&k)hand=mix(hand,r.local(f.point(towGlove(id))),beat(t,off+.80f,tow-.16f));
        r.palm(k,hand);
    }
    return r;
}
inline town::Path marshalPath(const Scene& s,float t){
    float local=rearClock(s,t).t;
    float walk=beat(local,.25f,3.65f)*(1-beat(local,7.15f,10.64f));
    auto p=s.cam.ground(699+57*walk,405+1.6f*walk);
    return {p,town::yawTo(s.cam.ground(858,431)-p)};
}
inline town::Rig marshal(const Scene& s,float t){
    float local=rearClock(s,t).t;
    auto path=[&](float a){return marshalPath(s,a);};
    auto spot=path(t);town::Rig r(5,spot.p,spot.yaw,.66f);
    float speed=sat(len(path(t+.04f).p-path(t-.04f).p)/.072f);
    float arm=town::walkBeat(t,marshalStride,speed);
    r.begin(r.local(town::step(path,t,0,marshalStride,.091f)),
            r.local(town::step(path,t,1,marshalStride,.091f)),.042f,.047f,.047f*arm,
            -.15f+.49f*beat(local,6.2f,9.4f)*(1-beat(local,10,10.65f)),.022f*std::sin(.81f*t),.30f*arm);
    float give=beat(local,4.35f,5.25f)*(1-beat(local,7.40f,8.45f));
    r.palm(0,mix(r.walkHand(0,arm),r.shoulder(0)+V{.29f,.19f+.047f*std::sin(4.5f*t),.175f},give));
    r.palm(1,r.walkHand(1,arm));return r;
}
inline void cord(std::vector<Draw>& out,V hand,V bow,float slack){
    V sag=mix(hand,bow,.50f)+V{0,-slack,0};
    vp::line(out,va::Cord,hand,sag);vp::line(out,va::Cord,sag,bow);
}
inline void perform(const Scene& s,std::vector<Draw>& out){
    if(!active(s)||s.time<0)return;
    Clock rc=rearClock(s,s.time);Frame b=rear(s,rc.t);
    vp::solid(out,va::Toboggan,b.at,b.yaw-pi*.5f,b.scale);
    auto passenger=vp::seated(backRider(s,rc),b.point(seat),b.yaw,.15f,.087f,
                              .10f+.027f*std::sin(rc.t*1.7f),-.26f,rc.t,-.08f);
    passenger.scale=b.scale;
    for(int k=0;k<2;k++){
        float side=k?-1.f:1.f;
        vp::arm(passenger,k,{side*.162f,.58f,.33f});
        cord(out,vp::grip(passenger,k),b.point({side*.237f,.392f,.66f}),.053f*b.scale);
    }
    passenger.shadow=false;out.push_back(passenger);
    marshal(s,float(s.time)).emit(out);
    Clock c=frontClock(s,s.time);Frame f=front(s,c.t);
    vp::solid(out,va::Toboggan,f.at,f.yaw-pi*.5f,f.scale);
    auto r=foreground(s,c);
    // Bow cord settles onto the cushion on dismount. The other mitten
    // retains the near aft lashing; the empty sled is pulled tail first.
    float stow=beat(c.t,brakeEnd,off);
    V bowEnd=mix(r.tip[0],f.point({.14f,.155f,-.14f}),stow);
    cord(out,bowEnd,f.point({.237f,.392f,.66f}),.049f*f.scale);
    cord(out,r.tip[1],f.point(cleat),mix(.060f,.011f,beat(c.t,off,tow))*f.scale);
    r.emit(out); // Caller dresses the one actual Claudia, not her stand-ins.
}
}
