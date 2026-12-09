// The two Cathedral props are solid only on their finite, yawed picture
// planes. Use those planes' own tangents; a constant world-Z offset is not
// a near/far lane when the east tree faces obliquely toward the lens.
inline V treeFloor(const PhotoTree& t,float sideways,float depth){
    return t.pose.world+ry(t.pose.yaw)({sideways,0,depth});
}
inline Mark placingRoute(const Camera& cam,double time){
    auto east=cathedralTree(cam,0),west=cathedralTree(cam,1);
    V first=treeFloor(east,-.30f,-.765f),second=treeFloor(west,.71f,.685f);
    V entry=treeFloor(east,3.8f,-1.05f),turnOut=treeFloor(east,2.12f,-.89f);
    V nearEdge{5.35f,0,-6.23f},apron{1.18f,0,-6.97f};
    struct Cue{float t;V p;float yaw;};
    float towardWest=east.pose.yaw-pi*.5f;
    Cue marks[]={{0,entry,towardWest},{6.7f,treeFloor(east,-.28f,-.87f),towardWest},{8,first,east.pose.yaw-.54f},
        {12.1f,first,east.pose.yaw-.54f},{13.1f,treeFloor(east,-.28f,-.88f),1.13f},
        {14.95f,turnOut,.77f},{16.85f,nearEdge,-1.61f},
        {21.8f,second,-.84f},{26.8f,second,-.84f},
        {28.5f,treeFloor(west,.78f,1.35f),1.23f},
        {31.3f,apron,1.46f},{40,nearEdge,1.43f}};
    size_t i=1;while(i+1<std::size(marks)&&time>marks[i].t)++i;
    auto a=marks[i-1],b=marks[i];float f=ease(float((time-a.t)/(b.t-a.t)));
    return {mix(a.p,b.p,f),a.yaw+std::remainder(b.yaw-a.yaw,2*pi)*f};
}
inline Mark forestCrossing(const Scene&s,const Actor&a,float u){
    if(s.plate==4){
        auto tree=cathedralTree(s.cam,0);
        float stagger=a.ordinal==1?-.10f:a.ordinal==2?.10f:0;
        float back=-.98f+stagger,front=.75f+stagger,r=(front-back)*.5f;
        constexpr float edge=4.35f,pivot=-2.62f;
        float straight=edge-pivot,dist=u*(2*straight+pi*r);
        float x=edge-dist,z=back,turn=0;
        if(dist>straight){
            turn=std::min(pi,(dist-straight)/r);
            x=pivot-r*std::sin(turn)+std::max(0.f,dist-straight-pi*r);
            z=back+r*(1-std::cos(turn));
        }
        return {treeFloor(tree,x,z),tree.pose.yaw-pi*.5f+turn};
    }
    float side=s.seed&1?1.f:-1.f;
    auto path=[&](float v){
        float x=640+side*(2*v-1)*1060;
        float row;
        if(s.plate==2){
            // Both prints of the cabin have an immovable photographed stump.
            auto tree=cabinTree(s.cam);
            float along=(x-731)*(-tree.pose.world.z/s.cam.focal);
            float q=(x-449.f)/107.f,detour=std::exp(-q*q);
            V p=treeFloor(tree,along,((s.seed&2)?.65f:-.75f)+.10f*detour);
            float outside=ease((std::abs(x-731)-195.f)/180.f);
            float px=s.cam.project(p).x;
            // Give the adult's antlers room to clear the edge before the visit starts.
            float pad=75.f*ease(std::max(-px,px-1280.f)/180.f);
            return mix(p,s.cam.ground(px+(px<0?-pad:pad),577.f+11*detour),outside);
        }else{
            // Both prints of this meadow are callable. A distant lane is
            // safe for either pair even when the host moved them for a rally.
            row=435.f+4.f*std::sin(v*pi);
        }
        row+=a.ordinal==1?-3.f:a.ordinal==2?3.f:0.f;
        return s.cam.ground(x,row);
    };
    auto p=path(u),d=path(u+.0003f)-path(u-.0003f);
    return {p,std::atan2(d.x,d.z)};
}
inline Mark forestLoop(const Scene&s,const Actor&a,double angle,float frontRow=575.f,float backRow=448.f){
    auto path=[&](double th){
        // A long circuit round BOTH trees. Change depth around the open
        // outer ends, rather than threading a torso through the east card.
        float sn=float(std::sin(th)),cs=float(std::cos(th));
        float x=653+527*sn;
        float row=mix(backRow,frontRow,ease((cs+.39f)/.78f));
        row+=a.ordinal==1?-4.f:a.ordinal==2?3.f:0;
        return s.cam.ground(x,row);
    };
    auto p=path(angle),d=path(angle+.001)-path(angle-.001);
    // At the outermost marks the path moves in Z, not in place.
    return {p,std::atan2(d.x,d.z)};
}
inline Mark meadowPlacingRoute(const Scene&s,const Actor&a,double time){
    constexpr float join=32.4f,angle=.32f;
    if(!s.crossing&&time>=join){
        // Ease out from the last mark into the usual large front/back snow circuit.
        return forestLoop(s,a,angle+.101*rampIntegral(float(time-join),1.25f),584,431);
    }
    const auto& c=s.cam;
    const bool guest=s.crossing;
    auto east=meadowTree(c,0,false),west=meadowTree(c,1,false);
    V first=guest?treeFloor(east,-.44f,-1.04f):treeFloor(east,-.34f,-.64f);
    V second=guest?treeFloor(west,.70f,.76f):treeFloor(west,.49f,.69f);
    V entry=c.ground((guest?1485.f:1235.f)+44.f*(hash01(s.seed^257)-.5f),guest?433.f:468.f);
    struct Cue{float t;V p;float yaw;};
    float reachEast=east.pose.yaw-(guest?1.14f:.49f),reachWest=west.pose.yaw-.97f;
    Mark startLoop=forestLoop(s,a,angle,584,431);
    // The full-size guest keeps its shoulder toward the rear sapling and
    // reaches from the far side of the resident sow's entire roaming lane.
    Cue marks[]={{0,entry,-1.55f},{guest?4.65f:0.f,guest?c.ground(974,431):entry,guest?-.98f:-1.55f},
        {6.7f,guest?treeFloor(east,-.44f,-1.16f):treeFloor(east,-.33f,-.79f),-1.47f},
        {8.f,first,reachEast},{12.25f,first,reachEast},
        {13.55f,guest?treeFloor(east,-.76f,-1.19f):treeFloor(east,-.56f,-.84f),-1.50f},
        {15.65f,guest?c.ground(758,457):c.ground(797,470),-.53f},
        {19.05f,c.ground(guest?759.f:789.f,582),-.84f},
        {21.5f,second,reachWest},{26.8f,second,reachWest},
        {28.9f,treeFloor(west,guest?.44f:.67f,.90f),guest?-1.49f:1.04f},
        {join,guest?c.ground(319,577):startLoop.p,guest?-1.56f:startLoop.yaw},
        {40.f,c.ground(-250,574),-1.59f}};
    size_t i=guest?1:2;while(i+1<std::size(marks)&&time>marks[i].t)++i;
    auto x=marks[i-1],y=marks[i];float f=ease(float((time-x.t)/(y.t-x.t)));
    return {mix(x.p,y.p,f),x.yaw+std::remainder(y.yaw-x.yaw,2*pi)*f};
}
