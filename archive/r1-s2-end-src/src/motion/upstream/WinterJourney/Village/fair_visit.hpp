// Included inside village_pose. All cues are functions of the card's forward clock.
struct FairRound {
    float t;uint32_t key;bool busy;int side;
    explicit FairRound(const Scene& s){
        double clock=std::max(0.,s.time),round=std::floor(clock/84.);
        t=float(clock-84.*round);
        auto n=uint32_t(std::fmod(round,4294967296.));
        key=shuffleKey(s.seed+0x9e3779b9u*n);
        busy=((shuffleKey(s.seed)^n)&1)!=0;side=key&4?1:-1;
    }
    float sale(int i)const{return 14.f+i*(busy?13.f:21.f);}
    unsigned model(int i)const{
        constexpr unsigned ids[]={village_art::Guest,PineBuyer,DriverActor};
        return ids[((key>>5)%3+i*(key&2?2:1))%3];
    }
};
inline float faceTurn(float a,float b,float u){return a+std::remainder(b-a,2*pi)*u;}
struct FairPath {
    V pos;float yaw,stride=0;
    void leg(float t,float a,float b,V from,V to,float nextYaw){
        if(t<a)return;
        V v=to-from;float dir=std::atan2(v.x,v.z),u=sat((t-a)/(b-a));
        // The middle of a crossing keeps its walking speed, not an eased sprint.
        constexpr float r=.14f;
        float progress=u<r?u*u/(2*r):u>1-r?1-r-(1-u)*(1-u)/(2*r):u-r*.5f;
        pos=mix(from,to,progress/(1-r));
        stride=std::min({1.f,u/r,(1-u)/r});
        yaw=faceTurn(faceTurn(yaw,dir,beat(u,0,.19f)),nextYaw,beat(u,.80f,1));
    }
    void road(float t,float a,float b,const AvenueTurn& road,bool arriving,float lastYaw){
        if(t<a)return;
        float u=sat((t-a)/(b-a)),r=.12f;
        float progress=(u<r?u*u/(2*r):u>1-r?1-r-(1-u)*(1-u)/(2*r):u-r*.5f)/(1-r);
        float at=road.total*(arriving?1-progress:progress);pos=road.at(at);
        stride=std::min({1.f,u/r,(1-u)/r});
        float direction=road.yaw(at)+(arriving?pi:0.f);
        yaw=faceTurn(faceTurn(yaw,direction,beat(u,0,.12f)),lastYaw,beat(u,.85f,1));
    }
};
struct Customer {
    Draw d;float age,enter,end;
};
inline Customer customer(const Scene& s,V c,const FairRound& r,int i){
    float sale=r.sale(i),t=r.t;
    int side=r.busy?(i==0?-r.side:r.side):r.side*(i==1?-1:1);
    V stop=c+V{.67f,0,.32f},wait1=stop+V{r.side*.63f,0,1.33f},wait2=stop+V{r.side*1.23f,0,2.38f};
    // Depart via a separate foreground aisle, not back through the waiting people.
    // On staggered quiet sales the following customer arrives from the
    // other end. Return to this buyer's own side instead of meeting them head-on.
    int exitSide=r.busy?-r.side:side;
    V entryMark=r.busy&&i?(i==1?wait1:wait2):stop;
    AvenueTurn inbound(s.cam,entryMark,side>0?822.f:498.f,side);
    AvenueTurn outbound(s.cam,stop,exitSide>0?915.f:413.f,exitSide);
    float start=r.busy?(i==0?0.f:i==1?1.8f:4.7f):sale-14.f,end=sale+22.f;
    constexpr float atCounter=-1.99f;
    float facing=std::atan2(-r.side*.63f,-1.33f);
    auto route=[&](float at){
        FairPath p{inbound.edge,inbound.yaw(inbound.total)+pi};
        if(r.busy&&i){
            p.road(at,start,i==1?15.4f:18.7f,inbound,true,facing);
            if(i==2)p.leg(at,sale-14.9f,sale-12.5f,wait2,wait1,facing);
            p.leg(at,sale-3.10f,sale,wait1,stop,atCounter);
        }else p.road(at,start,sale,inbound,true,atCounter);
        p.yaw=faceTurn(p.yaw,outbound.yaw(0),beat(at,sale+6.04f,sale+7.13f));
        p.road(at,sale+7.13f,end,outbound,false,outbound.yaw(outbound.total));
        return p;
    };
    auto gait=postcard_walk::style(postcard_walk::Kind::Adult,r.model(i),r.key);
    auto path=route(t);
    Draw d=actor(r.model(i),path.pos,path.yaw,{0,-.071f+.0045f*path.stride*std::cos(4*pi*gait.cycles(t)),0},
                 .052f,.05f*std::sin(t*.72f+i),t);
    auto mark=[&](float at,int k){auto p=route(at);return p.pos+ry(p.yaw)({k?-.135f:.135f,0,.058f});};
    walking(d,t,path.stride,gait,mark,gait.lift);
    return {d,t-sale,start,end};
}
inline void fairVisit(const Scene& s,V c,std::vector<Draw>& o){
    FairRound r(s);int active=0;
    for(int i=1;i<3;i++)if(r.t>=r.sale(i))active=i;
    float a=r.t-r.sale(active);
    V coin=c+V{.277f,1.166f,.048f},offer=c+V{.272f,1.265f,.058f};
    V till=c+V{.390f,1.079f,-.170f},rest=c+V{.227f,1.201f,-.061f};
    V stock=c+V{.206f,.981f,-.484f},high=stock+V{0,.353f,0};
    V sellerCoin={-.020f,0,0},buyerCoin={.020f,0,0};
    V sellerLoop={0,.009f,-.027f},buyerLoop={0,.009f,.027f};
    Draw clerk=actor(Clerk,c+V{-.10f,0,-.265f},.97f,{0,-.038f,0},.10f,.13f*std::sin(r.t*.74f),r.t);
    V home=grip(clerk,0),hand=mix(home,coin+sellerCoin,beat(a,.22f,1.30f));
    hand=mix(hand,till+sellerCoin,beat(a,1.82f,2.68f));
    hand=mix(hand,rest+sellerLoop,beat(a,2.98f,3.83f));
    hand=mix(hand,offer+sellerLoop,beat(a,4.14f,5.08f));
    hand=mix(hand,high+sellerLoop,beat(a,5.80f,6.53f));
    hand=mix(hand,stock+sellerLoop,beat(a,6.54f,7.02f));
    hand=mix(hand,high+sellerLoop,beat(a,7.21f,7.96f));
    hand=mix(hand,rest+V{0,.132f,0}+sellerLoop,beat(a,8.0f,8.67f));
    hand=mix(hand,rest+sellerLoop,beat(a,8.68f,9.24f));
    hand=mix(hand,home,beat(a,9.52f,10.48f));
    arm(clerk,0,local(clerk,hand));o.push_back(clerk);
    if(a<3.97f||a>=9.38f)solid(o,Bag,rest);
    else if(a<5.46f||a>=7.08f)solid(o,Bag,grip(clerk,0)-sellerLoop);
    if(a>=1.55f&&a<3.12f){
        V pin=grip(clerk,0)-sellerCoin;
        if(a>=2.83f)pin=till+V{0,-.096f*beat(a,2.83f,3.12f),0};
        solid(o,Coin,pin);
    }
    for(int i=0;i<3;i++){
        auto person=customer(s,c,r,i);auto& d=person.d;float u=person.age;
        if(r.t<person.enter||r.t>=person.end)continue;
        V idle=grip(d,0);
        V pay=mix(idle,coin+buyerCoin,beat(u,0,1.22f)*(1-beat(u,1.84f,2.75f)));
        V carrying=idle+ry(d.pose.yaw)({.088f,.047f,.045f});
        pay=mix(pay,offer+buyerLoop,beat(u,4.20f,5.12f));
        pay=mix(pay,carrying,beat(u,5.80f,6.92f));
        arm(d,0,local(d,pay));o.push_back(d);
        if(u<1.55f)solid(o,Coin,grip(d,0)-buyerCoin);
        if(u>=5.46f){
            float yaw=faceTurn(0,d.pose.yaw,beat(u,5.80f,7.13f));
            solid(o,Bag,grip(d,0)-ry(yaw)(buyerLoop),yaw);
        }
    }
}
