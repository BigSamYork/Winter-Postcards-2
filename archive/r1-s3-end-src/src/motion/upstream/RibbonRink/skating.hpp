#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace rink {
constexpr float pi=3.14159265359f;
struct V {float x=0,y=0,z=0;};
inline V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,float f){return {a.x*f,a.y*f,a.z*f};}
inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float len(V a){return std::sqrt(dot(a,a));}
inline V unit(V a){return a*(1/std::max(1.e-7f,len(a)));}
inline V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline float ease(float x){x=sat(x);return x*x*(3-2*x);}
inline float mix(float a,float b,float f){return a+(b-a)*f;}
inline V mix(V a,V b,float f){return a+(b-a)*f;}
struct Rot {V x{1,0,0},y{0,1,0},z{0,0,1};V operator()(V a)const{return x*a.x+y*a.y+z*a.z;}};
inline Rot operator*(Rot a,Rot b){return {a(b.x),a(b.y),a(b.z)};}
inline Rot rx(float a){float c=std::cos(a),s=std::sin(a);return {{1,0,0},{0,c,s},{0,-s,c}};}
inline Rot ry(float a){float c=std::cos(a),s=std::sin(a);return {{c,0,-s},{0,1,0},{s,0,c}};}
inline Rot rz(float a){float c=std::cos(a),s=std::sin(a);return {{c,s,0},{-s,c,0},{0,0,1}};}
inline Rot aim(V a,V b){
    a=unit(a);b=unit(b);V axis=cross(a,b);float c=std::clamp(dot(a,b),-1.f,1.f);
    if(c<-.99995f){auto n=unit(cross(a,std::abs(a.x)<.8f?V{1,0,0}:V{0,1,0}));auto turn=[&](V p){return n*(2*dot(n,p))-p;};return {turn({1,0,0}),turn({0,1,0}),turn({0,0,1})};}
    auto turn=[&](V p){return p+cross(axis,p)+cross(axis,cross(axis,p))*(1/(1+c));};
    return {turn({1,0,0}),turn({0,1,0}),turn({0,0,1})};
}
struct Frame {Rot r;V offset;V operator()(V p)const{return r(p)+offset;}};
inline Frame attach(V from,V to,Rot r){return {r,to-r(from)};}
using Bind=std::array<V,19>;
struct Pose {
    std::array<Frame,17> bones;
    V world;float yaw=0,air=0,spin=0,spiral=0;std::array<V,2> soles{};
};
inline float rampIntegral(float t,float duration){if(t<=0)return 0;if(t>=duration)return t-duration*.5f;float u=t/duration;return duration*u*u*u*(1-.5f*u);}
enum class Figure {Spiral,Jump,Duck,Lunge,Eagle,Slalom,PowerEdge};
struct Score {
    Figure figure;double elapsed;float t,path,speed,spinU,spin,spiral,air,compress,turn;
    float duck,lunge,eagle,slalom,sway,swayRate,power,edge,powerTime;int free;
};
inline float skateGate(float t,float a,float b,float c,float d){
    return ease((t-a)/(b-a))*(1-ease((t-c)/(d-c)));
}
inline Score skateScore(int who,double time,uint32_t seed){
    constexpr float period=27,brake=1.25f,wait=3.25f;
    double elapsed=time+who*9.+(seed%193)*.033;
    auto lap=static_cast<int64_t>(std::floor(elapsed/period));float t=float(elapsed-period*lap);
    uint32_t timing=uint32_t(lap)*0x9e3779b9u+uint32_t(who)*0xa51ed21bu+seed+127;
    timing^=timing>>16;timing*=0x7feb352du;timing^=timing>>15;
    int measure=int((lap%7+7)%7);
    uint32_t start=seed*0x846ca68bu;start^=start>>16;
    Figure figure=Figure((measure*2+who*3+start%7)%7);
    bool doSpin=(timing%7)<4||measure==int((start+who)%7);
    float stop=12.2f,dt=t-stop;
    float coast=rampIntegral(dt,brake)-rampIntegral(dt-wait,brake);
    float repay=.5f*wait*(ease(t/11.f)+ease((t-17)/10.f));
    float path=(t+(doSpin?repay-coast:0))/period;
    float speed=doSpin?1-ease(dt/brake)+ease((dt-wait)/brake):1.f;
    float spin=doSpin?ease(dt/brake)*(1-ease((dt-wait)/brake)):0.f;
    float hold=skateGate(t,3.10f,4.55f,7.90f,9.30f);
    float jumpTime=t-6.15f,flight=.44f,air=0,turn=0,compress=0;
    if(figure==Figure::Jump){
        float u=sat(jumpTime/flight);air=4*.232f*u*(1-u);
        turn=u<1?2*pi*ease(u):0;
        compress=ease((jumpTime+.70f)/.46f)*(1-ease((jumpTime+.24f)/.24f))+
                 ease((jumpTime-flight)/.12f)*(1-ease((jumpTime-flight-.12f)/.45f));
    }
    float spinU=doSpin?sat((dt-.89f)/2.77f):0;
    turn+=((timing&32)?-1:1)*2*pi*(1+int((timing>>5)%3))*ease(spinU);
    float eagle=figure==Figure::Eagle?hold:0,slalom=figure==Figure::Slalom?hold:0;
    float sway=0,rate=0;
    if(slalom>0){
        float u=sat((t-3.10f)/1.45f),v=sat((t-7.90f)/1.40f);
        float dh=6*u*(1-u)/1.45f-6*v*(1-v)/1.40f,beat=(t-3.1f)*2.5f;
        sway=.145f*slalom*std::sin(beat);
        rate=.145f*(dh*std::sin(beat)+2.5f*slalom*std::cos(beat));
    }
    // Two power strokes feed a long single-edge coast. Shift the phrase as a
    // whole, so changing the free foot can never cut through a loaded edge.
    float pt=t>=17?t-17.35f:figure==Figure::PowerEdge?t-.10f:-1.f;
    float power=skateGate(pt,0,.60f,8.50f,9.45f);
    path-=.14f*9.45f/(2*pi*period)*power*std::cos((pt-1.42f)*(2*pi/9.45f));
    return {figure,elapsed,t,path,speed,spinU,spin,figure==Figure::Spiral?hold:0,
            air,compress,turn,figure==Figure::Duck?hold:0,figure==Figure::Lunge?hold:0,
            eagle,slalom,sway,rate,power,skateGate(pt,2.77f,3.85f,8.50f,9.45f),pt,
            int((uint64_t(lap)+who+(t>=17))&1)};
}
struct SkateTrack:Score {V world;float yaw,a,bank;};
inline float eagleTurn(float transfer){return ease((transfer-.28f)/.72f);}
inline SkateTrack skateTrack(int who,double time,uint32_t seed){
    Score m=skateScore(who,time,seed);
    float radX=4.34f+.17f*who,radZ=1.89f+.12f*who;
    float a=2*pi*m.path+.36f+who*.032f;
    float arc=std::sin(pi*m.path),style=.19f*std::sin(float(seed%241)+who*1.72f);
    radZ+=style*arc*arc;
    V world={radX*std::cos(a),m.air,-(9.23f+radZ*std::sin(a)+who*.10f)};
    V tangent={-radX*std::sin(a),0,-radZ*std::cos(a)-.5f*style*std::sin(2*pi*m.path)*std::sin(a)};
    float yaw=std::atan2(tangent.x,tangent.z);
    world=world+V{std::cos(yaw),0,-std::sin(yaw)}*m.sway;
    yaw+=m.turn+pi*.5f*eagleTurn(m.eagle)+std::atan2(m.swayRate,len(tangent)*(2*pi/27.f));
    return {m,world,yaw,a,.085f+.035f*std::cos(a)};
}
#if defined(WINTER_JOURNEY) || defined(RINK_FESTIVE)
inline Rot twistAbout(V axis,float angle){
    axis=unit(axis);float c=std::cos(angle),s=std::sin(angle);
    auto turn=[&](V v){return v*c+cross(axis,v)*s+axis*(dot(axis,v)*(1-c));};
    return {turn({1,0,0}),turn({0,1,0}),turn({0,0,1})};
}
struct ClothSample {float yaw,air,spinU;};
template<class Sample>
inline void drapeScarf(const Bind& j,Pose& p,int who,double time,Sample sample,float lowSeat=0){
    // Translation and ordinary curved skating do not lift this tucked scarf.
    // Read only rotation during a trick and retain a short settling history.
    constexpr float dt=.08f;
    std::array<float,9> angular{},jump{};
    auto now=sample(time);
    for(int i=0;i<9;i++){
        auto past=sample(time-(i+1)*double(dt));float d=now.yaw-past.yaw;
        if((now.spinU>0&&now.spinU<1)||(past.spinU>0&&past.spinU<1)||now.air>0||past.air>0){
            angular[i]=std::atan2(std::sin(d),std::cos(d))/dt;
            jump[i]=sat(std::max(now.air,past.air)/.18f);
        }
        now=past;
    }
    float sign=who==0?-1.f:1.f;
    V upper=j[16]-j[15];
    // End of the knitted spine in make_festive.py (not its projecting fringe).
    float scale=-upper.y/(.18f*.48f+.112f*.48f*.48f);
    V lower=V{sign*.116f,-.292f,-(.48f+.025f*who)}*scale-upper;
    for(int k=0;k<2;k++){
        float side=0,orbit=0,lift=0,total=0,weight=1;
        for(int i=0;i<9;i++){
            float w=angular[i],radius=k?.29f:.14f;
            float outward=std::min(25.f,radius*w*w);
            side+=weight*std::copysign(outward,w);orbit+=weight*outward;
            lift+=weight*jump[i];total+=weight;weight*=k?.77f:.60f;
        }
        orbit/=total;side/=total;lift/=total;
        V rest=k?lower:upper,from=p.bones[k?15:1](j[k+15]);
        // Backstops measured on the existing knit/denim, not a cone behind
        // the head. The shoulder follows the chest; the belt follows the hips.
        constexpr float back[2][3]={{-.104f,-.154f,-.140f},{-.143f,-.162f,-.141f}};
        float distance=len(upper)+(k?len(lower):0);
        // The broader jackets now also enter a deep spiral. The knitted tail
        // crosses a different part of the shoulder/seat as the torso pitches.
        constexpr float spiralRoom[3]={0,.041f,.016f};
        float room=spiralRoom[who]*p.spiral+(who==1?.009f*lowSeat:0);
        auto guide=p.bones[k?0:1]({j[15].x,j[15].y-distance*.91f,back[k][who]-room});
        float z=std::clamp((guide.z-from.z)/len(rest),-.86f-(who==1?.065f*p.spiral:0),.23f);
        V resting=unit({(guide.x-from.x)/len(rest),-std::sqrt(1-z*z),z});
        V dir=unit(resting*9.81f+V{.51f*side,2.4f*lift,-.72f*orbit-5.f*lift});
        // Register the broad knitted face to the back at low load. Aligning
        // only the two spine vectors leaves the authored ~90° hem twist intact.
        float u=k?1.f:.39f;
        V tangent=unit({sign*(.116f+.040f*pi*std::cos(pi*u)),-.18f-.224f*u,
                         -(.48f+.025f*who)-.015f*pi*std::cos(pi*u)});
        V width=twistAbout(tangent,sign*(.32f+1.4f*u-.49f*std::sin(2*pi*u+.38f*who)))(unit(cross(tangent,{0,1,0})));
        Rot bend=aim(rest,dir);
        V old=bend(width);old=unit(old-dir*dot(old,dir));
        V level=p.bones[1].r.x;level=unit(level-dir*dot(level,dir));
        float roll=std::atan2(dot(dir,cross(old,level)),dot(old,level))
                  +sign*.048f+.23f*std::tanh(side*.1f);
        p.bones[15+k]=attach(j[15+k],from,twistAbout(dir,roll)*bend);
    }
}
inline void festiveScarf(const Bind& j,Pose& p,int who,double time,uint32_t seed,const SkateTrack& current){
    // Outside takeoff/pivot and their 0.72 s settling tails the sampled
    // angular load is identically zero. Do not evaluate ten complete tracks.
    bool loaded=(current.figure==Figure::Jump&&current.t>=6.15f&&current.t<=7.32f)||
                (current.spinU>0&&current.t<=16.60f);
    if(!loaded){
        drapeScarf(j,p,who,time,[](double){return ClothSample{};},current.duck);return;
    }
    drapeScarf(j,p,who,time,[&](double at){
        auto m=at==time?current:skateTrack(who,at,seed);
        return ClothSample{m.yaw,m.air,m.spinU};
    },current.duck);
}
#endif
inline Pose skatePose(const Bind& j,int who,const SkateTrack& m){
    Pose p;p.world=m.world;p.yaw=m.yaw;
    float spin=m.spin,spiral=m.spiral,air=m.air,compress=m.compress,edge=m.edge;
    p.air=air;p.spin=spin;p.spiral=spiral;
    double beat=m.elapsed*(.82+.025*who);
    float cyc=float(beat-std::floor(beat)),phase=2*pi*cyc;
    float style=std::max({spiral,m.duck,m.lunge,m.eagle,m.slalom,m.power});
    float active=m.speed*(1-style)*(1-sat(air/.16f)),push=std::sin(phase);
    float extension[2]{},recover[2]{};
    for(int k=0;k<2;k++){
        float u=sat((m.powerTime-.15f-k*1.35f)/1.31f);
        extension[k^m.free]=ease(u/.62f)*(1-ease((u-.62f)/.38f));
        float lift=std::sin(pi*sat((u-.60f)/.40f));recover[k^m.free]=lift*lift;
    }
    float drive=m.power*(extension[0]-extension[1]),edgeSide=m.free?1.f:-1.f;
    float roll=active*(.074f*push+m.bank)+m.power*m.bank+.055f*drive+.05f*edgeSide*edge+
               .095f*m.slalom*std::sin((m.t-3.1f)*2.5f);
    V hip=(j[3]+j[9])*.5f;
    float hscale=(j[2].y-j[17].y)/1.54f;
    V hipPos={(active*.068f*push+.018f*edgeSide*edge+.046f*m.duck+.032f*m.lunge)*hscale,
              hip.y-j[17].y-(.095f+.025f*std::cos(phase*2)*active+.10f*compress+.055f*spiral+
                  .325f*m.duck+.214f*m.lunge+.047f*m.eagle+.052f*std::abs(drive))*hscale,
              (-.025f*active-.105f*m.duck+.075f*m.lunge)*hscale};
    Rot pel=ry(.10f*push*active)*rz(roll+.045f*spiral)*rx(.08f+.08f*compress);
    std::array<V,2> ankle;std::array<Rot,2> boot;
    for(int k=0;k<2;k++){
        float s=k?-1.f:1.f,u=std::fmod(cyc+k*.5f,1.f),swing=sat((u-.60f)/.40f);
        float arc=std::sin(pi*swing);float load=1-arc;
        float side=mix(.057f,.225f,ease(u/.60f))-.168f*ease(swing);
        float reach=mix(.105f,-.157f,ease(u/.60f))+.262f*ease(swing);
        V contact={s*side,.132f*arc*arc,reach};
        V powerFoot={s*(.093f+.28f*extension[k]),.135f*recover[k],s*.037f-.245f*extension[k]};
        powerFoot=mix(powerFoot,k==m.free?V{s*.147f,.10f,-.215f}:V{s*.035f,0,.106f},edge);
        contact=mix(contact,powerFoot,m.power);
        // Build a two-blade transfer before any single-support extension.
        // Fade out the stride lift first, including during entry to a power phrase.
        contact.y=.132f*arc*arc*(1-ease(m.power/.45f))+powerFoot.y*ease((m.power-.45f)/.55f);
        float trick=std::max({spin,spiral,m.duck,m.lunge,m.eagle,m.slalom});
        V target={};float lift=0;
        if(spin>0)target=k?V{-.14f,.26f,-.21f}:V{};
        else if(spiral>0)target=k?V{-.17f,.64f,-.54f}:V{.012f,0,.10f};
        else if(m.duck>0)target=k?V{-.105f,.145f,.605f}:V{.047f,0,.036f};
        else if(m.lunge>0)target=k?V{-.145f,0,-.58f}:V{.10f,0,.225f};
        else if(m.eagle>0)target={s*.315f,0,.016f};
        else if(m.slalom>0)target={s*.085f,0,s*.035f};
        float open=eagleTurn(m.eagle);
        lift=contact.y*(1-ease(trick/(m.eagle>0?.28f:.43f)))+target.y*ease((trick-.43f)/.57f);
        // The inside blade glides along the heading while the outside boot
        // steps over into a backward edge. Never rotate loaded steel sideways.
        if(!k&&m.eagle>0){float step=std::sin(pi*open);lift+=.105f*step*step;}
        contact=mix(contact,target,trick);contact.y=lift;
        contact=mix(contact,V{s*.068f,k?.12f:.057f,-.049f},sat(air/.17f));
        contact=contact*hscale;int f=5+k*6;
        float freePitch=k?-.64f*ease((spiral-.43f)/.57f)-.38f*ease((spin-.43f)/.57f):0;
        boot[k]=ry(s*((.22f*load+.045f)*active+.28f*m.power*extension[k]+pi*.5f*open))*
                rx(-.16f*arc*active*(1-ease(std::max(trick,m.power)/.43f))+freePitch)*rz(-s*.012f*load*active);
        ankle[k]=contact-boot[k](j[17+k]-j[f]);
        // Lower the pelvis if necessary, never stretch a straight supporting knee.
        V rel=pel(j[f-2]-hip);float x=hipPos.x+rel.x-ankle[k].x,z=hipPos.z+rel.z-ankle[k].z;
        float longLeg=(len(j[f-1]-j[f-2])+len(j[f]-j[f-1]))*.994f;
        hipPos.y=std::min(hipPos.y,ankle[k].y-rel.y+std::sqrt(std::max(.001f,longLeg*longLeg-x*x-z*z)));
    }
    p.bones[0]=attach(hip,hipPos,pel);
    Rot chest=rz(roll*.52f+.06f*spiral)*ry(-.17f*push*active-.10f*spiral-.08f*drive)*
              rx(.16f+.60f*spiral+.14f*compress+.26f*m.duck+.14f*m.lunge-.095f*m.eagle);
    p.bones[1]=attach(j[1],p.bones[0](j[1]),chest);
    V neck=j[2]+V{0,-.066f,0};
    Rot head=ry(.18f+.11f*std::sin(float(std::remainder(m.elapsed*.70,2.*pi)))-.18f*spin-.72f*m.eagle)*
             rx(.02f+.16f*spiral+.093f*m.duck)*rz(-.027f*push*active);
    p.bones[2]=attach(neck,p.bones[1](neck),head);
    auto chain=[&](int first,V root,V end,V pole,Rot palm){
        auto a=j[first],b=j[first+1],c=j[first+2];float upper=len(b-a),lower=len(c-b);
        V u=unit(end-root);float dist=std::clamp(len(end-root),std::abs(upper-lower)+.0002f,upper+lower-.0001f);
        V v=unit(pole-u*dot(pole,u));float along=(upper*upper-lower*lower+dist*dist)/(2*dist);
        V mid=root+u*along+v*std::sqrt(std::max(0.f,upper*upper-along*along));
        V tip=root+u*dist;
        p.bones[first]=attach(a,root,aim(b-a,mid-root));p.bones[first+1]=attach(b,mid,aim(c-b,tip-mid));
        if(first==6||first==12)
            palm=aim(c-b,unit(tip-mid)+V{0,-.16f,0});
        p.bones[first+2]=attach(c,tip,palm);
    };
    for(int k=0;k<2;k++){
        int f=3+k*6;float s=k?-1.f:1.f;
        chain(f,p.bones[0](j[f]),ankle[k],ry(s*1.12f*eagleTurn(m.eagle))(V{.09f*s,0,1}),boot[k]);
        p.soles[k]=p.bones[f+2](j[17+k]);
        V shoulder=p.bones[1](j[f+3]);float arm=len(j[f+4]-j[f+3])+len(j[f+5]-j[f+4]);
        float balance=.13f*std::cos(m.a+.6f*who);
        V to={s*(.48f+balance+s*.13f*push),-.68f+.10f*s*push,.16f-s*.28f*push};
        to=mix(to,V{s*.92f,.04f+(k?.06f:-.04f),k?.23f:-.16f},spiral);
        to=mix(to,V{s*(.52f+.16f*edge),-.61f+.12f*s*drive,.20f-.26f*s*drive},m.power);
        to=mix(to,V{s*.24f,-.13f,.87f},m.duck);
        to=mix(to,k?V{-.68f,.12f,-.42f}:V{.43f,.16f,.74f},m.lunge);
        to=mix(to,V{s*.92f,.12f,-.07f},m.eagle);
        to=mix(to,V{s*.60f,-.48f,.24f-s*roll},m.slalom);
        float tuck=std::sin(pi*m.spinU);
        to=mix(to,V{s*(.90f-.99f*tuck),-.12f-.31f*tuck,.12f+.40f*tuck},spin);
        to=mix(to,V{-.12f*s,-.32f,.48f},sat(air/.16f));
        V wrist=shoulder+to*arm;
        chain(f+3,shoulder,wrist,{s*.45f,-1,-.67f},aim(j[f+5]-j[f+4],unit(to+V{0,-.3f,0})));
    }
    for(int k=15;k<=16;k++){
        float flutter=.12f*std::sin(float(std::remainder(m.elapsed*4.4,2.*pi))+(k-15)*.92f);
        int parent=k==15?1:15;Rot r=p.bones[parent].r*rx(.15f+.19f*m.speed+flutter)*rz(flutter*.8f);
        p.bones[k]=attach(j[k],p.bones[parent](j[k]),r);
    }
    return p;
}
inline Pose skate(const Bind& j,int who,double time,uint32_t seed){
    auto m=skateTrack(who,time,seed);auto p=skatePose(j,who,m);
#if defined(WINTER_JOURNEY) || defined(RINK_FESTIVE)
    if(j[15].z-j[16].z>.21f)festiveScarf(j,p,who,time,seed,m);
#endif
    return p;
}
}
