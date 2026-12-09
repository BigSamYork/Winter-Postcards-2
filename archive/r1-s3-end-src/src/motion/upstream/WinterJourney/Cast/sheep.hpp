// Inside town. Ovine stance intervals: Silva et al., 2024; see TOWN-STUDY.txt.
namespace sheep {
constexpr float period=.89f;
inline float distance(float t){
    auto leg=[&](float start,float end,float speed){
        return speed*(rampIntegral(t-start,.53f)-rampIntegral(t-end,.53f));
    };
    t=std::clamp(t,0.f,13.f);
    return leg(.62f,3.64f,.200f)+leg(9.12f,11.08f,.148f);
}
inline V hoof(int k){return joints[13][5+3*k]+V{.013f,-.050f,0};}
inline void draw(std::vector<Draw>& out,V start,float scale,double clock){
    const auto& j=joints[13];float t=float(std::min(clock,14.));
    float travel=distance(t),yaw=-2.82f;Rot turn=ry(yaw);
    auto& d=prop(out,13,start+turn({travel*scale,0,0}),scale,yaw);
    auto& b=d.pose.bones;
    float clockbeat=float(std::fmod(clock,11.7)),act=std::clamp((distance(t+.03f)-distance(t-.03f))/.012f,0.f,1.f);
    float beat=2*pi*t/period,breath=std::sin(clockbeat*2*pi/11.7f*3);
    V chest{0,-.006f+act*.004f*std::cos(2*beat)+.0016f*breath,act*.006f*std::sin(beat)};
    b[0]=attach({0,.34f,0},V{0,.34f,0}+chest,rx(act*.016f*std::sin(beat))*rz(act*.013f*std::cos(2*beat)));
    for(int k=0;k<4;++k){
        // LH -> LF -> RH -> RF. Front and hind stance durations differ;
        // stance marks stay still in world space, even through a stop.
        int f=3+k*3;float duty=k%2?.635f:.665f;
        float u=t/period-k*.25f;u-=std::floor(u);
        float mid=t+(.5f*duty-u)*period,a=distance(mid),next=distance(mid+period);
        float sw=sat((u-duty)/(1-duty)),arc=std::sin(pi*sw);
        float loft=arc*arc*std::min(.052f,.29f*(next-a));
        float smooth=sw*sw*sw*(10+sw*(-15+6*sw));
        Rot shoe=rz(-.20f*std::sin(2*pi*sw)*arc*arc*sat((next-a)/.10f));
        V target=hoof(k)+V{mix(a,next,smooth)-travel,loft,0};
        V ankle=target-shoe(hoof(k)-j[f+2]),root=b[0](j[f]);
        V line=ankle-root,axis=unit(line),pole{k%2?1.f:-1.f,0,0};
        float la=len(j[f+1]-j[f]),lb=len(j[f+2]-j[f+1]),dist=len(line);
        float along=(la*la-lb*lb+dist*dist)/(2*dist);
        V joint=root+axis*along+unit(pole-axis*dot(pole,axis))*std::sqrt(std::max(0.f,la*la-along*along));
        b[f]=attach(j[f],root,aim(j[f+1]-j[f],joint-root));
        b[f+1]=attach(j[f+1],joint,aim(j[f+2]-j[f+1],ankle-joint));
        b[f+2]=attach(j[f+2],ankle,shoe);
    }
    float graze=curve(t,4.20f,5.52f)*(1-curve(t,7.45f,8.65f));
    if(clock>11.7){
        float p=float(std::fmod(clock-11.7,11.7));
        graze=curve(p,.32f,1.76f)*(1-curve(p,7.4f,8.8f));
    }
    float scan=.24f*std::sin(clockbeat*2*pi/11.7f)*(1-graze);
    Rot neck=ry(scan*.42f)*rz(-1.72f*graze+act*.037f*std::cos(2*beat));
    b[1]=attach(j[1],b[0](j[1]),neck);
    b[2]=attach(j[2],b[1](j[2]),ry(scan)*rz(-.98f*graze+.044f*breath*graze+act*.026f*std::cos(2*beat)));
}
}
