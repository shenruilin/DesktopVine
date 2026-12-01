// A key adds velocity to a paw already in motion. The damped oscillators
// have an analytic solution, so their timing is independent of paint cadence.
struct CatSpring {
    float x=0,v=0;
    void kick(float impulse){v=std::clamp(v+impulse,-34.f,34.f);}
    void step(float dt,float decay,float frequency){
        float b=(v+decay*x)/frequency;
        float cosine=std::cos(frequency*dt),sine=std::sin(frequency*dt),fall=std::exp(-decay*dt);
        float next=fall*(x*cosine+b*sine);
        v=fall*frequency*(-x*sine+b*cosine)-decay*next;x=next;
        if(std::abs(x)<.001f && std::abs(v)<.012f)x=v=0;
    }
    bool active()const{return x!=0 || v!=0;}
};
struct CatResponse {
    CatSpring hand[2],head,tail;
    bool alternate=false;
    void key(){
        hand[alternate].kick(32.f);alternate=!alternate;
        head.kick(9.f);tail.kick(6.f);
    }
    void step(float dt){
        for(auto& h:hand)h.step(dt,13,24);
        head.step(dt,9,14);tail.step(dt,7,10);
    }
    bool active()const{return hand[0].active() || hand[1].active() || head.active() || tail.active();}
} catResponse;

