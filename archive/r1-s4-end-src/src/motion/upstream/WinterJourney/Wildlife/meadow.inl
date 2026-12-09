// Cathedral Valley only. Distances are metres on the clearing, +Z toward the lens.
inline bool meadow(const Scene&s){return s.story==Story::Deer&&s.plate==4;}
struct DeerMark {float t,x,z,yaw;};
template<size_t N> inline Mark deerMark(const DeerMark (&marks)[N],float u,V origin){
    size_t i=1;while(i+1<N&&u>marks[i].t)++i;
    auto a=marks[i-1],b=marks[i];float f=ease((u-a.t)/(b.t-a.t));
    return {origin+V{mix(a.x,b.x,f),0,mix(a.z,b.z,f)},mix(a.yaw,b.yaw,f)};
}
inline Mark meadowRoute(int k,double clock,V origin){
    constexpr float E=1.57f,W=-1.57f;
    static constexpr DeerMark hind[]={
        {0,-1.84f,-.33f,E},{2,-1.84f,-.33f,E},{4.6f,.48f,-.33f,E},
        {6.7f,.48f,-.33f,W},{10.8f,-.55f,-.33f,W},{13.15f,-.55f,-.33f,0},
        {15.1f,-.55f,.04f,0},{16.5f,-.55f,.04f,W},{19.7f,-.55f,.04f,W},
        {22,-.55f,.04f,E},{23.8f,-.14f,.04f,E},{28.2f,-.14f,.04f,E},
        {31.9f,-.14f,.04f,E},{34.5f,-.14f,.04f,W},{37.15f,-1.84f,-.33f,W},
        {39.1f,-1.84f,-.33f,E},{40,-1.84f,-.33f,E}};
    static constexpr DeerMark older[]={
        {0,-.79f,.22f,E},{2,-.79f,.22f,E},{4.35f,1.31f,.22f,E},{5.85f,1.31f,.22f,E},
        {7.05f,1.31f,.22f,W},{9.97f,-2.06f,.22f,W},{10.55f,-2.06f,.22f,W},
        {12.4f,-2.06f,.22f,E},{14.9f,-2.06f,.055f,E},{20.1f,-2.06f,.055f,E},
        {22.4f,-1.52f,.10f,E},{24.3f,-1.52f,.10f,W},{25.6f,-1.52f,.10f,W},
        {27.5f,-2.06f,.055f,W},{29,-2.06f,.055f,E},
        {31.5f,-1.62f,.22f,E},{37,-1.62f,.22f,E},{39,-.79f,.22f,E},{40,-.79f,.22f,E}};
    static constexpr DeerMark younger[]={
        {0,.23f,.22f,W},{.75f,.23f,.22f,W},{1.70f,.23f,.22f,E},
        {3.9f,3.00f,.66f,E},{5.12f,3.00f,.66f,W},{7.60f,3.00f,.66f,W},
        {10.67f,-.72f,.22f,W},{12.2f,-.72f,.22f,E},{15.8f,1.32f,.12f,E},
        {18.1f,1.32f,.12f,W},{28.4f,1.32f,.12f,W},{30.65f,.78f,.18f,W},
        {32.3f,.78f,.18f,E},{34.35f,1.32f,.12f,E},{36.1f,1.32f,.12f,W},
        {36.7f,1.32f,.12f,W},{39.6f,.23f,.22f,W},{40,.23f,.22f,W}};
    float u=float(wrap(clock,40));
    auto m=k==0?deerMark(hind,u,origin):k==1?deerMark(older,u,origin):deerMark(younger,u,origin);
    // Swing the entire family blocking as one rigid stage. The western
    // turns now clear the near side and the eastern turns the far side,
    // without changing a social distance, muzzle contact or planted turn.
    constexpr float angle=.55f;
    m.p=origin+ry(angle)(m.p-origin);m.yaw+=angle;
    if(k==2&&u>=28.4f){
        // After the second nuzzle the fawn rounds the open *inner* end of
        // the east tree and inspects its near side. Do not change sides
        // while the head or antlers still project against the masked card.
        auto start=ry(angle)({1.32f,0,.12f}),end=ry(angle)({.23f,0,.22f});
        DeerMark detour[]={{28.4f,start.x,start.z,W+angle},{29.9f,.53f,-.58f,-1.48f},
            {30.7f,.53f,-.58f,-.12f},{32.6f,.31f,.96f,-.12f},{33.4f,.31f,.96f,1.38f},
            {35.5f,1.90f,1.21f,1.38f},{36.7f,1.90f,1.21f,-1.76f},
            {38.35f,.75f,.96f,-1.84f},{39.12f,.62f,.35f,-1.64f},
            {39.95f,end.x,end.z,W+angle},{40,end.x,end.z,W+angle}};
        m=deerMark(detour,u,origin);
    }
    // Keep the social group together on the upstage snow as the decorator
    // passes along the apron. Both nose-to-nose holds use one rigid offset.
    float social=gate(u,7.9f,12.6f,k==2?32.4f:35.0f,k==2?34.85f:38.f);
    float clearance=gate(u,7.6f,11.8f,k==2?31.85f:37.9f,k==2?34.2f:39.95f);
    m.p=m.p+V{.83f*clearance,0,-.91f*social};
    return m;
}
inline float deerRun(int k,double clock){
    float u=float(wrap(clock,40));
    if(!k)return gate(u,2.03f,2.57f,3.98f,4.53f);
    float a=k==1?2.f:1.7f,b=k==1?7.05f:7.60f;
    return gate(u,a,a+.30f,a+1.87f,a+2.20f)+gate(u,b,b+.35f,b+2.55f,b+2.99f);
}
inline double deerPeriod(int k){return 40./(k==0?65:k==1?82:87);}
struct HoofPlant {double begin,end;float run;bool bound;};
inline HoofPlant hoofBeat(int who,int leg,double stride){
    constexpr float walkOffset[]={.17f,.67f,0,.50f},gallopOffset[]={.31f,.42f,0,.10f};
    double per=deerPeriod(who);float run=deerRun(who,(stride+.5)*per);
    bool bound=run>.999f&&int(wrap(stride,3))==1;
    constexpr float gather[]={.095f,.15f,0,.045f};
    double start=(stride+mix(walkOffset[leg],bound?gather[leg]:gallopOffset[leg],run))*per;
    return {start,start+(bound?.20f:mix(.65f,.265f,run))*per,run,bound};
}
inline HoofPlant hoofPlant(int who,int leg,double stride){
    auto p=hoofBeat(who,leg,stride),next=hoofBeat(who,leg,stride+1);
    // Entering a gather brings the next strike earlier. Always reserve a
    // swing interval; overlapping stance windows would teleport a hoof.
    p.end=std::min(p.end,p.begin+.65*(next.begin-p.begin));
    return p;
}
struct MeadowFoot {V sole;float lift,yaw;bool planted;};
inline MeadowFoot meadowFoot(const Actor&a,int leg,double clock,V origin){
    double stride=std::floor(clock/deerPeriod(a.ordinal));
    auto plant=hoofPlant(a.ordinal,leg,stride);
    if(clock<plant.begin)plant=hoofPlant(a.ordinal,leg,--stride);
    V pad=rigs[a.model][5+leg*3];pad.y=0;
    auto mark=[&](HoofPlant c){return meadowRoute(a.ordinal,(c.begin+c.end)*.5,origin);};
    auto p=mark(plant);V from=p.p+ry(p.yaw)(pad*a.scale);
    if(clock<=plant.end)return {from,0,p.yaw,true};
    auto next=hoofPlant(a.ordinal,leg,stride+1);auto q=mark(next);
    V to=q.p+ry(q.yaw)(pad*a.scale);float f=float((clock-plant.end)/(next.begin-plant.end));
    float lift=std::sin(pi*f);lift*=lift;
    float travel=len(to-from)/a.scale;
    V sole=mix(from,to,ease(f));sole.y+=a.scale*lift*std::min(travel*.63f,.14f+.24f*plant.run);
    return {sole,lift*sat(travel/.22f),p.yaw+ease(f)*std::remainder(q.yaw-p.yaw,2*pi),false};
}
inline float deerNuzzle(float u,int calf){
    return calf==1?gate(u,15.6f,16.75f,18.75f,19.70f):gate(u,23.65f,24.80f,26.90f,28.05f);
}
inline V deerNose(unsigned model){
    return rigs[model][2]+V{0,-.138f,.417f}*(model==Hind?1.f:.91f);
}
inline double meadowClock(double clock,uint32_t seed,int k){
    double lap=std::floor(clock/40)*40;
    auto key=personality(seed,k,0x9321)^uint32_t(int64_t(lap/40))*0xa2ef98d3u;
    double start=lap+(k==0?34.15:k==1?20.13:28.42)+.63*hash01(key);
    return passingClock(clock,start,.42f+.47f*hash01(key^33),.48f,1.44f);
}
inline Draw meadowDeer(const Scene&s,const Actor&a,double clock,V origin){
    int k=a.ordinal;const auto&j=rigs[a.model];auto m=meadowRoute(k,clock,origin);
    float u=float(wrap(clock,40)),ph=float(wrap(clock/deerPeriod(k),1));
    float run=deerRun(k,clock),wave=std::sin(2*pi*ph);
    auto stride=hoofBeat(k,0,std::floor(clock/deerPeriod(k)));
    MeadowFoot feet[4];bool free=true;float activity=0;
    for(int i=0;i<4;i++){feet[i]=meadowFoot(a,i,clock,origin);free&=!feet[i].planted;activity=std::max(activity,feet[i].lift);}
    // Hind pair pushes first, fore pair catches, all four fold clear between strides.
    // The larger bounds only happen where no supporting hoof has to slide or teleport.
    float flight=stride.bound?.65f:.308f,v=sat((ph-1+flight)/flight);
    float duration=flight*float(deerPeriod(k));
    float air=free&&stride.run>.99f?4.90f*v*(1-v)*duration*duration:0;
    Draw d;d.group=Group::Wildlife;d.model=a.model;d.scale=a.scale;
    auto&p=d.pose;p.world=m.p;p.world.y+=air;p.air=air;p.yaw=m.yaw;
    float invite=k==2?gate(u,.02f,.24f,.53f,.91f):k==1?gate(u,4.62f,4.94f,5.38f,5.76f):0;
    float reply=k==1?gate(u,.54f,.80f,1.02f,1.36f):k==2?gate(u,5.30f,5.58f,5.91f,6.27f):0;
    float graze=k==0?gate(u,28.50f,30.08f,31.88f,33.05f):0;
    float rub=k?deerNuzzle(u,k):0;
    float breath=.008f*std::sin(u*(pi*.5f)+k);
    Rot body=rx(run*(.034f+.13f*wave)+.082f*invite-.044f*reply)*rz(.013f*activity*wave);
    V root=j[0]+V{0,-.040f+breath+run*(-.025f+.053f*wave)-.056f*invite,0};
    Rot hoof[4];V ankle[4];
    for(int i=0;i<4;i++){
        int b=3+i*3;hoof[i]=ry(feet[i].yaw-m.yaw)*rx(-feet[i].lift*(.16f+.40f*run));
        ankle[i]=ry(-m.yaw)(feet[i].sole-m.p)*(1/a.scale)+hoof[i]({0,j[b+2].y,0});
        V h=root+body(j[b]-j[0]);float reach=(len(j[b+1]-j[b])+len(j[b+2]-j[b+1]))*.998f;
        float dx=h.x-ankle[i].x,dz=h.z-ankle[i].z;
        root.y-=std::max(0.f,h.y-ankle[i].y-std::sqrt(std::max(.0001f,reach*reach-dx*dx-dz*dz)));
    }
    p.bones[0]=attach(j[0],root,body);
    for(int i=0;i<4;i++){
        int b=3+i*3;
        chain(p,j,b,p.bones[0](j[b]),ankle[i],{0,0,i<2?-1.f:1.f},hoof[i]);
    }
    // A short bow from the leader; the other calf pricks up before following.
    float lean=rub*(.21f+.10f*std::sin((u-(k==1?16.75f:24.80f))*2.8f));
    float neckPitch=.54f*invite-.19f*reply-lean+.16f*run+.060f*run*wave;
    float headPitch=.23f*invite-.14f*reply-.73f*lean-.056f*run*wave;
    float look=.105f*std::sin(u*(pi*.30f)+k)*(1-rub)*(1-graze);
    look+=attention(s.time,s.seed,k)*(1-rub)*(1-graze)*gate(u,10.8f,12.1f,38.2f,39.6f);
    Rot neckBase=body*ry(.4f*look),headBase=body*ry(look);
    float neckDrop=1.91f*graze,faceDrop=(.83f+.022f*std::sin(u*3.2f))*graze;
    if(graze>.5f){
        V base=p.bones[0](j[1]),snout=deerNose(Hind)-j[2];
        auto height=[&](float f){return (base+(neckBase*rx(neckPitch+neckDrop*f))(j[2]-j[1])+
                                              (headBase*rx(headPitch+faceDrop*f))(snout)).y;};
        float target=.054f+.009f*std::sin(3.2f*u);
        if(height(1)<target){
            float lo=0,hi=1;for(int it=0;it<10;it++){float mid=(lo+hi)*.5f;if(height(mid)>target)lo=mid;else hi=mid;}
            neckDrop*=lo;faceDrop*=lo;
        }
    }
    Rot n=neckBase*rx(neckPitch+neckDrop),h=headBase*rx(headPitch+faceDrop);
    p.bones[1]=attach(j[1],p.bones[0](j[1]),n);
    p.bones[2]=attach(j[2],p.bones[1](j[2]),h);
    p.bones[15]=p.bones[2];p.bones[15].offset=p.bones[15].offset+h({0,-.038f*blink(s.time,s.seed,k),0});
    p.bones[16]=attach(j[16],p.bones[0](j[16]),body*rx(-.15f-.52f*run)*ry(.15f*std::sin(pi*u+k)));
    return d;
}
inline void deerCaress(const Scene&s,Draw&mother,const Draw&child,float f){
    const auto&j=rigs[Hind];auto&p=mother.pose;V base=p.bones[0](j[1]);
    V target=localSite(mother,site(child,2,deerNose(Calf))),nose=deerNose(Hind)-j[2];
    V axis=unit(target-base),up=unit(V{0,1,0}-axis*axis.y);
    float l=len(j[2]-j[1]),r=len(nose),dist=std::clamp(len(target-base),std::abs(l-r)+.001f,l+r-.001f);
    float along=(l*l-r*r+dist*dist)/(2*dist);
    V poll=base+axis*along+up*std::sqrt(std::max(0.f,l*l-along*along));
    auto turn=[&](Rot old,V link,V direction){
        V a=unit(old(link));return aim(a,unit(mix(a,unit(direction),f)))*old;
    };
    Rot n=turn(p.bones[1].r,j[2]-j[1],poll-base),h=turn(p.bones[2].r,nose,target-poll);
    p.bones[1]=attach(j[1],base,n);p.bones[2]=attach(j[2],p.bones[1](j[2]),h);
    p.bones[15]=p.bones[2];p.bones[15].offset=p.bones[15].offset+h({0,-.038f*blink(s.time,s.seed,0),0});
}
inline void meadowFamily(const Scene&s,Lane l,std::vector<Draw>&out){
    V origin=s.cam.ground(830,l.y);double clock=visitClock(s.time,s.seed);float u=float(wrap(clock,40));
    auto first=out.size();
    for(int k=0;k<3;k++)out.push_back(meadowDeer(s,actor(s,l,k?Calf:Hind,k),meadowClock(clock,s.seed,k),origin));
    for(int k=1;k<=2;k++){
        float f=deerNuzzle(u,k);
        if(f>0)deerCaress(s,out[first],out[first+k],f);
    }
}
