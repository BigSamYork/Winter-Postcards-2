#pragma once
#include "../show_types.hpp"
#include "../Street/avenue.hpp"
#include "../Cast/walk_style.hpp"
#include "Build/models.inc"

namespace winter::village_pose {
using namespace village_art;
inline float phase(double t,double period) {return float(t-period*std::floor(t/period));}
inline float beat(float t,float a,float b){return ease((t-a)/(b-a));}
inline Draw item(unsigned id,V world,float yaw=0){
    Draw d;d.group=Group::Village;d.model=id;d.pose.world=world;d.pose.yaw=yaw;return d;
}
inline V world(const Draw& d,V p){return d.pose.world+ry(d.pose.yaw)(p*d.scale);}
inline V local(const Draw& d,V p){return ry(-d.pose.yaw)(p-d.pose.world)*(1/d.scale);}
inline void solid(std::vector<Draw>& o,unsigned id,V p,float yaw=0,float scale=1){
    auto d=item(id,p,yaw);d.scale=scale;o.push_back(d);
}
inline void turn(std::vector<Draw>& o,unsigned id,V p,Rot r){
    auto d=item(id,p);d.pose.bones[0].r=r;o.push_back(d);
}
inline void line(std::vector<Draw>& o,unsigned id,V a,V b){
    auto d=item(id,a);d.scale=len(b-a);if(d.scale<.0005f)return;
    d.pose.bones[0].r=aim({1,0,0},b-a);d.shadow=false;o.push_back(d);
}
inline unsigned bodyRig(unsigned id){
    return id==PineBuyer?unsigned(Clerk):id==TrailHanger?unsigned(DriverActor):id;
}
inline const Bind& bind(unsigned id){
    id=bodyRig(id);
    if(id==Clerk)return ClerkBind;if(id==DriverActor)return DriverActorBind;
    if(id==Child)return ChildBind;return GuestBind;
}
inline V grip(const Draw& d,int k){
    return world(d,d.pose.bones[8+k*6](grips[bodyRig(d.model)-Clerk][k]));
}
inline void chain(Pose& p,const Bind& j,int b,V root,V target,V pole,Rot end){
    V a=j[b],h=j[b+1],c=j[b+2],dir=unit(target-root);
    float l1=len(a-h),l2=len(c-h);
    float dist=std::clamp(len(target-root),std::abs(l1-l2)+.0001f,l1+l2-.00005f);
    float along=(l1*l1-l2*l2+dist*dist)/(2*dist);
    V bend=pole-dir*dot(dir,pole);
    if(len(bend)<.001f)bend=cross(dir,std::abs(dir.x)<.8f?V{1,0,0}:V{0,1,0});
    V elbow=root+dir*along+unit(bend)*std::sqrt(std::max(0.f,l1*l1-along*along));
    V tip=root+dir*dist;
    p.bones[b]=attach(a,root,aim(h-a,elbow-root));
    p.bones[b+1]=attach(h,elbow,aim(c-h,tip-elbow));p.bones[b+2]=attach(c,tip,end);
}
inline void arm(Draw& d,int k,V target){
    auto& p=d.pose;auto& j=bind(d.model);int b=6+k*6;V palm=grips[bodyRig(d.model)-Clerk][k]-j[b+2];
    V from=p.bones[1](j[b]),direction=unit(target-from);
    // Drive the pinch point, rather than attaching parcels to an unposed wrist.
    Rot hand=aim(palm,direction);V wrist=target-hand(palm);
    chain(p,j,b,from,wrist,{k?-.60f:.60f,-.83f,-.31f},hand);
}
inline void sole(Draw& d,int k,V mark,Rot ankle={},bool directAnkle=false){
    auto& j=bind(d.model);int b=3+k*6;
    V ankTarget=directAnkle?mark:(mark-ankle(j[17+k]-j[b+2]));
    V pole=directAnkle?V{k?-.015f:.015f,0,1}:V{k?-.07f:.07f,0,1};
    chain(d.pose,j,b,d.pose.bones[0](j[b]),ankTarget,pole,ankle);
    d.pose.soles[k]=d.pose.bones[b+2](j[17+k]);
}
inline Draw actor(unsigned model,V pos,float yaw,V hips,float lean,float look,float t,float torsoYaw=0){
    Draw d=item(model,pos,yaw);auto& p=d.pose;auto& j=bind(model);
    p.bones[0]=attach(j[0],j[0]+hips,rx(lean*.23f));
    p.bones[1]=attach(j[1],p.bones[0](j[1]),ry(torsoYaw)*rx(lean));
    V neck=j[2]+V{0,-.065f,0};
    p.bones[2]=attach(neck,p.bones[1](neck),ry(look)*rx(lean*.38f+.025f*std::sin(t*1.8f)));
    for(int k=15;k<=16;k++){
        int parent=k==15?1:15;
        p.bones[k]=attach(j[k],p.bones[parent](j[k]),p.bones[parent].r*rx(.075f+.042f*std::sin(3*t+k)));
    }
    float h=j[2].y/1.51f;
    float standW=(j[2].y>=1.3f)?.088f:.134f;
    for(int k=0;k<2;k++){
        float s=k?-1.f:1.f;
        sole(d,k,{s*standW*h,0,.045f*h});
        arm(d,k,p.bones[1](j[6+6*k])+V{s*.071f,-.43f,.14f}*h);
    }
    return d;
}
inline Draw seated(unsigned id,V p,float yaw,float seat,float deck,float lean,float look,float t,float torsoYaw=0){
    auto& j=bind(id);float h=j[2].y/1.51f;
    Draw d=actor(id,p,yaw,{0,seat+.094f*h-j[3].y,-.035f*h},lean,look,t,torsoYaw);
    for(int k=0;k<2;k++){
        float side=k?-1.f:1.f;
        sole(d,k,{side*.114f*h,deck,.385f*h+(k?.034f:0)});
        arm(d,k,{side*.17f*h,seat+.28f*h,.28f*h});
    }
    return d;
}
template<class Ground> inline void walking(Draw& d,float t,float strength,const postcard_walk::Style& gait,Ground mark,float bootLift){
    const auto& j=bind(d.model);
    const bool adult=j[2].y>=1.3f;
    if(adult){
        // Biomechanical 4-stage adult walking gait matching Cast::Rig::walkFoot (studies/r1/s21/adult-walking-motion-study.md):
        auto smoother5=[](float x){x=sat(x);return x*x*x*(10.f+x*(-15.f+6.f*x));};
        const float hs=(j[2].y-j[17].y)/1.54f;
        const float la=len(j[4]-j[3]),lb=len(j[5]-j[4]),dx=std::max(0.f,std::abs(j[3].x)-.088f);
        const float trueStandY=(j[5].y-j[17].y)+std::sqrt(std::max(.01f,(la+lb)*(la+lb)-dx*dx));
        V hipMid=(j[3]+j[9])*.5f;
        float curHipY=d.pose.bones[0](hipMid).y;
        float drop=trueStandY-curHipY;
        float r=drop<=0.f?0.f:drop<=.105f?(drop-.0018f):.098f*sat(1.f-(drop-.105f)/.08f);
        V ankLocal[2]; Rot ankRot[2]; float suppW[2]={1.f,1.f}; float loadYield=0.f;
        for(int k=0;k<2;k++){
            const int an=5+6*k,so=17+k;
            const float shift=gait.offset+k*gait.otherFoot,clock=t/gait.period+shift,idx=std::floor(clock);
            const float u=clock-idx,duty=gait.duty;
            const float mTime=(idx-shift+.5f*duty)*gait.period;
            V mA=mark(mTime,k),mB=mark(mTime+gait.period,k);
            float stepDist=len(mB-mA);
            float moveAmt=sat((stepDist/std::max(d.scale,.1f)-.015f)/.14f)*sat(strength+.15f);
            float segYaw=stepDist>.01f?std::atan2(mB.x-mA.x,mB.z-mA.z):d.pose.yaw;
            float toeOut=k?-.055f:.055f;
            V soleOff=j[so]-j[an];
            V heelOff=soleOff+V{0,0,-.092f*hs};
            V ballOff=soleOff+V{0,0,+.042f*hs};
            auto ankleAt=[&](V mPos,float yawBase,float pitch)->V{
                float fy=yawBase+toeOut; Rot fr=ry(fy)*rx(pitch);
                if(pitch<0.f) return mPos+ry(fy)({0,0,-.092f*hs*d.scale})-fr(heelOff*d.scale);
                if(pitch>0.f) return mPos+ry(fy)({0,0,+.042f*hs*d.scale})-fr(ballOff*d.scale);
                return mPos-fr(soleOff*d.scale);
            };
            V ankW; float pitch=0.f,fy=segYaw+toeOut;
            if(u<duty){
                float su=u/duty;
                if(su<.18f) pitch=-.34f*moveAmt*(1.f-ease(su/.18f));
                else if(su<.42f) pitch=0.f;
                else pitch=+.56f*moveAmt*ease((su-.42f)/.58f);
                ankW=ankleAt(mA,segYaw,pitch);
                suppW[k]=1.f-smoother5((su-.68f)/.32f);
                if(su<.32f) loadYield+=.0065f*hs*moveAmt*std::sin(pi*su/.32f);
            }else{
                float sw=(u-duty)/(1.f-duty);
                float p0=+.56f*moveAmt,p1=-.34f*moveAmt;
                V a0=ankleAt(mA,segYaw,p0),a1=ankleAt(mB,segYaw,p1);
                float adv=ease(std::pow(sw,.82f));
                float bell=std::sin(pi*std::pow(sw,.86f));
                float peakLift=std::min(std::max(bootLift,.138f*hs)*d.scale,.32f*stepDist)*moveAmt;
                // Subtle 2.8 cm outward mid-swing malleolus clearance so calves never cross over on curved turns!
                ankW=mix(a0,a1,adv)+ry(fy)({(k?-1.f:1.f)*.028f*bell*moveAmt*d.scale,0,0});
                ankW.y=mix(a0.y,a1.y,ease(sw))+peakLift*std::pow(bell,1.20f);
                pitch=(sw<.54f)?mix(p0,-.35f*moveAmt,ease(sw/.54f)):mix(-.35f*moveAmt,p1,ease((sw-.54f)/.46f));
                suppW[k]=0.f;
            }
            ankLocal[k]=local(d,ankW);
            ankRot[k]=ry(fy-d.pose.yaw)*rx(pitch);
        }
        for(int b:{0,1,2,15,16}) d.pose.bones[b].offset.y+=(r-loadYield);
        const float maxLeg=(la+lb)*.9988f;
        float lower=0.f;
        for(int k=0;k<2;k++){
            int f=3+6*k; V hip=d.pose.bones[0](j[f]),v=ankLocal[k]-hip;
            float lim=v.y+std::sqrt(std::max(.00001f,maxLeg*maxLeg-v.x*v.x-v.z*v.z));
            if(suppW[k]>.001f&&lim<lower) lower=mix(lower,lim,suppW[k]);
        }
        for(int b:{0,1,2,15,16}) d.pose.bones[b].offset.y+=lower;
        for(int k=0;k<2;k++){
            sole(d,k,ankLocal[k],ankRot[k],true);
            int b=6+6*k;V shoulder=d.pose.bones[1](j[b]);
            float reach=len(j[b]-j[b+1])+len(j[b+1]-j[b+2])+len(grips[bodyRig(d.model)-Clerk][k]-j[b+2]);
            float side=k?-1.f:1.f;
            arm(d,k,shoulder+V{side*.096f,-.935f*reach,.042f+side*.155f*reach*gait.arm*gait.beat(t,strength)});
        }
        return;
    }
    V target[2];Rot ankle[2];float lower=0;
    for(int k=0;k<2;k++){
        auto step=gait.step(t,k);
        V a=mark(step.mark,k),next=mark(step.mark+gait.period,k);
        float arc=std::sin(pi*step.swing),lift=std::min(bootLift,.27f*len(next-a));
        V p=mix(a,next,ease(step.swing));p.y+=lift*arc*arc;
        target[k]=local(d,p);ankle[k]=rx(-.14f*arc*std::min(1.f,lift/.04f));
        int f=3+6*k;V hip=d.pose.bones[0](j[f]),v=target[k]-ankle[k](j[17+k]-j[f+2])-hip;
        float span=(len(j[f+1]-j[f])+len(j[f+2]-j[f+1]))-.0001f;
        lower=std::min(lower,v.y+std::sqrt(std::max(.00001f,span*span-v.x*v.x-v.z*v.z)));
    }
    // At a fast arrival the stance ankle, not the desired bob, limits pelvis height.
    for(int b:{0,1,2,15,16})d.pose.bones[b].offset.y+=lower;
    for(int k=0;k<2;k++){
        sole(d,k,target[k],ankle[k]);
        int b=6+6*k;V shoulder=d.pose.bones[1](j[b]);
        float reach=len(j[b]-j[b+1])+len(j[b+1]-j[b+2])+len(grips[bodyRig(d.model)-Clerk][k]-j[b+2]);
        float side=k?-1.f:1.f;
        arm(d,k,shoulder+V{side*.096f,-.935f*reach,.042f+side*.155f*reach*gait.arm*gait.beat(t,strength)});
    }
}
inline void puffs(std::vector<Draw>& o,V vent,double time,float speed,bool stove,uint32_t seed){
    // Winter Postcards 2 (3D): longer-lasting billowing black locomotive coal smoke plume (8.4 s lifetime, 48 puffs).
    const int count=stove?6:48;float life=stove?2.8f:8.4f,step=life/count;
    for(int k=0;k<count;k++){
        float age=phase(time+k*step+.021*(seed%11),life),u=age/life;
        float curl=std::sin((stove?3.8f:2.7f)*age+float((seed+k*3)%7));
        V p=vent+V{(-speed-(stove?.16f:.36f))*age+(stove?.045f:.085f)*age*curl,
                    (stove?.43f:1.02f)*age-(stove?.064f:.048f)*age*age,(stove?.024f:.055f)*age*curl};
        auto d=item(Steam,p);d.scale=(stove?.115f:.28f)+(stove?.22f:.54f)*(stove?age:std::pow(age,.82f));
        float fadeOut=stove?(1-ease((u-.34f)/.66f)):(1-ease((u-.48f)/.52f));
        d.opacity=(stove?.33f:.98f)*ease(u/(stove?.09f:.018f))*fadeOut;d.shadow=false;
        d.pose.bones[0].r=rz(.37f*curl);if(d.opacity>.004f)o.push_back(d);
    }
}
inline void signboard(std::vector<Draw>& o,unsigned id,V p,float yaw,uint32_t seed){
    auto d=item(id,p,yaw);
    auto& j=id==StationSign?StationSignBind:id==CutterSign?CutterSignBind:SledSignBind;
    uint32_t state=seed^((id+1)*0x85ebca6bu);
    auto roll=[&](){
        uint32_t v=(state+=0x9e3779b9u);v^=v>>16;v*=0x21f0aaadu;v^=v>>15;v*=0x735a2d97u;
        return float((v^(v>>15))>>8)*(1.f/16777216);
    };
    float width=j[17].x,height=j[17].y;
    for(int half=0;half<2;half++){
        int n=2+int(5*roll());float side=half?1.f:-1.f;
        for(int k=0;k<6;k++){
            int b=1+half*6+k;V root=j[b];Rot scale;
            if(k<n){
                float slot=(k+.19f+.62f*roll())/n;
                root.x=side*width*(.044f+.453f*slot);
                float girth=std::min(.73f+.62f*roll(),.453f*width/(n*.17f*height));
                scale.x.x=scale.z.z=girth;
                scale.y.y=.34f+1.01f*roll();
            }else{
                // Retract unused growth inside opaque wood, never through the lettering.
                root={0,j[17].z,0};scale.x.x=scale.y.y=scale.z.z=.01f;
            }
            d.pose.bones[b]=attach(j[b],root,scale);
        }
    }
    int deep=int(4*roll()),light=(deep+1+int(3*roll()))%4;
    for(int k=0;k<4;k++){
        float amount=k==deep?1.13f:k==light?.44f:.67f+.32f*roll();
        Rot scale;scale.x.x=amount*(.80f+.33f*roll());scale.y.y=amount*(.75f+.40f*roll());
        scale.z.z=.74f+.54f*roll();
        d.pose.bones[13+k]=attach(j[13+k],j[13+k],scale);
    }
    o.push_back(d);
}
inline void train(const Scene& s,std::vector<Draw>& o){
    V center=s.cam.ground(640,456);const float r=.50f,top=.121f,velocity=1.56f;
    float edge=std::abs(s.cam.ground(1280,456).x-center.x);
    for(int k=-int(std::ceil(edge/2.7f))-2;k<=int(std::ceil(edge/2.7f))+2;k++)
        solid(o,Track,center+V{2.7f*k,0,0});
    signboard(o,StationSign,s.cam.ground(221,446),0,s.seed);
    float span=2*edge+25.4f;
    float dist=phase(s.time*velocity+edge+4.9,span);
    V engine=center+V{dist-edge-5,0,0};
    auto loco=item(Locomotive,engine);auto& cab=LocomotiveBind;
    float t=phase(s.time,60.),adjust=.5f-.5f*std::cos(2*pi*t/12.f);
    loco.pose.bones[1]=attach(cab[1],cab[1],rz(.25f*adjust));
    o.push_back(loco);solid(o,Tender,engine+V{-4.25f,0,0});
    for(int side:{-1,1}){
        float z=.616f*side;
        float a=-dist/r+(side>0?0:pi*.5f);Rot spin=rz(a);
        V crank={.19f*std::cos(a),.19f*std::sin(a),0};
        for(float x:{-1.24f,-.16f,.92f})
            turn(o,Driver,engine+V{x,top+r,z},spin);
        solid(o,CouplingBar,engine+V{-1.24f,top+r,z+.076f*side}+crank);
        V pin=engine+V{-.16f,top+r,z+.145f*side}+crank;
        float dy=engine.y+.68f-pin.y,dx=std::sqrt(1.59f*1.59f-dy*dy);
        turn(o,MainRod,pin,rz(std::atan2(dy,dx)));
        solid(o,Crosshead,pin+V{dx,dy,0});
        for(float x:{2.22f,-4.98f,-3.52f,-9.45f,-6.59f,-14.00f,-11.14f})
            turn(o,TruckWheel,engine+V{x,top+.302f,z},rz(-dist/.302f));
    }
    uint32_t seats=s.seed;seats^=seats>>16;seats*=0x7feb352du;seats^=seats>>15;
    for(int coach=0;coach<2;coach++){
        V car=engine+V{-8.02f-coach*4.55f,0,0};solid(o,Coach,car);
        int wavingSeat=int(seats%3);seats/=3;
        for(int k=0;k<3;k++){
            unsigned ids[3]={village_art::Guest,DriverActor,Clerk};
            unsigned id=ids[(k+coach)%3];V p=car+V{-.48f+(k-1)*.95f,0,-.02f};
            bool waves=k==wavingSeat;
            Draw d=seated(id,p,pi*.5f,1.16f,.90f,.047f,waves?-1.26f:0.f,t,waves?-.72f:0.f);
            if(waves){
                float beatTime=float(std::fmod(s.time*(coach?4.68:5.30)+coach*1.4,2*pi));
                float lift=.86f+.062f*std::sin(float(std::fmod(s.time*.84+coach,2*pi)));
                arm(d,1,{-.36f,1.16f+lift,.12f+.093f*std::sin(beatTime)});
            }
            d.shadow=false;o.push_back(d);
        }
    }
    auto engineer=seated(DriverActor,engine+V{cab[4].x,0,cab[4].z},1.24f,cab[4].y,cab[5].y,
                         .095f+.036f*adjust,.21f-.38f*adjust,t);
    arm(engineer,0,local(engineer,engine+loco.pose.bones[1](cab[2])));
    arm(engineer,1,local(engineer,engine+cab[3]));
    engineer.shadow=false;o.push_back(engineer);
    puffs(o,engine+V{1.28f,2.59f,0},s.time,velocity,false,s.seed);
}
#include "fair_visit.hpp"
inline void marketScene(const Scene& s,std::vector<Draw>& o){
    V c=s.cam.ground(693,478);
    solid(o,Stall,c);
    V mill=s.cam.ground(488,456);solid(o,QuernHouse,mill);
    double rotor=s.time*.84+.28*std::sin(s.time*.32)+.17*(s.seed%7);
    turn(o,Sails,mill+V{0,1.88f,.63f},rz(float(std::fmod(rotor,2*pi))));
    turn(o,Millstone,mill+V{0,.53f,.68f},ry(float(std::fmod(-2.5*rotor,2*pi))));
    puffs(o,c+V{-1.14f,2.98f,-1.15f},s.time,0,true,s.seed);
    fairVisit(s,c,o);
}
inline void doorScene(const Scene& s,std::vector<Draw>& o){
    float arrive=4.75f+.12f*(s.seed%5),t=float(std::max(0.,s.time))-arrive;V sill=s.cam.ground(934,538);
    V hook=s.cam.at(934,132,-sill.z);solid(o,DoorHook,hook);
    V hung=hook+V{0,-.229f,.019f};
    if(t>=16.f){solid(o,Wreath,hung);return;}
    float up=beat(t,1.20f,4.28f),away=beat(t,6.80f,8.65f);
    V start=sill+V{-.355f,0,.292f},delta={-.27f,0,.116f};
    // Take the foreground opening in the photographed snow. A lateral exit
    // brings the trailing boot into the masked planter at the lower-left edge.
    V heading=unit(V{-.70f,0,.714f});
    // Keep the calibrated two-foot turn on the doorstep; steer the next
    // strides onto the snow opening rather than twisting a loaded cuff.
    float pivotYaw=std::atan2(-.84f,.5425864f)+2*pi,pivot=beat(t,9.25f,10.85f);
    auto exitFacing=[&](float at){return mix(pivotYaw,std::atan2(heading.x,heading.z)+2*pi,beat(at,10.85f,11.65f));};
    float exitYaw=exitFacing(t);
    auto gait=postcard_walk::style(postcard_walk::Kind::Loaded,TrailHanger,s.seed);
    auto outbound=gait;
    outbound.offset=.53f+((s.seed&1)?0.f:.5f);
    auto exitTravel=[](float at){return .89f*rampIntegral(at-10.85f,.68f);};
    float distance=exitTravel(t),stride=ease(distance/.35f);
    V origin=s.cam.ground(-760,1090),inDir=start-origin;float arrival=beat(t,-arrive,0);
    float approaching=t<0?std::min(1.f,-t/.55f):0;
    float yaw=mix(std::atan2(inDir.x,inDir.z),2.22f,beat(t,-1.05f,-.05f));
    Draw d=actor(TrailHanger,mix(origin,start,arrival)+delta*away+heading*distance,mix(yaw,exitYaw,pivot),
                 {0,-.060f+.005f*stride*std::cos(4*pi*outbound.cycles(t-10.85f)),0},
                 .055f+.055f*up*(1-pivot),(.06f+.46f*away)*(1-pivot),t);
    if(t<0){
        auto mark=[&](float at,int k){
            // Finish the final landing before the authored two-boot installation pose.
            at+=.56f*beat(at,-1.2f,-.55f);
            float angle=mix(std::atan2(inDir.x,inDir.z),2.22f,beat(at,-1.05f,-.05f));
            return mix(origin,start,beat(at,-arrive,0))+ry(angle)({k?-.080f:.080f,0,.035f});
        };
        walking(d,t,approaching,gait,mark,gait.lift);
    }else if(t>10.85f){
        V resting[]={grip(d,0),grip(d,1)};
        auto mark=[&](float at,int k){
            bool initial=at<=outbound.period*.5f*outbound.duty;
            float dist=initial?0:exitTravel(10.85f+at);
            return start+delta+heading*dist+ry(initial?pivotYaw:exitFacing(10.85f+at))({k?-.080f:.080f,0,.058f});
        };
        walking(d,t-10.85f,stride,outbound,mark,outbound.lift);
        if(stride<1)for(int k=0;k<2;k++)arm(d,k,local(d,mix(resting[k],grip(d,k),stride)));
    }else{
        for(int k=0;k<2;k++){
            float f=k?beat(away,.51f,1):beat(away,0,.49f);
            float turn=k?beat(pivot,.51f,1):beat(pivot,0,.49f);
            V mark=mix(V{k?-.092f:.092f,0,.035f},V{k?-.080f:.080f,0,.058f},turn);
            V foot=start+ry(mix(2.22f,exitYaw,turn))(mark)+delta*f;
            foot.y=.069f*std::sin(pi*f)+.076f*std::sin(pi*turn);
            sole(d,k,local(d,foot));
        }
    }
    float carryYaw=yaw-2.22f;
    V low=mix(origin,start,arrival)+ry(carryYaw)({.22f,1.02f+.008f*approaching*std::sin(4*pi*gait.cycles(t)),-.210f});
    V center=t>=4.28f?hung:mix(low,hung,up)+V{0,0,.074f*std::sin(pi*up)};
    float detach=beat(t,4.92f,6.22f);
    for(int k=0;k<2&&detach<1;k++){
        V contact=center+ry(carryYaw)(k?V{.108f,.173f,.027f}:V{-.180f,-.105f,.027f});
        arm(d,k,mix(local(d,contact),local(d,grip(d,k)),detach));
    }
    o.push_back(d);solid(o,Wreath,center,carryYaw);
}
constexpr float horseStride=1.50f,horseSpeed=1.18f,horseDuty=.635f;
// Looking down +X, horse-left is -Z. LH, LF, RH, RF strike at successive quarters.
// Pack order: right fore, left hind, left fore, right hind.
constexpr float touchdown[]={.75f,0.f,.25f,.5f};
inline float quintic(float u){u=sat(u);return u*u*u*(10+u*(6*u-15));}
inline float swingAdvance(float u){
    // Integral of a half-cosine acceleration ramp, then a constant-speed
    // middle, then its reflection. Joins the stationary hoof mark at C2.
    constexpr float r=.34f;
    auto ramp=[=](float t){return .5f*(t-r/pi*std::sin(pi*t/r))/(1-r);};
    return u<r?ramp(u):u>1-r?1-ramp(1-u):(u-r*.5f)/(1-r);
}
inline V knuckle(V root,V target,float a,float b,float bend){
    V axis=unit(target-root);float d=len(target-root),along=(a*a-b*b+d*d)/(2*d);
    V perpendicular=unit(V{bend,0,0}-axis*(axis.x*bend));
    return root+axis*along+perpendicular*std::sqrt(std::max(0.f,a*a-along*along));
}
struct HorseTeam {Draw body,legs;};
inline HorseTeam walkingHorse(V root,float distance,float t){
    HorseTeam team{item(Horse,root),item(HorseLimbs,root)};
    auto& p=team.body.pose;auto& legs=team.legs.pose;auto& j=HorseLimbsBind;
    float cycle=distance/horseStride,theta=2*pi*phase(cycle,1);
    float y=-.086f+.012f*std::cos(2*theta-.46f),sway=.014f*std::sin(theta+.28f);
    Rot body=rz(.015f*std::sin(2*theta-.6f))*rx(.021f*std::sin(theta));
    V ankle[4];float angle[4],pastern[4],arc[4];
    for(int k=0;k<4;k++){
        int b=1+4*k;float u=phase(cycle-touchdown[k],1),v=sat((u-horseDuty)/(1-horseDuty));
        float wave=std::max(0.f,std::sin(pi*v));arc[k]=1.25f*wave*wave*wave/(.25f+wave);
        angle[k]=u<horseDuty?.062f*(1-quintic(u/.084f))-.40f*quintic((u-horseDuty+.14f)/.14f):
            -.40f*(1-quintic(v/.83f))-.10f*arc[k]+.062f*quintic((v-.53f)/.43f);
        // Transfer heel to toe only while the stance hoof is flat. During
        // recovery migrate back continuously: a sign-switched pivot at a
        // non-zero angular velocity used to kick the fetlock vertically.
        float pivot=u<horseDuty?mix(-.088f,.088f,quintic((u-.18f)/.20f)):
                                 mix(.088f,-.088f,quintic((v-.22f)/.55f));
        V mark={j[b+3].x+.060f+horseStride*(horseDuty*.5f-u+swingAdvance(v))+pivot,
                (k%2?.145f:.172f)*arc[k]*(1.20f-.40f*v),j[b+3].z+(j[b+3].z>0?.018f:-.018f)*arc[k]};
        auto& crown=HorseBind[7+k];
        V sole={j[b+3].x+.060f+pivot,.003f,j[b+3].z};
        p.bones[7+k]=attach(sole,mark,rz(angle[k]));
        float load=std::sin(pi*sat(u/horseDuty));
        pastern[k]=angle[k]+.32f*load*load-.15f*arc[k];
        ankle[k]=p.bones[7+k](crown)-rz(pastern[k])(crown-j[b+3]);
    }
    p.bones[0]=legs.bones[0]=attach({},V{0,y,sway},body);
    for(int k=0;k<4;k++){
        int b=1+4*k;bool hind=k%2!=0;V hip=p.bones[0](j[b]),fetlock=ankle[k];
        float l1=len(j[b+1]-j[b]),l2=len(j[b+2]-j[b+1]),l3=len(j[b+3]-j[b+2]);
        // Scapulohumeral/stifle flexion takes part of the shortening; the cannon
        // folds backward under the front knee, forward below the hind hock.
        // Share the available shortening between BOTH folds. Clamping a
        // prescribed angle to the reach boundary flattened one IK triangle;
        // its square-root branch gave the cannon a whip at each release.
        float slack=l1+l2+l3-len(fetlock-hip);
        float share=hind?.67f-.12f*arc[k]:.45f-.13f*arc[k];
        float span=l1+l2-share*slack;
        V lower=knuckle(hip,fetlock,span,l3,hind?-1.f:1.f);
        V upper=knuckle(hip,lower,l1,l2,hind?1.f:-1.f);
        V posed[]={hip,upper,lower,fetlock};
        for(int n=0;n<3;n++)legs.bones[b+n]=attach(j[b+n],posed[n],aim(j[b+n+1]-j[b+n],posed[n+1]-posed[n]));
        legs.bones[b+3]=attach(j[b+3],fetlock,rz(pastern[k]));
    }
    auto& h=HorseBind;float nod=.083f*std::sin(2*theta-.81f);
    p.bones[15]=attach(h[15],p.bones[0](h[15]),body*rz(nod));
    p.bones[13]=attach(h[13],p.bones[15](h[13]),p.bones[15].r*rz(-.033f*std::sin(2*theta-1.48f)));
    for(int i=0;i<3;i++){
        float neck=i==0?.31f:1.f,lag=.10f*std::sin(2*theta-1.55f-.28f*i);
        V pivot=mix(p.bones[0](h[2+i]),p.bones[15](h[2+i]),neck);
        p.bones[2+i]=attach(h[2+i],pivot,body*rz(nod*neck+lag)*rx(.084f*std::sin(theta-.48f*i)));
    }
    p.bones[14]=attach(h[14],p.bones[0](h[14]),body*rx(.13f*std::sin(theta-.64f))*rz(.055f*std::sin(t*1.9f)));
    p.bones[6]=attach(h[6],p.bones[14](h[6]),p.bones[14].r*rx(.16f*std::sin(theta-1.7f)));
    return team;
}
inline void cutterRig(std::vector<Draw>& o,V seat,float distance,float t){
    auto [horse,legs]=walkingHorse(seat+V{3.02f,0,0},distance,t);
    o.push_back(horse);o.push_back(legs);solid(o,Cutter,seat);
    float theta=2*pi*distance/horseStride;
    Draw driver=seated(DriverActor,seat+V{-.56f,0,.03f},pi*.5f,.838f,.50f,
                       .069f+.020f*std::sin(2*theta-1.31f),.05f*std::sin(t*.83f),t,.023f*std::sin(theta-.36f));
    for(int k=0;k<2;k++){
        float side=k?-1.f:1.f;
        arm(driver,k,{side*.151f,1.207f+.021f*std::sin(2*theta-1.27f+.14f*k),.36f+.032f*std::sin(2*theta-.9f)});
        V chest=world(horse,horse.pose.bones[0]({.645f,1.335f,-side*.316f}));
        line(o,Trace,seat+V{1.11f,.548f,-side*.486f},chest);
        V saddle=world(horse,horse.pose.bones[0]({.24f,1.356f,-side*.376f}));
        line(o,Tug,seat+V{3.26f,1.210f,-side*.439f},saddle);
        V hand=grip(driver,k);
        V bit=world(horse,horse.pose.bones[13](V{1.30f,1.715f,-side*.107f}));
        V fairlead=world(horse,horse.pose.bones[0]({-.27f,1.42f,-side*.362f}));
        V a=mix(hand,fairlead,.48f)+V{0,-.135f,0},b=mix(fairlead,bit,.57f)+V{0,-.071f,-side*.069f};
        line(o,Rein,hand,a);line(o,Rein,a,fairlead);line(o,Rein,fairlead,b);line(o,Rein,b,bit);
    }
    o.push_back(driver);
}
inline void cutterScene(const Scene& s,std::vector<Draw>& o){
    V center=s.cam.ground(640,494);float edge=std::abs(s.cam.ground(1280,494).x-center.x);
    signboard(o,CutterSign,s.cam.ground(1002,455),-.08f,s.seed);
    float distance=phase(s.time*horseSpeed+edge+4.6,2*edge+9.8);
    cutterRig(o,center+V{distance-edge-5.0f,0,0},distance,phase(s.time,100));
}
inline void riddenSled(std::vector<Draw>& o,V pos,float yaw,float t){
    solid(o,Toboggan,pos,yaw);
    Draw kid=seated(Child,pos+ry(yaw)(V{-.28f,0,0}),pi*.5f+yaw,.150f,.087f,
                    .13f+.059f*std::sin(t*3.1f),-.12f+.10f*std::sin(1.4f*t),t);
    for(int k=0;k<2;k++){
        float side=k?-1.f:1.f;
        arm(kid,k,{.14f*side,.492f+.023f*std::sin(t*3+.24f*k),.242f});
        V hand=grip(kid,k),bow=pos+ry(yaw)(V{.66f,.392f,-side*.237f});
        V mid=mix(hand,bow,.49f)+V{0,-.053f,0};line(o,Cord,hand,mid);line(o,Cord,mid,bow);
    }
    o.push_back(kid);
}
inline void sledScene(const Scene& s,std::vector<Draw>& o){
    signboard(o,SledSign,s.cam.ground(285,456),.08f,s.seed);
    float t=phase(s.time+3,10.8);float u=t/10.8f,progress=.64f*u+.36f*u*u;
    float px=mix(-203.f,1505.f,progress),py=457.f+76*progress+4.7f*std::sin(pi*progress);
    V pos=s.cam.ground(px,py),next=s.cam.ground(px+1,py+(76.f+4.7f*pi*std::cos(pi*progress))/1708.f);
    riddenSled(o,pos,std::atan2(-(next.z-pos.z),next.x-pos.x),t);
}
constexpr V towEye={.688f,.419f,0};
constexpr int links=8;
constexpr float towLength=1.29f,walkerSpeed=1.04f;
inline void flatSled(std::vector<Draw>& o,V walker,float distance,float t,int hand,uint32_t seed=0){
    auto gait=postcard_walk::style(postcard_walk::Kind::Loaded,village_art::Guest,seed);
    // Keep the loaded snow stride deliberate; its rope tension uses the same beat.
    gait.period+=.10f;
    float at=distance/walkerSpeed,theta=2*pi*gait.cycles(at),load=.5f+.5f*std::sin(2*theta-.61f);
    Draw adult=actor(village_art::Guest,walker,pi*.5f,{0,-.091f+.011f*std::cos(2*theta),0},
                     .072f+.030f*load,-.13f*std::cos(theta*.5f),t);
    auto mark=[&](float stamp,int k){return walker+V{(stamp-at)*walkerSpeed+.058f,0,k?.088f:-.088f};};
    walking(adult,at,1,gait,mark,.110f);
    arm(adult,hand,{hand?-.245f:.245f,.904f+.021f*load,-.201f-.028f*load});
    o.push_back(adult);
    // The walker drives the sled, not vice versa. Eight equal-length links
    // bow slightly under gravity. Opposite angle offsets cancel exactly, so
    // the sum of their projections is the required hand-to-bow chord.
    float angles[links],chord=0;
    for(int i=0;i<links;i++){
        angles[i]=(.058f+.162f*(1-load))*(1-2.f*i/(links-1));
        chord+=towLength/links*std::cos(angles[i]);
    }
    V glove=grip(adult,hand),pin={0,towEye.y,walker.z};
    V up=glove-pin;
    pin.x=glove.x-std::sqrt(chord*chord-up.y*up.y-up.z*up.z);
    V axis=unit(glove-pin),down=unit(V{0,-1,0}+axis*axis.y),knot=pin;
    Draw rope=item(Towline,pin);rope.shadow=false;
    for(int i=0;i<=links;i++){
        float a=angles[std::min(i,links-1)];V segment=axis*std::cos(a)+down*std::sin(a);
        rope.pose.bones[i]=attach({float(i)/links,0,0},knot-pin,aim({1,0,0},segment));
        knot=knot+segment*(towLength/links);
    }
    o.push_back(rope);riddenSled(o,pin-towEye,0,t);
}
struct TransportLane {V center;float scale,yaw,half,speed;uint32_t key;};
inline TransportLane lane(const Scene& s){
    uint32_t key=s.seed^(s.plate*0x9e3779b9u);key^=key>>16;key*=0x7feb352du;key^=key>>15;
    bool station=s.plate==24;
    float row=(station?496.f:435.f)+(key%5);
    V center=s.cam.ground(640,row);
    // Winter Postcards 2 (3D): 3D perspective already foreshortens background depth; keep true life-size scale.
    float scale=station?.94f:.90f;
    return {center,scale,key&16?pi:0.f,s.cam.ground(1280,row).x/scale+9,
            s.story==Story::Cutter?horseSpeed:walkerSpeed,key};
}
}
namespace winter {
inline void backgroundTransport(const Scene& s,std::vector<Draw>& out){
    using namespace village_pose;
    if((s.story!=Story::Cutter&&s.story!=Story::Sled)||(s.plate!=24&&s.plate!=29)||s.time<0)return;
    auto route=lane(s);
    if(s.time>=2.*route.half/route.speed)return;
    float t=float(s.time),travel=t*route.speed,dist=travel+.021f*(route.key%67);
    size_t first=out.size();V root={travel-route.half,0,0};
    if(s.story==Story::Cutter)cutterRig(out,root,dist,t);
    else flatSled(out,root,dist,t,(route.key>>5)&1,route.key);
    for(size_t i=first;i<out.size();i++){
        auto& d=out[i];d.pose.world=route.center+ry(route.yaw)(d.pose.world*route.scale);
        d.scale*=route.scale;d.pose.yaw+=route.yaw;
    }
}
inline void village(const Scene& s,std::vector<Draw>& out){
    using namespace village_pose;
    if(s.story==Story::Express&&s.plate==24)train(s,out);
    else if(s.story==Story::Market&&s.plate==25)marketScene(s,out);
    else if(s.story==Story::Wreath&&s.plate==28)doorScene(s,out);
    else if(s.story==Story::Cutter&&s.plate==26)cutterScene(s,out);
    else if(s.story==Story::Sled&&s.plate==26)sledScene(s,out);
}
}
