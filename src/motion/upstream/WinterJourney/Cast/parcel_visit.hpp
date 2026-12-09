// Included inside winter::town, after the two-foot walker and hand solvers.
struct ParcelVisit {
    const Scene& s;V meeting;
    explicit ParcelVisit(const Scene& scene):s(scene),meeting(s.cam.ground(668,499)){}
    Path route(int who,float t)const{
        V mark=meeting+(who?V{-.39f,0,.12f}:V{.38f,0,-.12f});
        V start=s.cam.ground(who?550.f:739.f,who?563.f:465.f);
        AvenueTurn street(s.cam,mark,who?727.f:552.f,who?1:-1);
        float in=curve(t,0,who?6.60f:6.40f),leave=t-(who?18.70f:18.05f);
        float dist=rampIntegral(leave,.88f)*(who?.81f:.74f);
        V pos=mix(start,mark,in)+(street.at(dist)-mark);
        V facing=unit((who?V{.78f,0,-.17f}:V{-.78f,0,.17f}));
        float yaw=yawTo(mark-start);
        yaw+=std::remainder(yawTo(facing)-yaw,2*pi)*curve(t,4.1f,6.4f);
        yaw+=std::remainder(street.yaw(dist)-yaw,2*pi)*curve(leave,-.82f,.75f);
        return {pos,yaw};
    }
    V groundBox(int i)const{return meeting+(i?V{-.265f,0,.24f}:V{.23f,0,.10f});}
    V handover()const{return meeting+V{-.012f,.966f,.20f};}
    Rig body(int who,float t)const{
        auto line=[&](float at){return route(who,at);};
        auto m=line(t);Rig r(who?Claudia:6,m.p,m.yaw);
        float dip=who?curve(t,8.15f,10.08f)*(1-curve(t,10.38f,12.65f)):
                      curve(t,7.95f,10.0f)*(1-curve(t,10.39f,12.56f));
        auto gait=walkStyle(r.id,s.seed,!who);
        float walk=sat(len(line(t+.05f).p-line(t-.05f).p)*11.f),arm=gait.sway*gait.beat(t,walk);
        float thanks=curve(t,14.92f,15.42f)*(1-curve(t,15.78f,16.39f));
        r.begin(r.local(walkSole(line,t,0,gait,.102f)),r.local(walkSole(line,t,1,gait,.102f)),.045f+.70f*dip,
                .08f+.68f*dip+.09f*thanks,.056f*arm,
                .22f*curve(t,6.4f,7.8f)*(1-curve(t,16.7f,18.f))*(who?1.f:-1.f),
                .03f+.46f*dip+.27f*thanks,.6f*arm,walk);
        return r;
    }
    V basket(const Rig& r)const{return r.world((r.shoulder(0)+r.shoulder(1))*.5f+V{0,-.37f,.235f});}
    V drop(int i,float t)const{
        float release=i?6.40f:6.74f;
        V start=basket(body(0,release))+V{0,i?.213f:0,0};V end=groundBox(i);
        float flight=std::sqrt(2*std::max(.01f,start.y)/9.81f),age=std::max(0.f,t-release);
        V pos=mix(start,end,sat(age/flight));
        pos.y=std::max(0.f,start.y-4.905f*age*age);
        if(age>flight)pos.y=.022f*std::sin(pi*sat((age-flight)/.135f));
        return pos;
    }
    std::array<V,2> parcels(const Rig& a,const Rig& b,float t)const{
        V low=basket(a),high=low+V{0,.213f,0};
        auto lifted=[&](int i,const Rig& holder){
            if(t<=10.28f)return groundBox(i);
            if(t>=12.55f)return basket(holder);
            return basket(holder)+(groundBox(i)-basket(body(i,10.28f)))*(1-curve(t,10.28f,12.55f));
        };
        if(t>=6.74f)low=t<8.f?drop(0,t):lifted(0,a);
        if(t>=6.4f){
            high=t<8.f?drop(1,t):lifted(1,b);
            high=mix(high,handover(),curve(t,12.55f,13.80f));
            high=mix(high,low+V{0,.213f,0},curve(t,14.50f,15.68f));
        }
        return {low,high};
    }
    V surface(int who,int k,V center,bool upper,float yaw)const{
        // Grasp opposite Z faces of the actual .36 x .24 x .29 m prop.
        float side=(k?-1.f:1.f)*(who?-1.f:1.f);
        return center+ry(yaw)({0,.082f,side*.145f*(upper?.78f:.88f)});
    }
    V handle(V top,bool helper,int k)const{
        return top+ry(-.12f)({helper?-.1404f:.1404f,.082f,helper?(k?.055f:-.055f):0});
    }
    void hands(Rig& r,int who,float t,const std::array<V,2>& boxes)const{
        float hold=who?0.f:1-curve(t,6.74f,7.23f);
        hold+=curve(t,8.20f,10.05f)*(who?1-curve(t,14.50f,15.30f):1);
        bool take=who||t>=8.f;
        auto gait=walkStyle(r.id,s.seed,!who);
        float beat=gait.arm*gait.beat(t,sat(len(route(who,t+.05f).p-route(who,t-.05f).p)*11.f));
        for(int k=0;k<2;k++){
            V rest=r.walkHand(k,beat);
            V center=who?boxes[1]:boxes[0];
            if(!who&&t>=6.74f&&t<7.24f)center=basket(r);
            if(take&&t<10.28f)center=groundBox(who);
            V grip=surface(who,k,center,who!=0,who?-.12f:0.f);
            if(who||!k){
                float reach=curve(t,12.55f,13.80f)*(who?1.f:1-curve(t,15.68f,16.35f));
                grip=mix(grip,handle(boxes[1],who!=0,k),reach);
            }
            V aim=mix(rest,r.local(grip),sat(hold));
            if(who&&!k)aim=mix(aim,r.shoulder(0)+V{.19f,.113f+.022f*std::sin(t*7),.138f},curve(t,15.24f,15.94f)*(1-curve(t,16.94f,17.65f)));
            r.palm(k,aim);
        }
    }
    void draw(std::vector<Draw>& out)const{
        float t=float(s.time);
        if(t>44.f)return; // Both have walked off the prepared view.
        auto a=body(0,t),b=body(1,t);auto p=parcels(a,b,t);
        hands(a,0,t,p);hands(b,1,t,p);a.emit(out);b.emit(out);
        prop(out,16,p[0],.88f);prop(out,16,p[1],.78f,-.12f);
    }
};
