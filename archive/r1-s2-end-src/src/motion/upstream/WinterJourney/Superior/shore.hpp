#pragma once
#include "../Cast/cast.hpp"

namespace winter::superior {
inline constexpr Camera camera{359,960,3.24f};
inline float phase(double t,float period){return float(t-period*std::floor(t/period));}

struct Loop {
    float cx,cz,rx,rz;
    std::array<float,129> distance{};
    Loop(float x,float z,float a,float b):cx(x),cz(z),rx(a),rz(b){
        V previous=point(0);
        for(unsigned i=1;i<distance.size();++i){
            V p=point(2*pi*i/128);distance[i]=distance[i-1]+len(p-previous);previous=p;
        }
    }
    V point(float a)const{return {cx+rx*std::cos(a),0,cz+rz*std::sin(a)};}
    float angle(double metres)const{
        float s=phase(metres,distance.back());
        auto i=std::min<size_t>(127,std::upper_bound(distance.begin(),distance.end(),s)-distance.begin()-1);
        return (i+(s-distance[i])/(distance[i+1]-distance[i]))*(2*pi/128);
    }
};
inline const Loop& lane(int i){
    static const Loop loops[]={{2.08f,-18.55f,7.53f,2.77f},{7.55f,-36.30f,12.58f,5.51f}};
    return loops[i/2];
}
inline unsigned model(int i,unsigned seed){
    if(i==0)return shuffleKey(seed^0xad12u)%3?town::Claudia:5u;
    return i==1?6u:i==2?0u:1u;
}
inline bool scarf(int i){return i==1||i==2;}
inline float runnerRatio(unsigned id,unsigned reference){
    return town::joints[id][2].y/town::joints[reference][2].y;
}
inline SkateTrack track(int i,double time,uint32_t seed){
    auto m=skateScore(i,time,seed);
    const auto& ring=lane(i);
    const int direction=(shuffleKey(seed^(i/2+318u))&1)?1:-1;
    float speed=(i<2?1.64f:1.88f)*(1.f+float((seed>>4)%11)*.010f);
    float offset=float(shuffleKey(seed+817u*(i/2))%991)/991.f+(i%2)*.5f;
    // The braking integral belongs on this arc-length clock too: pin the
    // spin to this lake, not to the unrelated ribbon-rink ellipse.
    double travelled=(time+(27.*m.path-m.t))*speed;
    float a=ring.angle(travelled*direction+offset*ring.distance.back());
    V tangent={-ring.rx*std::sin(a)*direction,0,ring.rz*std::cos(a)*direction};
    float yaw=town::yawTo(tangent);
    V p=ring.point(a)+V{std::cos(yaw),0,-std::sin(yaw)}*m.sway;
    unsigned id=model(i,seed),reference=id==6||id==1?1u:0u;
    p.y=.0380f*runnerRatio(id,reference)+m.air;
    float curvature=ring.rx*ring.rz/std::pow(len(tangent),3.f);
    float bank=direction*std::min(.15f,speed*speed*curvature/9.81f);
    return {m,p,yaw+m.turn+pi*.5f*eagleTurn(m.eagle)+std::atan2(m.swayRate,speed),a,bank};
}
inline Draw body(int i,double time,uint32_t seed){
    Draw d;d.model=model(i,seed);d.pose=skatePose(town::joints[d.model],i,track(i,time,seed));
    // Superior's short fitted knits (unlike the adult rink tails) use chest skinning.
    for(int k=15;k<=16;k++)d.pose.bones[k]=d.pose.bones[1];
    return d;
}
inline Draw runners(const Draw& d){
    unsigned ref=d.model==1||d.model==6?1u:0u;
    float fit=runnerRatio(d.model,ref);
    Draw blade=d;blade.model=19+ref;blade.scale*=fit;
    for(int k=0;k<2;k++){
        int f=5+6*k;
        blade.pose.bones[f]=attach(town::joints[ref][17+k],
            d.pose.bones[f](town::joints[d.model][17+k])*(1/fit),d.pose.bones[f].r);
    }
    return blade;
}
inline Draw wool(const Draw& d,int i,unsigned firstScarf){
    Draw cloth=d;cloth.model=firstScarf+unsigned(i==2);
    return cloth;
}
inline void perform(const Scene& scene,std::vector<Draw>& out,unsigned firstScarf){
    for(int i=0;i<4;i++){
        auto d=body(i,scene.time,scene.seed);
        out.push_back(d);out.push_back(runners(d));
        if(scarf(i))out.push_back(wool(d,i,firstScarf));
    }
}
}