// A critically damped turn uses the current angular velocity when the target
// changes. Head, shoulders and tail follow the same turn at different speeds.
struct CatTurn {
    float x=0,v=0;
    void follow(float target,float rate,float dt){
        float gap=x-target,term=v+rate*gap,fall=std::exp(-rate*dt);
        x=target+(gap+term*dt)*fall;v=(v-rate*term*dt)*fall;
        if(std::abs(x-target)<.001f && std::abs(v)<.015f){x=target;v=0;}
    }
};
struct CatFacing {
    CatTurn head,body,tail,pitch,gait,grip;
    float stride=0,idleLook=.12f;
    int glance=0;
    PointF previous{};bool hasFoot=false;
    void idleGlance(){constexpr float gaze[]={-.54f,.10f,.48f,-.06f};idleLook=gaze[glance++%4];}
    bool moving()const{return head.v || body.v || tail.v || pitch.v || gait.v || grip.v || gait.x>.002f;}
    void step(float dt){
        if(dt<=0)return;
        CatRoute route;auto& w=garden.work;float t=float(w.ms);
        PointF foot=catPosition(route,t);
        float dx=foot.X-previous.X,dy=foot.Y-previous.Y;
        float speed=hasFoot && (w.task!=Task::Rest || stroll.active()) ? std::min(150.f,std::hypot(dx,dy)/dt) : 0;
        previous=foot;hasFoot=true;
        gait.follow(std::min(1.f,speed/18),16,dt);
        float uprightStride=std::abs(dy)/(std::hypot(dx,dy)+.001f);
        grip.follow(route.climb>0 && speed>3?ease((uprightStride-.45f)/.5f):0.f,12,dt);
        stride=std::fmod(stride+std::min(speed/24.f,4.1f)*dt*6.2831853f,6.2831853f);
        float aim=idleLook,lookDown=catResponse.active()?.30f:0.f;
        if(stroll.active()){
            aim=stroll.to>stroll.from?.89f:-.89f;
            lookDown=.19f;
        }
        if(kite.active){aim=kite.side*.87f;lookDown=-kite.reach();}
        if(w.task!=Task::Rest){
            // Look just ahead of travel, including the reversal before the first return step.
            float sample=t<1780?std::min(t,1290.f):std::min(3399.f,t+100);
            auto a=catPosition(route,std::max(0.f,sample-55)),b=catPosition(route,std::min(3400.f,sample+110));
            float hx=b.X-a.X,hy=b.Y-a.Y;
            if(t>=1220 && t<1780){
                float targetX=w.task==Task::Pick && runner(w.species)?runnerHarvestX(w.slot):route.climb>0?shootPoint(route.climb).X:bedLeft()+bedWidth*(w.slot+.5f)/3;
                aim=std::abs(targetX-foot.X)>.8f?(targetX<foot.X?-1.f:1.f):body.x;
                lookDown=route.climb>0?-.50f:.85f;
            }else if(w.task==Task::Pick && t>=2930 && t<3195){
                aim=basketFoot().X>=catStopAtBasket(route).X?1.f:-1.f;lookDown=.72f;
            }else if(std::abs(hy)>1.f && std::abs(hy)>std::abs(hx)*1.3f){
                aim=.74f*edgeSign();lookDown=std::clamp(hy/12.f,-.85f,.7f);
            }else if(std::abs(hx)>.03f){aim=hx<0?-.96f:.96f;lookDown=.05f;}
            else aim=body.x;
        }
        head.follow(aim,19,dt);body.follow(w.task==Task::Rest && !stroll.active()?aim*.45f:aim,11,dt);
        tail.follow(body.x,8,dt);pitch.follow(lookDown,12,dt);
    }
} catFacing;
std::unique_ptr<Bitmap> catHeads;
// Separate the original painted head, smock, forepaw and foot once.
// Limb pivots can then move without fading between silhouettes.
enum CatPart {Smock,Paw,Shoe,TailBase,TailTip,Sleeve,PartCount};
std::unique_ptr<Bitmap> catParts[PartCount];
bool prepareCat(){
    auto cut=[](CatPart which,std::initializer_list<PointF> outline){
        auto& dest=catParts[which];dest=std::make_unique<Bitmap>(96,96,PixelFormat32bppPARGB);
        Graphics p(dest.get());p.Clear(Color(0,0,0,0));GraphicsPath mask;
        mask.AddPolygon(outline.begin(),INT(outline.size()));p.SetClip(&mask);
        return p.DrawImage(gardenerArt.get(),Rect(0,0,96,96),0,96,96,96,UnitPixel)==Ok;
    };
    return cut(Smock,{{35,50},{45,50},{57,49},{64,46},{66,55},{72,72},{65,76},{44,76},{42,70},{34,74},{31,62},{31,55},{27,62},{25,61},{29,51}})
        && cut(Paw,{{53,39},{63,39},{70,37},{81,32},{85,34},{85,42},{74,46},{62,49},{53,50}})
        && cut(TailBase,{{15,59},{26,59},{27,64},{34,69},{39,72},{38,80},{23,81},{14,69}})
        && cut(TailTip,{{8,40},{30,40},{29,58},{26,63},{17,64},{13,57}})
        && cut(Sleeve,{{38,37},{42,34},{48,34},{55,37},{58,41},{55,50},{49,51},{40,50},{38,44}})
        && cut(Shoe,{{34,84},{41,85},{48,83},{48,88},{51,88},{51,94},{46,96},{34,96}});
}
// Draw a portion of the source painting about an anatomical pivot.
void catPart(Graphics& g,CatPart id,RectF src,PointF pivot,PointF at,float degrees,float sx=1,float sy=1){
    auto saved=g.Save();g.TranslateTransform(at.X,at.Y);g.RotateTransform(degrees);g.ScaleTransform(sx,sy);
    g.DrawImage(catParts[id].get(),RectF(src.X-pivot.X,src.Y-pivot.Y,src.Width,src.Height),
                src.X,src.Y,src.Width,src.Height,UnitPixel);g.Restore(saved);
}
void furLimb(Graphics& g,PointF from,PointF to,float width,bool foreground){
    line(g,foreground?Color(255,188,139,85):Color(255,160,122,78),width,from,to);
    from.X+=1;to.X+=1;
    line(g,foreground?Color(255,230,192,140):Color(255,204,164,115),width*.76f,from,to);
}
void catTail(Graphics& g,float sway,float dip){
    // Both painted pieces overlap at the bend. Rotate the tip about that
    // moving joint so the delay never opens a seam in the fur.
    auto saved=g.Save();g.TranslateTransform(37,73);g.RotateTransform(sway*.83f+dip*.22f);g.TranslateTransform(-37,-73);
    catPart(g,TailBase,{10,57,31,24},{37,73},{37,73},0);
    catPart(g,TailTip,{8,39,23,27},{21,61},{21,61},sway*.86f+dip*.68f);
    g.Restore(saved);
}
PointF drawCatRig(Graphics& g,PointF foot){
    const auto& w=garden.work;float t=float(w.ms);
    CatRoute path;float distance=path.length()*jobTravel(t);
    float walking=catFacing.gait.x,stride=catFacing.stride;
    float step=std::sin(stride)*walking;
    float action=ease((t-1260)/300)*(1-ease((t-1710)/260));
    float pull=w.task==Task::Pick?ease((t-1540)/120)*(1-ease((t-1690)/240)):0;
    float pour=w.task==Task::Feed || w.task==Task::Water || w.task==Task::Sow?action:0;
    float mist=w.task==Task::Mist?action:0;
    float climb=path.climb?ease((distance-path.ground)/30):0;
    float deposit=w.task==Task::Pick?ease((t-2970)/220)*(1-ease((t-3270)/130)):0;
    float taps[2]={catResponse.hand[0].x,catResponse.hand[1].x};
    float crouch=action*(w.task==Task::Pick?7.f:4.f)-pull*7+deposit*3;
    // Translation follows the route. The legs absorb each ground step;
    // torso displacement is reserved for deliberate gestures and climbing.
    float grip=catFacing.grip.x;
    float keyNod=catResponse.head.x*(1-.8f*walking);
    float bob=crouch+keyNod*2-grip*step*1.2f;
    float strollAir=stroll.active()?std::sin(stroll.elapsed*2.7f)*std::sin(3.14159f*ease(stroll.elapsed/(stroll.duration+.18f))):0.f;
    float lean=action*10-pull*16+step*grip*2+keyNod*4+deposit*7;
    float yaw=catFacing.body.x,heading=std::sin(yaw*1.5707963f),front=std::cos(yaw*1.5707963f);
    auto project=[&](float profile,float lateral){return 49.f+(profile-49)*heading+lateral*front;};
    lean=lean*heading+step*front*grip*2;
    const float unit=.345f;
    float outside=std::max({0.f,bedLeft()-foot.X,foot.X-bedLeft()-bedWidth});
    float onBed=(1-ease(outside/4))*(1-ease(std::max(0.f,distance-path.ground)/12.f));
    PointF contacts[2]{};float contactWeights[2]{};
    if(onBed>0){
        SolidBrush shade(Color(BYTE(75*onBed),64,53,31));
        g.FillEllipse(&shade,foot.X-6.f,foot.Y-1.35f,12.f,1.65f);
    }
    auto original=g.Save();g.TranslateTransform(foot.X,foot.Y);g.ScaleTransform(unit,unit);g.TranslateTransform(-49.f,-94.f);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    auto leg=[&](bool foreground){
        float phase=stride+(foreground?0.f:3.14159f);
        float cycle=std::fmod(phase/6.2831853f,1.f);
        bool airborne=cycle>=.5f;float half=airborne?cycle*2-1:cycle*2;
        // During stance the foot travels backwards by half a stride in body
        // space, cancelling ground travel. The lifted paw recovers in an arc.
        float offset=(airborne?-1-2*half+4*ease(half):1-2*half)*walking;
        float up=airborne?std::pow(std::sin(half*3.14159265f),2.f)*walking:0.f;
        float x=project(foreground?42.f:57.f,foreground?-9.f:9.f);
        float span=17.f*(1-.64f*catFacing.grip.x);
        float ankleX=x+heading*offset*span;
        float worldX=foot.X+(ankleX-49)*unit;
        float supportY=94+(catGroundY(worldX)-foot.Y)/unit;
        float soleY=94-up*(5+climb*6)-offset*catFacing.grip.x*7;
        soleY+=(supportY-94)*onBed;
        PointF sole{ankleX,soleY},ankle{ankleX,soleY-4.5f};
        PointF hip{x,68+bob},knee{x+heading*(-2+offset*4),78+bob*.45f-up*4};
        furLimb(g,hip,knee,12,foreground);furLimb(g,knee,ankle,8,foreground);
        // Pivot at the last opaque row of the paw. Only the lifted paw rolls.
        catPart(g,Shoe,{32,82,20,14},{41,93.5f},sole,-offset*12*heading*(1-onBed+onBed*up),heading<0?-1.f:1.f);
        contacts[foreground]={worldX,foot.Y+(soleY-94)*unit};
        contactWeights[foreground]=onBed*(1-ease(up*3));
    };
    auto body=g.Save();g.TranslateTransform(0,bob);g.TranslateTransform(48,70);g.RotateTransform(lean);g.TranslateTransform(-48,-70);
    float trailing=std::sin(catFacing.tail.x*1.5707963f)+.32f*front;
    auto tailPose=g.Save();g.TranslateTransform(48.f,71.f);g.ScaleTransform(trailing,1);g.TranslateTransform(-48.f,-71.f);
    if(std::abs(trailing)>.05f)catTail(g,-step*8-catResponse.tail.x*17-action*6+strollAir*5,walking*std::sin(stride-.8f)*3+action*3);
    g.Restore(tailPose);
    g.Restore(body);
    leg(false);leg(true);
    body=g.Save();g.TranslateTransform(0,bob);g.TranslateTransform(48,70);g.RotateTransform(lean);g.TranslateTransform(-48,-70);
    float carry=w.task==Task::Pick?ease((t-1600)/170)*(1-ease((t-3220)/170)):0;
    auto arm=[&](int i){
        bool foreground=i==1;float beat=taps[i]*(1-action*.7f);
        float swing=(foreground?step:-step)*(1-carry);
        float scatter=w.task==Task::Sow?std::sin((t-1260)*.012f)*action:0.f;
        float lateral=foreground?-11.f:11.f;
        PointF shoulder{project(foreground?45.f:55.f,lateral),40.f};
        float reach=action*(w.task==Task::Pick?15.f:9.f)+carry*8+deposit*10;
        PointF paw{shoulder.X+heading*(15+reach+swing*6+beat*9+scatter*5)-front*lateral*.20f,
                   54.f-2*carry+action*(climb?-13.f:6.f)-pull*10+pour*3+mist*std::sin(t*.028f)*3+beat*14-swing*2};
        if(foreground && kite.active)paw.Y-=kite.reach()*(15+2*std::sin(kite.time*3));
        paw.Y-=catFacing.grip.x*(11+10*(foreground?step:-step));
        if(!foreground){paw.X+=2*heading;paw.Y-=3;}
        PointF elbow{shoulder.X+(paw.X-shoulder.X)*.40f-2*heading,shoulder.Y+(paw.Y-shoulder.Y)*.70f};
        float upperX=elbow.X-shoulder.X,upperY=elbow.Y-shoulder.Y;
        catPart(g,Sleeve,{37,33,23,20},{44,40},shoulder,std::atan2(upperY,upperX)*57.2958f-23,
                std::max(.72f,std::hypot(upperX,upperY)/12.f),foreground?1.f:.85f);
        float dx=paw.X-elbow.X,dy=paw.Y-elbow.Y;
        catPart(g,Paw,{52,31,34,20},{55,45},elbow,std::atan2(dy,dx)*57.2958f+14,std::hypot(dx,dy)/28.f,foreground?.90f:.83f);
        return paw;
    };
    GraphicsPath chest;
    chest.AddBezier(41.f,32.f,28.f,36.f,30.f,58.f,31.f,70.f);
    chest.AddBezier(31.f,70.f,34.f,81.f,49.f,81.f,57.f,73.f);
    chest.AddBezier(57.f,73.f,70.f,62.f,67.f,42.f,57.f,35.f);
    chest.CloseFigure();
    LinearGradientBrush fur(PointF(32,62),PointF(61,44),Color(255,199,149,94),Color(255,242,212,163));g.FillPath(&fur,&chest);
    GraphicsPath bib;bib.AddBezier(40.f,34.f,44.f,32.f,49.f,36.f,56.f,36.f);
    bib.AddBezier(56.f,36.f,63.f,37.f,65.f,45.f,64.f,56.f);bib.AddLine(64.f,56.f,42.f,57.f);bib.CloseFigure();
    LinearGradientBrush cloth(PointF(41,38),PointF(65,56),Color(255,160,151,103),Color(255,113,111,73));g.FillPath(&cloth,&bib);
    // The lower smock stays full width through a frontal turn. Its pocket
    // travels across the cloth with the hips rather than flipping sides.
    auto apron=g.Save();g.TranslateTransform(49,54);g.ScaleTransform(.92f+.08f*std::abs(heading),1);
    catPart(g,Smock,{25,46,48,32},{49,54},{heading*2,0},0);
    g.Restore(apron);
    arm(0);auto hand=arm(1);
    auto headShift=PointF(49+step*.65f,34+std::sin(stride-.7f)*walking*grip*.8f);
    float sight=std::clamp(catFacing.head.x,-1.f,1.f);
    auto headPose=g.Save();
    g.TranslateTransform(headShift.X+2.f*std::sin(sight*1.57f),headShift.Y+1.8f*catFacing.pitch.x);
    g.RotateTransform(-lean*.46f+(action*5+keyNod*7+catFacing.pitch.x*12)*sight);
    if(sight<0)g.ScaleTransform(-1,1);
    constexpr int headCell=64,headSteps=16;
    int pose=int(std::round(std::abs(sight)*headSteps));
    g.DrawImage(catHeads.get(),RectF(-22,-38,44,44),float(pose*headCell),0.f,float(headCell),float(headCell),UnitPixel);
    g.Restore(headPose);
    // Convert the working paw through the same torso transform used for the artwork.
    float a=lean*.017453293f,x=hand.X-48,y=hand.Y-70;
    PointF world{foot.X+unit*(48+x*std::cos(a)-y*std::sin(a)-49),
                 foot.Y+unit*(70+x*std::sin(a)+y*std::cos(a)+bob-94)};
    g.Restore(body);g.Restore(original);
    // Draw the same painted grass across the very bottom of the planted toes.
    // The helper window uses the bed's world transform even during a drag or lift.
    for(int i=0;i<2;i++){
        if(contactWeights[i]<.01f)continue;
        auto toe=contacts[i];auto foreground=g.Save();
        g.SetClip(RectF(bedLeft(),surfaceY(),bedWidth,soilBottom()-surfaceY()),CombineModeIntersect);
        GraphicsPath fringe;fringe.AddEllipse(toe.X-2.8f,toe.Y-.85f,5.6f,1.9f);
        g.SetClip(&fringe,CombineModeIntersect);
        RectF patch(toe.X-2.8f,toe.Y-.85f,5.6f,1.9f);
        for(int tile=0;tile<3;tile++)
            if(bedTile(tile).IntersectsWith(patch))bedSprite(g,5,bedTile(tile),contactWeights[i]*.83f);
        g.Restore(foreground);
    }
    return world;
}
