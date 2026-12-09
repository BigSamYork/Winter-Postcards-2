#pragma once
#include "../RibbonRink/skating.hpp"
#include "../WinterJourney/Cast/walk_style.hpp"

namespace workshop {
using namespace rink;
using rink::pi;
#include "Build/show_clock.inc"
constexpr float height=2.64f,radius=1.04f,rung=.222f,cycle=WORKSHOP_CYCLE;
inline const float length=std::hypot(height,radius);
constexpr bool stagedWorkshop=true;
constexpr V tree{2.11672f,0,-8.23171f};
constexpr V hooks[]{
#include "Build/anchors.inc"
};
constexpr float schedule[]={1,7,13,19,33,42,51,1.46f,7.46f,13.46f,19.46f,98,107,116,139};
constexpr float visits[]{
#include "Build/visits.inc"
};
struct Station {int visit;V glass,first,last;};
constexpr Station stations[]{
#include "Build/stations.inc"
};
struct Pause {float stop,seconds;};
constexpr Pause pauses[]{
#include "Build/pauses.inc"
};
struct Festoon {int who,order;float start;V first,last;};
constexpr Festoon festoons[]{
#include "Build/festoons.inc"
};
constexpr float beforeStop(float t){float c=t;for(auto p:pauses)if(t>p.stop)c+=p.seconds;return c;}
constexpr float visitStart(int v){return beforeStop(visits[v]);}
constexpr float showTime(float blocking){
    float clock=blocking;
    for(auto p:pauses)if(blocking>=p.stop)clock+=p.seconds;
    return clock;
}
static_assert(showTime(188.f)==cycle && showTime(176.65f)==float(WORKSHOP_BLINK),
              "Regenerate the timing bindings and shaders together");
constexpr float blockingTime(float clock){
    float t=clock;
    float added=0;
    for(auto p:pauses){float start=p.stop+added;if(clock<start)break;
        if(clock<start+p.seconds)return p.stop;
        added+=p.seconds;t-=p.seconds;}
    return t;
}
inline int visitStation(float clock,int who){
    for(int i=who*7;i<who*7+7;i++){float d=clock-visitStart(stations[i].visit);if(d>=0&&d<6)return i;}
    return -1;
}
inline int worker(int i){return i<7?0:1;}
inline float fade(float t,float a,float b){return ease((t-a)/(b-a));}
inline V facing(float yaw){return {std::sin(yaw),0,std::cos(yaw)};}
inline float bearing(V d){return std::atan2(d.x,d.z);}
inline float blendAngle(float a,float b,float f){return a+std::remainder(b-a,2*pi)*f;}
struct Ladder {
    Frame pose;V radial,across;
    V at(float h,float side=0,float outward=0)const{return pose({side,h,outward});}
};
inline Ladder ladder(float t){
    float travel=fade(t,74,85),strike=fade(t,164,168);
    float lift=fade(t,70,74)*(1-fade(t,85,89))+strike;
    float angle=mix(-1.48f,.43f,travel);V r=facing(angle),w{r.z,0,-r.x};
    float lean=mix(std::atan2(radius,height),.066f,lift);
    V up=r*(-std::sin(lean))+V{0,std::cos(lean),0};
    return {{{w,up,cross(w,up)},r*radius+V{2.75f*fade(t,168,179),.113f*lift,.045f*fade(t,168,179)}},r,w};
}
inline float climbing(float t,int who){
    if(who==0)return 2*fade(t,28,32.7f)+2*fade(t,38.4f,41.7f)+fade(t,47.2f,50.4f)-5*fade(t,56.5f,65.3f);
#ifdef WINTER_JOURNEY
    return 2*fade(t,92,97.6f)+2*fade(t,103.2f,106.7f)+fade(t,112.2f,115.6f)-5*fade(t,121,132);
#else
    return 2*fade(t,92,97.6f)+2*fade(t,103.2f,106.7f)+fade(t,112.2f,115.6f)-3*fade(t,121,125.3f)
          +7*fade(t,130.7f,138.6f)-9*fade(t,144.5f,157.2f);
#endif
}
#ifdef WINTER_JOURNEY
constexpr float dismount=132.8f;constexpr int elfJobs=14;
#else
constexpr float dismount=158.f;constexpr int elfJobs=15;
#endif
inline bool onLadder(float t,int who){return who==0?(t>=27&&t<=66):(t>=91&&t<=dismount);}
struct Mark {V p;float angle;};
inline Mark blendMark(Mark a,Mark b,float f){return {mix(a.p,b.p,f),blendAngle(a.angle,b.angle,f)};}
inline Mark layout(float t,int who){
    Ladder l=ladder(t);int s=who?1:-1;float section=who?-1.f:1.f;
    auto low=[&](int i){
        V offset{s*.246f,0,.16f};
        if(stagedWorkshop&&!who&&!i)offset={-.13f,0,.33f};
        if(!who&&i==3)offset={-.185f,0,.12f};
        V p=hooks[who*7+i]+offset;p.y=0;return Mark{p,bearing(offset*(-1))};
    };
    Mark m=low(0);for(int i=1;i<=3;i++)m=blendMark(m,low(i),fade(t,schedule[who*7+i]-1.8f,schedule[who*7+i]-.15f));
    V r=l.radial,w=l.across,b=r*radius;
    Mark climb{b+r*(stagedWorkshop?.265f:.13f),bearing(r*(-1))};
    V rail=l.at(.77f);rail.y=0;
    Mark team{rail+w*(section*(stagedWorkshop?.438f:.294f))+r*(stagedWorkshop?.15f:.118f),bearing(w*(-section*.78f)-r*.61f)};
    Mark brace{rail+w*(section*(stagedWorkshop?.438f:.293f))+r*(stagedWorkshop?.15f:.13f),bearing(w*(-section*.78f)-r*.62f)};
#ifndef WINTER_JOURNEY
    if(!who){
        float pass=fade(t,122,125)*(1-fade(t,130.7f,133.7f));
        brace.p=brace.p+(r*.212f+w*.061f)*pass;
        brace.angle=blendAngle(brace.angle,bearing(w*(-.62f)-r*.82f),pass);
    }
#endif
    // Approach around the front of the lower boughs, not through the trunk.
    if(who){
        Mark front{{-.54f,0,1.09f},bearing(r)};
        Mark outside{b+r*.64f+w*.51f,bearing(w*(-1))},rear{b+r*.64f-w*.50f,bearing(w*(-1))};
        m=blendMark(m,front,fade(t,23.8f,26.f));
        m=blendMark(m,outside,fade(t,26.f,28.4f));
        m=blendMark(m,rear,fade(t,28.4f,30.9f));
        m=blendMark(m,brace,fade(t,30.9f,32.6f));
    }else{
        Mark aisle{b+r*.36f+w*.55f,bearing(w*(-1))};
        m=blendMark(m,aisle,fade(t,23.8f,25.7f));
        m=blendMark(m,climb,fade(t,25.7f,27.f));
    }
    m=blendMark(m,team,fade(t,66,69.f));
    m=blendMark(m,who?climb:brace,fade(t,89,91));
#ifdef WINTER_JOURNEY
    Mark aside{rail+w*(section*.46f)+r*.35f,bearing(r*(-1))};
    m=blendMark(m,aside,fade(t,133,137));
#endif
    m=blendMark(m,team,fade(t,158.2f,162.5f));
    if(!stagedWorkshop)return m;
    // At ground level go around the foot of the ladder, not diagonally
    // through the little bay bounded by the two rails.
    float lateral=std::abs(dot(m.p-b,w)),front=dot(m.p-b,r);
    float width=1-fade(lateral,.25f,.435f);
    float pad=t<24.f?0:width*std::max(0.f,.32f-front);
    m.p=m.p+r*pad;
    return m;
}
inline V flatSole(float t,int who,int foot){
    auto m=layout(t,who);return m.p+ry(m.angle)({foot?-.068f:.068f,0,0});
}
inline V groundStep(float t,int who,int foot){
    constexpr float period=.70f,stance=.57f;
    float phase=t/period+foot*.5f+who*.29f;phase-=std::floor(phase);
    float at=t+(.5f*stance-phase)*period;
    V a=flatSole(at,who,foot),b=flatSole(at+period,who,foot);
    float f=sat((phase-stance)/(1-stance));V p=stagedWorkshop?flatSole(at+period*ease(f),who,foot):mix(a,b,ease(f));
    p.y=std::min(.085f,.36f*len(b-a))*std::sin(pi*f);return p;
}
struct Elf {Pose pose;std::array<V,2> hands{},feet{},desired{},pouch{};int active=-1,hand=0;float reachError=0;};
inline int sewing(float clock,int who){
    for(int i=9*who;i<9*who+9;i++){float d=clock-festoons[i].start;if(d>=0&&d<4.48f)return i;}
    return -1;
}
inline V sewPoint(const Festoon& f,float clock){
    float u=fade(clock-f.start,1.35f,3.43f);V p=mix(f.first,f.last,u);
    if(f.order<6){V n=unit(V{p.x,0,p.z});p=p+n*(.052f*std::sin(pi*u));}
    return p;
}
inline Mark sewingMark(float clock,int who){
    Mark normal=layout(24.f,who),m=normal;
    for(int i=who*9;i<who*9+6;i++){
        auto& f=festoons[i];V p=sewPoint(f,clock);V radial=unit(V{p.x,0,p.z});
        V base=p+radial*(f.order>=4?.075f:.13f);
        base.x+=(who?1.f:-1.f)*.10f;base.z+=.17f;base.y=0;
        Mark at{base,bearing(V{p.x-base.x,0,p.z-base.z})};
        m=blendMark(m,at,fade(clock,f.start-(i%9==0?1.95f:.91f),f.start+.13f));
    }
    return blendMark(m,normal,fade(clock,beforeStop(24)+29.f,beforeStop(24)+31.f));
}
inline Mark floorMark(float clock,int who){
    return clock>=beforeStop(24)&&clock<showTime(24)?sewingMark(clock,who):layout(blockingTime(clock),who);
}
inline V floorStep(float clock,int who,int foot,const postcard_walk::Style& gait){
    auto step=gait.step(clock,foot);
    auto sole=[&](float c){auto m=floorMark(c,who);return m.p+ry(m.angle)({foot?-.068f:.068f,0,0});};
    V p=sole(step.mark+gait.period*ease(step.swing));
    p.y=std::min(gait.lift,.30f*len(sole(step.mark+gait.period)-sole(step.mark)))*std::sin(pi*step.swing);
    return p;
}
inline float workLevel(float clock,float t,int who){
    float age=clock-festoons[who*9+6].start;
    return climbing(t,who)+fade(age,4.53f,6.12f)+fade(age,10.85f,12.46f)-2*fade(age,17.16f,20.44f);
}
inline V transferGrip(const Ladder& l){return l.at(1.14f,.132f,.174f);}
inline int starHand(int who){return who?1:0;}
inline Elf elf(const Bind& j,float t,int who,V exchangePoint,int station=-1,float beat=0,float clock=-1,uint32_t seed=0){
    Elf e;auto m=layout(t,who);Ladder l=ladder(t);
    bool high=onLadder(t,who);float level=workLevel(clock,t,who);
    int stitching=sewing(clock,who);bool floorRun=clock>=beforeStop(24)&&clock<showTime(24);
    if(floorRun)m=sewingMark(clock,who);
    // Rungs, brace marks, and the coordinated four-hand ladder carry are a
    // different choreography. Use the independent show clock only on the free floor.
    bool freeFloor=clock>=0&&t<(who?32.8f:27.f);
    auto gait=postcard_walk::style(postcard_walk::Kind::Elf,who+43,seed);
    float swinging=0;
    if(freeFloor){
        float speed=sat(len(floorMark(clock+.05f,who).p-floorMark(clock-.05f,who).p)/.075f);
        swinging=gait.arm*gait.beat(clock,speed);
    }
    V foot[2];float outside=stagedWorkshop?.32f:.115f;
    if(high){
        for(int k=0;k<2;k++){
            float n=std::floor(level),f=sat(2*(level-n)-k);
            float u=n+ease(f);V p=l.at(rung*u,k?.062f:-.062f);
            // The ball of the boot bears on the upper surface of the rung.
            // The moving boot swings towards the climber until its toe clears it.
            p=p+l.radial*(mix(outside,stagedWorkshop?.054f:0.f,ease(u))+(stagedWorkshop?.127f:.043f)*std::sin(pi*f));
            if(stagedWorkshop)p.y+=.015f*ease(u);
            foot[k]=p;
        }
        m.p=(foot[0]+foot[1])*.5f+l.radial*(.074f*ease(level));
        m.angle=bearing(l.radial*(-1));m.p.y=0;
    }else for(int k=0;k<2;k++){
        foot[k]=freeFloor?floorStep(clock,who,k,gait):groundStep(t,who,k);
    }
    auto local=[&](V p){return ry(-m.angle)(p-m.p);};
    auto global=[&](V p){return m.p+ry(m.angle)(p);};
    float breath=.007f*std::sin(t*1.82f+who);
    int working=-1;
    for(int i=0;i<elfJobs;i++)if(worker(i)==who&&t>=schedule[i]&&t<schedule[i]+4.45f)working=i;
    float crouch=0,reach=0;V target{};float dt=0;
    if(stitching>=0){
        const auto& f=festoons[stitching];dt=clock-f.start;working=17+stitching;
        target=sewPoint(f,clock);reach=fade(dt,.36f,1.11f)*(1-fade(dt,3.81f,4.46f));
        crouch=std::clamp((1.04f-target.y)*.86f,0.f,.38f)*reach;
    }else if(station>=0){
        working=station;dt=0;
        const auto& spot=stations[station];
        bool glass=station%7>=2&&beat<2.30f;
        target=glass?spot.glass:mix(spot.first,spot.last,fade(beat,3.55f,4.72f));
        reach=glass?fade(beat,.45f,1.33f)*(1-fade(beat,1.69f,2.25f)):
                    fade(beat,2.48f,3.33f)*(1-fade(beat,5.09f,5.87f));
        crouch=std::max(0.f,.93f-target.y)*.61f*reach;
    }else if(working>=0){
        dt=t-schedule[working];target=hooks[working];
        reach=fade(dt,.63f,2.47f)*(1-fade(dt,3.18f,4.42f));
        crouch=std::max(0.f,.93f-target.y)*.61f*reach;
    }
    float carry=fade(t,67.5f,69.7f)*(1-fade(t,89.3f,90.9f))+fade(t,161.2f,163.7f);
    float brace=(who?fade(t,31.2f,32.8f)*(1-fade(t,66,69)):fade(t,88.9f,91.6f)*(1-fade(t,dismount,dismount+3)));
    float fs=(foot[0].y+foot[1].y)*(freeFloor?.12f:.5f);
    float support=std::max(carry,brace);
    float lean=.045f+.18f*reach+.43f*ease(level)+.10f*support+.27f*crouch;
    if(stagedWorkshop)lean+=(high?.31f*reach:0)+.16f*support;
    V hip=(j[3]+j[9])*.5f;
    float shift=stagedWorkshop?.045f*support:0;
    V pelvis={0,hip.y-j[17].y+fs-.041f-crouch-shift+breath,(high?.007f:-.016f)+shift};
    for(int k=0;k<2;k++){int f=3+k*6;V ankle=local(foot[k])-(j[17+k]-j[f+2]);
        V d=j[f]-hip;float span=(len(j[f+1]-j[f])+len(j[f+2]-j[f+1]))*.997f;
        float x=d.x-ankle.x,z=d.z+pelvis.z-ankle.z;
        pelvis.y=std::min(pelvis.y,ankle.y-d.y+std::sqrt(std::max(.00001f,span*span-x*x-z*z)));}
    auto& bones=e.pose.bones;
    bones[0]=attach(hip,pelvis,rx(lean*.27f+.48f*ease(level)*(1-.4f*reach)));
    bones[1]=attach(j[1],bones[0](j[1]),rx(lean));
    V neck=j[2]+V{0,-.037f,0};float look=.06f,turn=.08f*std::sin(t*.49f+who);
    if(high||brace>.1f)look=-.28f*std::max(ease(level),brace);
    if(working>=0){V eye=bones[1](neck)+V{0,.046f,0},d=local(target)-eye;
        look=mix(look,mix(.32f,std::clamp(-std::atan2(d.y,std::hypot(d.x,d.z)),-.67f,.58f),reach),
                 station>=0?fade(beat,0,.39f)*(1-fade(beat,5.35f,6.f)):fade(dt,0,.42f)*(1-fade(dt,3.81f,4.45f)));
        turn+=reach*std::clamp(bearing(d),-.62f,.62f);}
    else look-=.53f*fade(t,156.8f,158.7f)*(1-fade(t,161.6f,164));
    bones[2]=attach(neck,bones[1](neck),ry(turn)*rx(look));
    auto solve=[&](int id,V root,V end,V pole,bool arm,int k){
        V a=j[id],b=j[id+1],c=j[id+2];
        V palm=arm?unit(c-b)*.047f:V{};V distal=c+palm;
        float la=len(b-a),lb=len(distal-b);V u=unit(end-root);
        float dist=std::clamp(len(end-root),std::abs(la-lb)+.0001f,la+lb-.00005f);
        V perp=unit(pole-u*dot(pole,u));float along=(la*la-lb*lb+dist*dist)/(2*dist);
        V mid=root+u*along+perp*std::sqrt(std::max(0.f,la*la-along*along)),tip=root+u*dist;
        Rot lower=aim(distal-b,tip-mid);
        bones[id]=attach(a,root,aim(b-a,mid-root));bones[id+1]=attach(b,mid,lower);
        bones[id+2]=attach(c,bones[id+1](c),arm?lower:Rot{});
        if(arm){e.hands[k]=global(bones[id+2](distal));e.desired[k]=global(end);}
        else e.feet[k]=global(bones[id+2](j[17+k]));
    };
    e.pose.world=tree+m.p;e.pose.yaw=m.angle;
    for(int k=0;k<2;k++){
        int id=3+k*6;float s=k?-1.f:1.f;
        solve(id,bones[0](j[id]),local(foot[k])-(j[17+k]-j[id+2]),{.06f*s,0,1},false,k);
    }
    // Choose the hand on the target side in the worker's own coordinates.
    int hand=working==14?starHand(1):working<0?0:int(local(station>=0?stations[station].last:target).x<0);
    if(station>=11)hand=0;
    if(stitching>=0)hand=who?0:1;
    for(int k=0;k<2;k++){
        int id=6+k*6;float s=k?-1.f:1.f;
        V shoulder=bones[1](j[id]);
        V end=shoulder+V{.059f*s,-.273f+.015f*std::cos(t*1.12f+k),.093f+s*.060f*swinging};
        V pouch=bones[0](hip+V{s*.109f,.041f,.102f});
        e.pouch[k]=global(pouch);
        if(high){
            float n=std::floor(level),f=ease(2*(level-n)-(1-k));
            float hh=rung*std::min(n+f+4,12.f);
            float load=who?fade(t,91,92)*(1-fade(t,dismount-.8f,dismount)):fade(t,27,28)*(1-fade(t,65.3f,66));
            end=mix(end,local(l.at(hh,k?.116f:-.116f,.018f+.033f*std::sin(f*pi))),load);
        }
        if(brace>0||carry>0){
            float side=who?-1.f:1.f;
            V grip=l.at(k?.67f:.89f,side*.15f,.010f);
            end=mix(end,local(grip),std::max(carry,brace));
        }
        if(elfJobs==15&&k==starHand(who)&&t>=125&&t<143.45f){
            V exchange=local(exchangePoint+(who?V{0,.050f,0}:V{}));
            if(!who){
                end=mix(end,pouch,fade(t,125,125.65f));
                end=mix(end,exchange,fade(t,125.7f,127.8f));
                end=mix(end,local(l.at(k?.67f:.89f,.15f,.010f)),fade(t,128.6f,130.7f));
            }else{
                end=mix(end,exchange,fade(t,125.6f,127.8f)*(1-fade(t,128.6f,130.5f)));
                end=mix(end,shoulder+V{s*.063f,-.18f,.16f},fade(t,128.6f,130.5f)*(1-fade(t,142.6f,143.45f)));
            }
        }
        if(working>=0&&k==hand){
            float take=station>=0?fade(beat,station%7>=2?0.f:2.f,station%7>=2?.40f:2.40f)*(1-fade(beat,5.35f,5.95f)):
                                       fade(dt,0,.40f)*(1-fade(dt,3.6f,4.43f));
            V rest=working==14?end:mix(end,pouch,take);
            end=mix(rest,local(target),reach);end.y+=.047f*std::sin(pi*reach);
        }
        solve(id,shoulder,end,{s*.66f,-.83f,-.34f},true,k);
    }
    if(working>=0){e.active=working;e.hand=hand;e.reachError=len(e.hands[hand]-target);}
    for(int k=15;k<17;k++){auto& parent=bones[k==15?1:15];bones[k]=attach(j[k],parent(j[k]),parent.r*rx(.10f+.07f*std::sin(2.4f*t+k)));}
    return e;
}
inline Frame garland(V a,V b,const Station& s,float fullness){
    V d=s.last-s.first;V outward=unit(cross(d,{0,1,0}));
    if(dot(outward,s.first)<0)outward=outward*(-1);
    return {{(b-a)*(1/len(d)),V{0,fullness,0},outward*fullness},a};
}
inline std::array<Pose,3> poses(const std::array<Bind,2>& cast,float clock,std::array<Elf,2>& workers,uint32_t seed=0){
    std::array<Pose,3> result{};
    float t=blockingTime(clock);
    V exchange=transferGrip(ladder(t));
    for(int i=0;i<2;i++){
        int s=visitStation(clock,i);float beat=s<0?0:clock-visitStart(stations[s].visit);
        workers[i]=elf(cast[i],t,i,exchange,s,beat,clock,seed);
    }
    if(elfJobs==15&&t>=125&&t<130.7f){
        // Solve the common socket inside BOTH arm-reach volumes; the two
        // mittens hold different points on the same five-centimetre sleeve.
        V center[2];float span[2];
        for(int i=0;i<2;i++){
            auto& p=workers[i].pose;auto& j=cast[i];int arm=6+6*starHand(i);
            center[i]=p.world-tree+ry(p.yaw)(p.bones[1](j[arm]))-V{0,i*.050f,0};
            span[i]=len(j[arm+1]-j[arm])+len(j[arm+2]-j[arm+1])+.043f;
        }
        for(int n=0;n<8;n++)for(int i=0;i<2;i++){
            auto d=exchange-center[i];if(len(d)>span[i])exchange=center[i]+unit(d)*span[i];
        }
        for(int i=0;i<2;i++)workers[i]=elf(cast[i],t,i,exchange);
    }
    for(int i=0;i<2;i++)result[i]=workers[i].pose;
    auto& props=result[2];props.world=tree;props.bones[1]=ladder(t).pose;
    for(int i=0;i<15;i++){
        if(i==14&&elfJobs==14){props.bones[16].offset.y=-30;continue;}
        auto& e=workers[worker(i)];float dt=t-schedule[i];V p=hooks[i];
        if(i<14){
            auto& s=stations[i];float beat=clock-visitStart(s.visit);
            if(beat>=0&&beat<6){
                V palm=e.hands[e.hand];
                if(beat<2.42f){
                    float emerge=fade(beat,.42f,.67f);
                    props.bones[2+i]={{{emerge,0,0},{0,emerge,0},{0,0,emerge}},palm};
                }
                else {
                    float clip=fade(beat,3.33f,3.55f),unroll=fade(beat,3.55f,4.72f);
                    V a=mix(palm-(s.last-s.first)*.065f,s.first,clip);
                    props.bones[2+i]=garland(a,palm,s,mix(.38f,1.f,unroll));
                }
                continue;
            }
        }
        if(dt<.38f)p.y=-30;
        else if(dt<2.73f)p=e.hands[e.hand];
        float age=std::max(0.f,dt-2.73f);
        Rot swing=rz(.14f*std::exp(-age*1.53f)*std::sin(age*9)*((i&1)?-1.f:1.f));
        if(i==14){
            if(t<125.65f)p=workers[0].pouch[starHand(0)];
            else if(t<128.28f)p=workers[0].hands[starHand(0)];
            else if(dt<2.73f)p=workers[1].hands[starHand(1)]-V{0,.05f*(1-fade(dt,0,.63f)),0};
            swing=rz(pi*(1-fade(t,125.7f,127.55f)));
        }else if(dt<.71f){
            float f=fade(dt,.38f,.71f);swing.x=swing.x*f;swing.y=swing.y*f;swing.z=swing.z*f;
        }
        props.bones[2+i]={swing,p};
    }
    for(int w=0;w<2;w++){
        int i=sewing(clock,w);if(i<0)continue;
        auto& f=festoons[i];auto& e=workers[w];V hand=e.hands[e.hand];
        float age=clock-f.start,clip=fade(age,1.11f,1.35f),paid=fade(age,1.35f,3.43f);
        V a=mix(hand-(f.last-f.first)*.045f,f.first,clip);
        props.bones[8+7*w]=garland(a,hand,{0,{},f.first,f.last},mix(.055f,1.f,paid)*fade(age,.23f,.58f));
    }
    return result;
}
}
