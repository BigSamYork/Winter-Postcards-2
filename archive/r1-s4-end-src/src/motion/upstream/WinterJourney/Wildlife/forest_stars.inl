inline constexpr float forestSeated[]={10.7f,24.8f};
inline constexpr V forestStemGrip{0,.100f,0};
inline Draw forestStarOn(const PhotoTree& tree){
    Draw star;star.group=Group::Wildlife;star.model=CrownStar;star.shadow=false;star.scale=1.12f;
    // The conical spring slips over the real photographed leader.
    star.pose.world=photoLeader(tree)-V{0,.020f,0};star.pose.yaw=tree.pose.yaw;
    return star;
}
inline Draw forestStar(const Camera& cam,int hand){return forestStarOn(cathedralTree(cam,hand));}
inline Draw forestStar(const Scene&s,int hand){
    return s.plate==29?forestStarOn(meadowTree(s.cam,hand,s.meadowCourt)):forestStar(s.cam,hand);
}
inline V forestGrip(int hand){return {hand?-palmGrip.x:palmGrip.x,palmGrip.y,palmGrip.z};}
inline void placeStars(const Scene&s,Draw& d,std::vector<Draw>* props){
    auto& p=d.pose;auto& j=rigs[Walker];float t=float(s.time);
    for(int k=0;k<2;k++){
        Draw star=forestStar(s,k);
        int i=9+k*3;float at=forestSeated[k],side=k?-1.f:1.f;
        float lift=ease((t-(at-2.95f))/2.22f),seat=ease((t-(at-.73f))/.73f);
        float release=ease((t-at-.22f)/1.23f);
        if(release<1){
            V grip=forestGrip(k),w=j[i+2],h=p.bones[0](j[i]),free=p.bones[i+2](w);
            Rot old=p.bones[i+2].r,carryPalm=old*rx(-.86f);
            V approach=ry(star.pose.yaw-p.yaw)({0,0,k?-1.f:1.f});
            V tangent=ry(star.pose.yaw-p.yaw)({1,0,0});
            V src=unit(grip-w),forward=unit(k?approach-tangent*.72f+V{0,-.20f,0}:approach+V{0,-.55f,0});
            if(k&&s.plate==29&&s.crossing)
                forward=unit(approach*1.14f-tangent*.48f+V{0,-.48f,0});
            Rot palm=aim(carryPalm(src),unit(mix(carryPalm(src),forward,lift)))*carryPalm;
            palm=aim(palm(src),unit(mix(palm(src),old(src),release)))*palm;
            V carry=h+V{side*.13f,-.38f,.29f};
            V goal=localSite(d,star.pose.world+V{0,.100f*(1-seat)+forestStemGrip.y*star.scale,0});
            V reached=goal-palm(grip-w);
            // Pull horizontally clear of the needles before lowering the
            // arm. The elbow folds up/back on the same side as the torso.
            float withdraw=ease((t-at-.22f)/.48f),lower=ease((t-at-.53f)/.92f);
            float arc=std::sin(pi*lift);
            V raised=mix(carry,reached,lift)+(V{0,.23f,0}-approach*.23f)*arc;
            V end=mix(raised-approach*(.20f*withdraw),free,lower);
            chain(p,j,i,h,end,mix(V{side*.65f,-.22f,.81f},V{side*.48f,.80f,0}-approach*.48f,lift*(1-lower)),palm);
            float watch=gate(t,at-3.65f,at-2.30f,at+.55f,at+1.50f);
            if(watch>0){
                V head=p.bones[2](j[2]),dir=goal-head;
                V gaze=p.bones[2].r({0,0,1});
                float yaw=std::atan2(gaze.x,gaze.z);
                float turn=std::clamp(std::atan2(dir.x,dir.z),-.94f,.94f);
                float pitch=std::clamp(-std::atan2(dir.y,std::hypot(dir.x,dir.z)),-.62f,.60f);
                Rot look=ry(yaw+std::remainder(turn-yaw,2*pi)*watch)*
                    rx(mix(-std::asin(std::clamp(gaze.y,-1.f,1.f)),pitch,watch));
                p.bones[2]=attach(j[2],head,look);p.bones[15]=p.bones[2];
                p.bones[15].offset=p.bones[15].offset+look({0,-.038f*blink(s.time,s.seed,0),0});
            }
            if(t<at){
                float carryYaw=.38f*std::sin(p.yaw);
                star.pose.yaw=mix(carryYaw,star.pose.yaw,lift);
                Rot tilt=rz(side*.31f*(1-lift));star.pose.bones[0].r=tilt;
                star.pose.world=site(d,i+2,grip)-ry(star.pose.yaw)(tilt(forestStemGrip)*star.scale);
            }
        }
        if(props)props->push_back(star);
    }
}
