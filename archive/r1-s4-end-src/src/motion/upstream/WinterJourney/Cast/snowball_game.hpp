#pragma once
// Included in winter::town, after the cast rig and its planted-step solver.
namespace snow_game {
constexpr float exchange=4.5f,ballSize=.85f,gravity=9.81f;
struct Patch {Story story;int plate;float x,y,size,inset=0,heading=0,doorPixels=0;};
constexpr Patch meadow{Story::Snowballs,29,660,490,1};
constexpr Patch brick{Story::Village,31,916,562,1};
constexpr float yardStart=55.f;
constexpr Patch cameos[]={
    // The narrow foreground shelf runs IN FRONT OF the hearth, elves and
    // snowman. Correct the nearer depth for the original apparent child size.
    {Story::Snowman,4,720,562,254.f/287.f,.46f},
    {Story::Cutter,26,272,420,.51f},
    // At x618 the photographed red door spans rows 231..259. Turn this
    // court diagonally along its narrow snow lane rather than widening it.
    {Story::Quiet,3,636,337,1,0,1.22f,28}
};
struct Pitch {
    V center;float size;uint32_t key;float inset=0,heading=0;bool yard=false,frontShelf=false;
    V place(V local)const{return center+ry(heading)(local*size);}
};
inline Pitch yardPitch(V snowman,uint32_t seed){
    return {snowman+V{-2.33f,0,.81f},1,hash(seed^0xd1b54a35u),0,0,true};
}
inline Pitch pitch(const Scene& s,const Patch& p){
    auto ground=s.cam.ground(p.x,p.y);
    if(p.plate==brick.plate)return yardPitch(ground,s.seed);
    // 1.28 bind metres is the measured upright posed hat-to-sole height of
    // these two rigs (not their joint height). Solve the photographic projection.
    float size=p.doorPixels?p.doorPixels*(-ground.z)/(s.cam.focal*1.28f):p.size;
    return {ground,size,hash(s.seed^0xd1b54a35u),p.inset,p.heading,false,p.plate==4};
}
inline const Patch* invited(const Scene& s){
    for(const auto& p:cameos)if(s.plate==p.plate&&s.story==p.story&&hash(s.seed^(p.plate*0x9e3779b9u))%4==0)return &p;
    return nullptr;
}
inline const Patch* activeCourt(const Scene& s){
    if(s.story==brick.story&&s.plate==brick.plate)return s.time>=yardStart?&brick:nullptr;
    return s.story==meadow.story&&s.plate==meadow.plate?&meadow:invited(s);
}
inline double offset(const Scene& s){return s.story==brick.story?-yardStart:s.story==meadow.story?0.:.25*(s.seed%46);}
inline float envelope(float t,float a,float b,float c,float d){return curve(t,a,b)*(1-curve(t,c,d));}
inline float fraction(double x){return float(x-std::floor(x));}
inline float byte01(uint32_t bits,int shift){return ((bits>>shift)&255)/255.f;}
inline int shooter(const Pitch& g,int64_t n){
    uint32_t i=uint32_t(n);return int((i^hash(g.key+(i>>1)*0x9e3779b9u))&1);
}
inline int throwHand(const Pitch& g,int64_t n){return hash(g.key+uint32_t(n)*0x86b54fa3u)>>31;}
enum class Flourish {Cheer,Peek,Heel};
struct Beat {int who;bool caught;float release,toMark,dodge;int hand,receive;bool underarm;Flourish play;};
inline Beat beat(const Pitch& g,int64_t n){
    auto h=hash(g.key^uint32_t(n)*0xe21e1ac3u);int who=shooter(g,n);
    auto style=hash(h^0x7d155eafu);bool underarm=(style&7)==0;
    return {who,(!g.yard||n>0)&&shooter(g,n+1)!=who&&h%4==0,1.78f+1.04f*byte01(h,0),
        .46f+.09f*byte01(h,8)+(underarm?.105f:0),g.frontShelf?.415f+.032f*byte01(h,16):.43f+.10f*byte01(h,16),
        throwHand(g,n),throwHand(g,n+1),underarm,Flourish((style>>8)%3)};
}
struct FeetClock {float loop,phase,step,stepPhase,side,epoch;};
enum class Response{Cut,Retreat,Duck,Stumble,Fall};
struct Shoe {V sole;float heading;};
struct Break {
    Response kind;float run,hesitate,escape,side,release,toMark;int target;
    void add(float t,V& p,float& yaw)const{
        if(kind!=Response::Retreat&&kind!=Response::Stumble&&kind!=Response::Fall)return;
        float d=t-release;
        float kick=envelope(d,-.16f+hesitate,.33f,.98f,1.61f);
        // After the close pass, run several support steps and linger outside.
        // The gentle return can continue into the following slot; compressing
        // it to fit the throw interval would force a long planted-leg slide.
        float dash=envelope(d,toMark+.21f,toMark+1.00f,1.68f,exchange-release+.76f);
        float distance=kind==Response::Retreat?run:kind==Response::Stumble?.49f:.32f;
        p.x+=side*(.053f*kick+distance*dash);
        p.z+=escape*.12f*dash;
        yaw+=side*escape*(kind==Response::Retreat?.44f:.27f)*dash;
    }
};
struct Rally {
    Pitch g;int64_t n;Beat b;bool carried;FeetClock feet[2];V set,mark;float escape,aimYaw;
    Response reaction;Break now,previous;
    Rally(const Pitch& p,int64_t i):Rally(p,i,beat(p,i)){}
    Rally(const Pitch& p,int64_t i,Beat event):g(p),n(i),b(event),carried(beat(g,n-1).caught){
        for(int k=0;k<2;k++){
            auto h=hash(g.key+0x664790b5u*(k+1));
            float loop=4.8f+1.63f*k+1.3f*byte01(h,8),step=.385f+.038f*k+.023f*byte01(h,16);
            double t=n*double(exchange);
            feet[k]={loop,fraction(t/loop+byte01(h,0)),step,fraction(t/step+byte01(h,24)),
                (g.yard?k:((g.key^k)&1))?1.f:-1.f,byte01(h,24)};
        }
        set=roam(b.who,b.release);mark=roam(1-b.who,b.release);
        aimYaw=yawTo(mark-set);
        auto response=[&](int64_t j,Beat b,V m){
            auto h=hash(g.key^uint32_t(j)*0xf0243d57u^uint32_t(2-b.who)*0x9a71d683u);int pick=h%16;
            auto kind=b.caught||pick<3?Response::Cut:pick<9?Response::Retreat:pick<12?Response::Duck:
                pick<15?Response::Stumble:Response::Fall;
            float out=m.z>.19f?-1.f:m.z<-.19f?1.f:((hash(g.key+uint32_t(j))&4)?1.f:-1.f);
            if(g.yard)out=m.z<-.10f?1.f:-1.f;
            if(g.frontShelf)out=1;
            return Break{kind,(g.yard?.46f:.56f)+(g.yard?.10f:.25f)*byte01(h,8),.11f*byte01(h,16),out,feet[1-b.who].side,b.release,b.toMark,1-b.who};
        };
        now=response(n,b,mark);reaction=now.kind;escape=now.escape;
        auto pb=beat(g,n-1);previous=response(n-1,pb,roam(1-pb.who,pb.release-exchange));
    }
    // Separate child clocks continue underneath the throw. A checks inward,
    // B lingers wide; there is no paired switch of ends or shared run ramp.
    V roam(int k,float t)const{
        auto& f=feet[k];float u=fraction(f.phase+t/f.loop);
        float in=envelope(u,.01f,.25f,.38f,.73f);
        float hook=envelope(u,.035f,.22f,.26f,.46f)-envelope(u,.48f,.67f,.72f,.97f);
        if(g.yard)return {f.side*(k?1.03f-.19f*in:1.17f-.30f*in),0,f.side*(.08f+.16f*hook)};
        if(g.frontShelf)return {f.side*(1.69f-.75f*in-g.inset*(1-in)),0,f.side<0?.255f-.027f*hook:.068f*hook};
        return {f.side*(1.69f-.75f*in-g.inset*(1-in)),0,f.side*(.15f+(.34f+.08f*k)*hook)};
    }
    float phase(int k,float t,int h=0)const{return fraction(feet[k].stepPhase+t/feet[k].step+.5f*h);}
    Path path(int k,float t)const{
        // Foot strike targets may fall outside this event even on a random seek.
        if(t<0)return Rally(g,n-1).path(k,t+exchange);
        if(t>=exchange)return Rally(g,n+1).path(k,t-exchange);
        float d=t-b.release,side=feet[k].side;V p=roam(k,t);
        float yaw=-side*(1.42f+.11f*(p.z*side));
        if(k==b.who){
            float plant=envelope(d,-1.65f,-1.15f,.19f,.94f);
            p=mix(p,set,plant);
            p.x+=side*(.10f*envelope(d,-.67f,-.29f,-.20f,.02f)-.12f*envelope(d,-.22f,.07f,.24f,.75f));
            yaw+=std::remainder(aimYaw-yaw,2*pi)*plant;
        }else{
            float brace=envelope(d,-.86f,-.35f,.60f,1.40f);
            p=mix(p,mark,brace);
            float fake=envelope(d,-.91f,-.55f,-.49f,-.18f);
            float evade=envelope(d,-.17f,b.toMark-.025f,b.toMark+(b.caught?.11f:.22f),1.38f);
            p.z+=escape*((b.caught?.095f:b.dodge)*evade-(g.frontShelf?.042f:.10f)*fake);
            // In the brick photograph the ball carries across screen. Cut
            // inside its old mark, leaving the grounded puff outside the boots.
            p.x+=side*(b.caught?-.065f:g.yard?-.105f:.095f)*evade;
            float face=aimYaw+pi;
            yaw+=std::remainder(face-yaw,2*pi)*brace+.19f*escape*side*evade;
            now.add(t,p,yaw);
        }
        if(k==previous.target&&t<.77f&&(!g.yard||n>0))previous.add(t+exchange,p,yaw);
        if(g.yard&&n<=0){
            // The builders arrive at these marks on foot; no negative-time
            // opponent, gather or flight is inherited from an imaginary turn.
            V entry{k?1.28f:-1.03f,0,k?.23f:-.09f};
            float f=n<0?0:curve(t,.20f,.86f);
            p=mix(entry,p,f);float face=yawTo(V{-side*2.31f,0,-side*.32f});
            yaw=face+std::remainder(yaw-face,2*pi)*f;
        }
        return {g.place(p),yaw+g.heading};
    }
    std::array<Shoe,2> shoes(int k,float t)const{
        const auto& clock=feet[k];float u0=phase(k,t);
        int first=u0>=.5f?0:1;float firstPhase=first?u0+.5f:u0,half=.5f*clock.step;
        float at=t+(.28f-firstPhase)*clock.step;Path marks[6];
        for(int i=0;i<6;i++)marks[i]=path(k,at+(i-1)*half);
        auto foot=[&](int h){
            float u=h==first?firstPhase:firstPhase-.5f;int i=h==first?1:2;
            auto stamp=[&](int j){
                auto p=marks[j];Rot turn=ry(p.yaw);float side=h?-1.f:1.f;
                // For a lateral cut, place the outside boot a little wider on
                // the snow. Adjacent opposite-foot strikes must have separate
                // lanes even while the pelvis crosses the old planted mark.
                V axis=turn.x*side;
                float spread=std::max({0.f,dot(marks[j-1].p-p.p,axis),dot(marks[j+1].p-p.p,axis)});
                float wide=g.yard?(k?.163f:.144f):.145f,fore=g.yard?(k?-.052f:.050f):.065f;
                return p.p+axis*(wide*g.size+.54f*spread)+turn.z*(side*fore*g.size);
            };
            auto a=stamp(i),z=stamp(i+2);float v=sat((u-.56f)/.44f),arc=std::sin(pi*v);
            V p=mix(a,z,ease(v));p.y=std::min(.105f*g.size,.28f*len(z-a))*arc*arc;
            float yaw=marks[i].yaw+std::remainder(marks[i+2].yaw-marks[i].yaw,2*pi)*ease(v);
            if(k==b.who&&b.play==Flourish::Heel&&h==b.hand){
                // A backwards heel flick on the swing foot, not an airborne
                // pelvis pasted on top of two static snow prints.
                float flick=flourish(t)*arc*arc*g.size;
                p=p+ry(yaw)(V{0,.23f,-.15f}*flick);
            }
            return Shoe{p,yaw};
        };
        return {foot(0),foot(1)};
    }
    float flourish(float t)const{
        float d=t-b.release;
        return envelope(d,.42f,.77f,1.16f,1.54f);
    }
    Rig player(int k,float t)const{
        bool attack=k==b.who;float d=t-b.release;auto here=path(k,t);
        Rig r(k,here.p,here.yaw,g.size);
        float speed=sat(len(path(k,t+.018f).p-path(k,t-.018f).p)/(.036f*g.size*1.45f));
        float pump=speed*std::sin(2*pi*phase(k,t));
        auto shoe=shoes(k,t);
        float scoop=attack&&!carried?envelope(d,-1.64f,-1.27f,-1.13f,-.75f):0;
        float load=attack?envelope(d,-.68f,-.31f,-.105f,.05f):0;
        float snap=attack?envelope(d,-.105f,.05f,.14f,.51f):0;
        float crossBody=attack?envelope(d,.08f,.30f,.41f,.84f):0;
        float dodge=!attack&&!b.caught?envelope(d,-.16f,.31f,.52f,1.03f):0;
        float reach=!attack&&b.caught?envelope(d,-.08f,b.toMark-.08f,b.toMark,b.toMark+.24f):0;
        float give=!attack&&b.caught?envelope(d,b.toMark,b.toMark+.19f,b.toMark+.28f,b.toMark+.52f):0;
        float hold=attack?(carried?1.f:curve(d,-1.13f,-.76f))*(1-curve(d,-.66f,-.31f)):
            b.caught?curve(d,b.toMark,b.toMark+.22f):0;
        float duck=reaction==Response::Duck?dodge:0;
        float trip=(!attack&&reaction==Response::Stumble)?envelope(d,b.toMark-.035f,b.toMark+.24f,b.toMark+.31f,b.toMark+.78f):0;
        float fall=(!attack&&reaction==Response::Fall)?envelope(d,b.toMark+.015f,b.toMark+.37f,b.toMark+.63f,b.toMark+1.03f):0;
        float tilt=feet[k].side*escape*dodge;
        float play=attack?flourish(t):0,handed=b.hand?-1.f:1.f;
        float peek=b.play==Flourish::Peek?play:0,heel=b.play==Flourish::Heel?play:0;
        float squat=.037f+.303f*scoop+.19f*dodge+.08f*duck+.049f*load+.036f*speed+.11f*trip;
        r.begin(r.local(shoe[0].sole),r.local(shoe[1].sole),mix(squat,.25f,fall),
                mix(.075f+1.68f*scoop+.48f*dodge+.30f*duck+.13f*speed+.17f*crossBody+.71f*trip+.22f*peek+.13f*heel,-1.03f,fall),
                handed*(.76f*load-.48f*snap-.62f*crossBody)-.11f*pump,handed*(.20f*load-.13f*snap)-.075f*pump+.38f*peek,
                .66f*scoop+.19f*dodge-.13f*reach+.42f*fall+.17f*peek,.59f*pump+3.f*tilt+handed*1.35f*heel+feet[k].side*(2.5f*trip+3.f*fall));
        if(fall>0){
            // A backward slip lands on the seat, boots out front. Merely
            // pitching the torso forward read as another snowball scoop.
            const auto& j=joints[k];auto& bones=r.pose.bones;V hip=(j[3]+j[9])*.5f;
            V seat=r.local((shoe[0].sole+shoe[1].sole)*.5f)+V{.018f*feet[k].side,0,-.32f};
            seat.y=.096f;V shift=(seat-bones[0](hip))*fall;
            for(int part:{0,1,2,15,16})bones[part].offset=bones[part].offset+shift;
            for(int h=0;h<2;h++){
                int f=3+6*h;
                r.chain(f,bones[0](j[f]),r.local(shoe[h].sole)-(j[17+h]-j[f+2]),{h?-.08f:.08f,2.4f*fall,1},false);
                r.soles[h]=r.world(bones[f+2](j[17+h]));
            }
        }
        for(int h=0;h<2;h++){
            // Hold the sole's heading as well as its centre during support.
            r.pose.bones[5+6*h]=attach(joints[k][17+h],r.local(r.soles[h]),ry(shoe[h].heading-here.yaw));
            float side=h?-1.f:1.f;V sh=r.shoulder(h),hand=r.rest(h,side*.18f*pump)+V{0,.08f*speed,0};
            hand=mix(hand,{sh.x*.69f,.052f,sh.z+.02f},scoop);
            hand=mix(hand,sh+V{-side*.07f,-.18f,.18f},hold*(h==(attack?b.hand:b.receive)?1.f:.60f));
            hand=mix(hand,sh+V{-side*.09f,.04f,.29f},reach);
            hand=mix(hand,sh+V{-side*.06f,-.14f,.115f},give);
            hand=mix(hand,sh+V{side*.135f,.095f,.095f},dodge*(h?.92f:.71f));
            hand=mix(hand,sh+V{side*.22f,.01f,h?.03f:.27f},trip);
            hand=mix(hand,h?sh+V{side*.135f,.055f,.14f}:V{sh.x+side*.05f,.046f,sh.z-.045f},fall);
            if(h==b.hand){
                // During the short forward stroke interpolate directly FROM the
                // loaded hand (not from rest); let the mitten pass the release.
                float throwing=attack?envelope(d,-.68f,-.31f,.14f,.51f):0;
                V stroke=mix(b.underarm?V{side*.10f,-.28f,-.16f}:V{side*.085f,.14f,-.215f},
                    b.underarm?V{-side*.02f,.10f,.34f}:V{-side*.03f,.18f,.37f},curve(d,-.105f,.05f));
                hand=mix(hand,sh+stroke,throwing);
                hand=mix(hand,sh+V{-side*.16f,-.095f,.225f},crossBody);
            }else{
                hand=mix(hand,sh+V{side*.04f,.015f,.28f},load);
                hand=mix(hand,sh+V{side*.14f,-.12f,-.13f},snap);
            }
            if(play>0){
                V goal;
                if(b.play==Flourish::Cheer){
                    float bounce=.5f+.5f*std::cos((d-.84f)*14.f);
                    goal=sh+V{side*(.21f-.065f*bounce),.20f+.15f*bounce,.035f};
                }else if(b.play==Flourish::Peek){
                    V face=r.pose.bones[2](joints[k][2]+V{side*.063f,.088f,.155f});
                    goal=face+V{side*.11f*curve(d,.94f,1.13f)*(h==b.hand),0,0};
                }else goal=sh+V{side*.33f,h==b.hand?.01f:.12f,.06f};
                hand=mix(hand,goal,play);
            }
            r.palm(h,hand);
        }
        return r;
    }
};
inline Path track(const Pitch& g,int k,int64_t n,float t){return Rally(g,n).path(k,t);}
inline Rig player(const Pitch& g,int k,int64_t n,float t){return Rally(g,n).player(k,t);}
struct Flight {
    V start,velocity;float down,duration;
    V at(float t)const{return start+velocity*t-V{0,.5f*down*t*t,0};}
};
inline Flight flight(const Rally& a){
    auto b=a.b;float t=b.toMark,g=gravity*a.g.size;
    V start=a.player(b.who,b.release).tip[b.hand];
    // Misses pass THROUGH the original lower-coat mark; gravity carries the
    // same ball past the ducking child. There is no homing or ground-target lob.
    V mark=b.caught?a.player(1-b.who,b.release+t).tip[b.receive]:a.g.place(a.mark+V{0,.65f,0});
    V v=(mark-start)*(1/t)+V{0,.5f*g*t,0};
    float contact=.064f*ballSize*a.g.size;
    float end=b.caught?t:(v.y+std::sqrt(v.y*v.y+2*g*(start.y-contact)))/g;
    return {start,v,g,end};
}
inline V landing(const Pitch& g,int64_t n,const Beat& b){
    auto f=flight(Rally(g,n,b));return f.at(f.duration);
}
inline void draw(const Pitch& g,double clock,std::vector<Draw>& out){
    int64_t n=int64_t(std::floor(clock/exchange));float t=float(clock-n*double(exchange));
    Rally a(g,n);auto b=a.b;float d=t-b.release;auto left=a.player(0,t),right=a.player(1,t);
    left.emit(out);right.emit(out);auto ball=[&](V p,float size){prop(out,9,p,size*ballSize*g.size);};
    if(d<0){
        float size=a.carried?1.f:curve(d,-1.28f,-1.04f);
        if(size>.001f)ball((b.who?right:left).tip[b.hand],size);
    }else if(b.caught&&d>=b.toMark)ball((b.who?left:right).tip[b.receive],1);
    else if(d<1.30f){
        auto f=flight(a);
        if(d<f.duration)ball(f.at(d),1);
        else if(!b.caught&&d<f.duration+.32f){
            float u=(d-f.duration)/.32f;V p=f.at(f.duration);p.y=0;
            auto& powder=prop(out,18,p,g.size*(.23f+.94f*curve(u,0,.86f)),float(g.key%179));
            powder.opacity=1-ease(u);powder.shadow=false;
        }
    }
}
}
inline void snowballs(const Scene& s,std::vector<Draw>& out){
    if(s.story==Story::Snowballs&&s.plate==29)snow_game::draw(snow_game::pitch(s,snow_game::meadow),s.time,out);
}
inline void backgroundSnowballs(const Scene& s,std::vector<Draw>& out){
    if(auto p=snow_game::invited(s))snow_game::draw(snow_game::pitch(s,*p),s.time+snow_game::offset(s),out);
}
