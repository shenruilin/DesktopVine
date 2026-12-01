constexpr unsigned pickTime=1650,jobDuration=3400;
bool frameTimer=false;
double lastFrame=0,workRemainder=0,beeRemainder=0;
constexpr double framePeriod=1./60.;
HANDLE animationClock=nullptr;
bool inPopup=false;
double frameDeadline=0;
bool armDeadline(){
    if(inPopup)return SetTimer(host,2,16,nullptr)!=0;
    LARGE_INTEGER due{};
    due.QuadPart=-std::max<LONGLONG>(1,std::llround((frameDeadline-GardenMotion::now())*1e7));
    if(animationClock && SetWaitableTimer(animationClock,&due,0,nullptr,nullptr,FALSE))return true;
    if(animationClock){CloseHandle(animationClock);animationClock=nullptr;}
    return SetTimer(host,2,16,nullptr)!=0;
}
void startFrames(){
    if(frameTimer)return;
    lastFrame=GardenMotion::now();frameDeadline=lastFrame+framePeriod;frameTimer=armDeadline();
}
void stopFrames(){
    if(animationClock)CancelWaitableTimer(animationClock);
    KillTimer(host,2);frameTimer=false;
}
void runMessageLoop(){
    for(;;){
        DWORD count=frameTimer && animationClock?1:0;
        DWORD result=MsgWaitForMultipleObjectsEx(count,count?&animationClock:nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(result==WAIT_FAILED)break;
        if(count && result==WAIT_OBJECT_0){
            // Anchor deadlines to elapsed real time even if a plant paint ran late.
            double late=std::max(0.,GardenMotion::now()-frameDeadline);
            frameDeadline+=(1+std::floor(late/framePeriod))*framePeriod;
            frameTimer=armDeadline();SendMessageW(host,WM_TIMER,2,0);
        }
        MSG msg;
        for(int i=0;i<32 && PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++i){
            if(msg.message==WM_QUIT)return;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
}
// Fractions keep a strolling cat on its bed while that bed is lifted or dragged.
struct Stroll {
    float from=0,to=0,elapsed=0,duration=0;
    bool active()const{return duration>0;}
    float where()const{
        if(!active())return garden.restPosition;
        float t=std::clamp(elapsed-.15f,0.f,duration);
        float ramp=std::min(.32f,duration*.35f);
        auto rampDistance=[ramp](float x){return .5f*(x-ramp/3.14159265f*std::sin(3.14159265f*x/ramp));};
        float path=t<ramp?rampDistance(t):t<=duration-ramp?t-ramp*.5f:
                   duration-ramp-rampDistance(duration-t);
        return from+(to-from)*path/(duration-ramp);
    }
    void park(){
        if(active()){garden.restPosition=where();duration=0;dirty=true;}
    }
    void begin(){
        if(active() || garden.work.task!=Task::Rest || garden.hidden || garden.paused)return;
        from=garden.restPosition<0?std::min(17.f/bedWidth,.12f):garden.restPosition;
        float reach=.44f+.38f*noise(432+int(++garden.strollCount));
        to=from<.5f?std::min(.90f,from+reach):std::max(.10f,from-reach);
        elapsed=0;duration=.55f+std::abs(to-from)*bedWidth/38.f;startFrames();
    }
    void step(float dt){if(active()){elapsed+=dt;if(elapsed>=duration+.15f){park();SetTimer(host,1,2000,nullptr);}}}
} stroll;
struct KiteFlight {
    bool active=false;
    float time=0,reel=-1;
    int side=1;
    float reach()const{return active?ease(time/1.35f)*(1-ease((time-4.6f)/1.4f))*(1-ease(reel/.55f)):0;}
    void launch(){
        active=true;time=0;reel=-1;
        float x=bedLeft()+bedWidth*std::max(0.f,stroll.where());
        side=x<width/(2*scale)?1:-1;startFrames();
    }
    void recall(){if(active && reel<0)reel=0;}
    void step(float dt){
        if(!active)return;
        time+=dt;if(reel>=0)reel+=dt;
        if(time>=6 || reel>=.55f)active=false;
    }
} kite;
double lastTyping=0;
unsigned idleTurn=0,idleSlot=0;
void armEmployee(){
    if(!garden.hidden && !garden.paused && (garden.work.task!=Task::Rest || bee.slot>=0 || stroll.active() || kite.active))startFrames();
}
void assignTask(Task task,int slot){
    stroll.park();kite.recall();
    auto& w=garden.work;w.task=task;w.slot=slot;w.species=garden.plots[slot];w.ms=0;w.picked=false;
}
void idleActivity(double now){
    if(garden.paused || garden.hidden || garden.work.task!=Task::Rest || stroll.active() || kite.active)return;
    if(now-lastTyping<10){stroll.begin();return;}
    // Allow time to watch the garden between chores. Rotate attention across live plots.
    unsigned turn=idleTurn++%6;
    if(turn==0 || turn==3){
        for(unsigned n=0;n<3;n++){
            unsigned slot=(idleSlot+n)%3,s=garden.plots[slot];
            if(s==Empty || needsSeed(slot) || crop(slot).autumnMs || ripe(crop(slot),s))continue;
            idleSlot=(slot+1)%3;assignTask(turn==0?Task::Water:Task::Feed,slot);armEmployee();return;
        }
    }
    if(turn==2 || turn==0)kite.launch();
    else stroll.begin();
}
bool pickCrop(int slot){
    unsigned s=garden.plots[slot];
    if(s==Empty || needsSeed(slot) || !harvest(crop(slot),s))return false;
    if(!trained(s))++garden.history(s).crops;
    return true;
}
void stopTask(){
    auto& w=garden.work;
    if(w.task==Task::Pick && w.picked)++garden.stock(w.species);
    w.task=Task::Rest;w.ms=0;w.picked=false;w.species=Empty;
}
bool visitingSeason(int slot){
    unsigned s=garden.plots[slot];if(s==Empty || needsSeed(slot) || crop(slot).autumnMs)return false;
    float age=float(seasonAge(crop(slot),s)),days=age-profiles[s].firstFlower;
    if(s==MorningGlory && days>=0){float phase=std::fmod(days,540.f);return phase>30 && phase<244;}
    if(runner(s))return days>22 && days<158;
    if(s==Tomato)return days>15 && days<80;
    if(s==Potato)return days>55 && days<172;
    return s==Radish && age>boltAge(s)+210 && age<boltAge(s)+318;
}
void scheduleWork(){
    auto& w=garden.work;
    if(w.task==Task::Rest){
        for(int i=0;i<3;i++)if(needsSeed(i) && garden.plots[i]!=Empty){assignTask(Task::Sow,i);break;}
        for(int i=0;i<3 && w.task==Task::Rest;i++){
            unsigned s=garden.plots[i];if(s!=Empty && ripe(crop(i),s))assignTask(Task::Pick,i);
        }
        if(w.task==Task::Rest && garden.presses-w.lastCare>=72){
            for(int k=0;k<3;k++){
                int i=int((w.turn+k)%3);unsigned s=garden.plots[i];
                if(s==Empty || crop(i).autumnMs || visitingSeason(i))continue;
                bool mist=w.turn%2!=0;
                if(mist)w.pestMask|=1u<<i;
                assignTask(mist?Task::Mist:Task::Feed,i);
                w.lastCare=garden.presses;++w.turn;break;
            }
        }
    }
    if(bee.slot<0 && (!bee.lastPress || garden.presses-bee.lastPress>=36)){
        for(int i=0;i<3;i++)if(visitingSeason(i) && !(w.task==Task::Mist && w.slot==unsigned(i))){
            bee={i,0,garden.presses};break;
        }
    }
    armEmployee();
}
void advanceVisit(unsigned delta){
    if(bee.slot>=0){
        unsigned previous=bee.ms;bee.ms+=delta;
        if(!visitingSeason(bee.slot))bee.slot=-1;
        else{
            if(previous<1100 && bee.ms>=1100){
                crop(bee.slot).milestones|=4;
                garden.history(garden.plots[bee.slot]).milestones|=4;dirty=true;
            }
            if(bee.ms>=2200)bee.slot=-1;
        }
    }
}
void restBesideBasket();
void advanceJob(unsigned delta){
    auto& w=garden.work;
    if(w.task==Task::Rest)return;
    if(w.slot>=3 || garden.plots[w.slot]!=w.species){stopTask();return;}
    unsigned prev=w.ms;w.ms+=delta;
    if(prev<pickTime && w.ms>=pickTime){
        auto& p=crop(w.slot);
        switch(w.task){
        case Task::Pick:
            w.picked=pickCrop(w.slot);if(!w.picked){stopTask();return;}break;
        case Task::Feed:case Task::Water:
            if(!needsSeed(w.slot) && !p.autumnMs && !ripe(p,w.species)){
                p.age+=w.task==Task::Feed?6:2;record(p,w.species);
                garden.history(w.species).milestones|=p.milestones;
            }
            break;
        case Task::Mist:w.pestMask&=~(1u<<w.slot);break;
        case Task::Sow:p.seasonStart=p.age;w.seedMask&=~(1u<<w.slot);break;
        default:break;
        }
        dirty=true;
    }
    if(w.ms>=jobDuration){
        if(w.task==Task::Pick && w.picked && w.species==Radish)crop(w.slot).autumnMs=1250;
        if(w.task==Task::Pick && w.picked)restBesideBasket();
        stopTask();dirty=true;
    }
}
void advanceWork(unsigned delta){advanceVisit(delta);advanceJob(delta);}
PointF bedFootAt(float x){
    float inset=std::min(7.f,bedWidth*.4f);
    x=std::clamp(x,bedLeft()+inset,bedLeft()+bedWidth-inset);
    return {x,catWalkY()};
}
PointF catHome(){
    float f=stroll.where();
    return bedFootAt(bedLeft()+(f<0?std::min(17.f,bedWidth*.12f):f*bedWidth));
}
PointF melonFootAt(float x){
    if(x>=bedLeft() && x<=bedLeft()+bedWidth)return {x,catWalkY()};
    return {x,runnerFloor(x)};
}
PointF basketFoot(){return {bedLeft()+std::min(38.f,bedWidth*.30f),surfaceY()+7};}
PointF mixPosition(PointF a,PointF b,float t){return {a.X+(b.X-a.X)*t,a.Y+(b.Y-a.Y)*t};}
struct CatRoute {
    PointF home=catHome(),goal=home;
    float ground=0,climb=0;
    CatRoute(){
        auto& w=garden.work;
        if(w.task==Task::Rest)return;
        goal=bedFootAt(bedLeft()+bedWidth*(w.slot+.5f)/3-10);
        if(w.task==Task::Pick && runner(w.species)){
            int dir=runnerDirection(w.slot);
            goal=melonFootAt(std::clamp(runnerHarvestX(w.slot)-dir*5,9.f,width/scale-9));
        }
        if(w.task==Task::Pick && trained(w.species)){
            int harvestIndex=int(crop(w.slot).crops)-(w.picked?1:0);
            float d=w.species==Grape?grapeClusterDistance():nodeDistance(w.species==Tomato?5+harvestIndex%3:6);
            climb=std::min(shootLength(),d);
            auto root=shootPoint(0);goal=bedFootAt(root.X);
        }
        ground=std::hypot(goal.X-home.X,goal.Y-home.Y);
    }
    float length()const{return ground+climb;}
    PointF sample(float distance)const{
        if(distance<=ground || climb<=0)return mixPosition(home,goal,std::clamp(distance/std::max(.01f,ground),0.f,1.f));
        float d=distance-ground;auto root=shootPoint(0),p=shootPoint(d);
        float release=ease(d/24);
        return {p.X+(goal.X-root.X)*(1-release),p.Y+(goal.Y-root.Y)*(1-release)+15*release};
    }
};
float jobTravel(float t){return ease(t/1320)*(1-ease((t-1870)/1320));}
PointF catStopAtBasket(const CatRoute& route){
    PointF basket=basketFoot();
    float side=route.goal.X>=basket.X?1.f:-1.f;
    return bedFootAt(basket.X+side*10.f);
}
void restBesideBasket(){
    auto stand=catStopAtBasket(CatRoute());
    garden.restPosition=std::clamp((stand.X-bedLeft())/bedWidth,0.f,1.f);
}
PointF catPosition(const CatRoute& route,float t){
    float d=route.length()*jobTravel(t);PointF p=route.sample(d);
    if(garden.work.task==Task::Pick && t>1870){
        // Return along the same support, then walk directly to the near rim.
        // On a very short route the trip to the basket can be longer than the trip to the plant.
        auto stand=catStopAtBasket(route);
        float progress=route.climb>0 ? 1-std::min(1.f,d/std::max(.01f,route.ground)) : ease((t-1870)/1320);
        if(d<=route.ground || route.climb==0)
            p=mixPosition(route.goal,stand,progress);
        if(t>=3190)p=stand;
    }
    if(garden.work.task==Task::Pick && runner(garden.work.species))return melonFootAt(p.X);
    if(d<=route.ground || route.climb<=0)return bedFootAt(p.X);
    float inset=15.f*ease((d-route.ground)/18.f);
    p.X=std::clamp(p.X,inset,width/scale-inset);
    p.Y=std::clamp(p.Y,32.f,height/scale-.55f/scale);
    return p;
}
PointF employeeFoot(){return catPosition(CatRoute(),float(garden.work.ms));}
// The saved job clock keeps its original contact/deposit marks. Only the
// approach and return stretch for a long climb. Bees use wall time throughout.
void stepEmployee(double seconds){
    stroll.step(float(seconds));kite.step(float(seconds));
    double ms=seconds*1000;
    beeRemainder+=ms;auto bd=unsigned(beeRemainder);beeRemainder-=bd;advanceVisit(bd);
    if(garden.work.task==Task::Rest){workRemainder=0;return;}
    auto t=garden.work.ms;
    double stretch=std::clamp(CatRoute().length()/87.,1.,32.);
    double position=t+workRemainder;
    for(unsigned limit:{1320u,1870u,3190u,jobDuration}){
        if(position>=limit)continue;
        double rate=limit==1320 || limit==3190?stretch:
                    limit==1870 && garden.work.task==Task::Water?2.4:1.;

        double advance=std::min(ms/rate,limit-position);
        position+=advance;ms-=advance*rate;
        if(ms<.00001)break;
    }
    auto next=unsigned(position);workRemainder=position-next;advanceJob(next-t);
}
void catSprite(Graphics& g,int tile,PointF foot,float extent,float opacity=1){
    ImageAttributes attr;
    ColorMatrix m={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,opacity,0},{0,0,0,0,1}}};attr.SetColorMatrix(&m);
    g.DrawImage(gardenerArt.get(),RectF(foot.X-extent*.5f,foot.Y-extent*94/96,extent,extent),
                float(tile%3*96),float(tile/3*96),96.f,96.f,UnitPixel,&attr);
}
void miniature(Graphics& g,unsigned s,PointF at,float size){
    if(runner(s)){gourdSprite(g,s,3,{at.X-size*.5f,at.Y-size*.5f,size,size});return;}
    if(s==Grape){sprite(g,3,{at.X,at.Y-size*.5f},size,0,1);return;}
    if(s==Potato || s==Radish){bedSprite(g,s==Potato?4:3,RectF(at.X-size*.5f,at.Y-size*.5f,size,size));return;}
    Color tint=s==Tomato?Color(255,211,83,51):Color(255,145,126,76);
    SolidBrush skin(tint),gleam(Color(205,235,193,139));
    float r=size*(s==Tomato?.30f:.22f);
    g.FillEllipse(&skin,at.X-r,at.Y-r,2*r,2*r);g.FillEllipse(&gleam,at.X-r*.55f,at.Y-r*.56f,r*.5f,r*.4f);
    line(g,Color(255,105,130,59),.8f,{at.X,at.Y-r},{at.X+1,at.Y-r-1.5f});
}
void drawBasket(Graphics& g){
    auto at=basketFoot();catSprite(g,5,at,25);
    for(int i=0;i<3;i++)if(garden.work.pestMask&(1u<<i)){
        float x=bedLeft()+bedWidth*(i+.5f)/3;
        SolidBrush aphid(Color(225,108,119,55));
        g.FillEllipse(&aphid,x-2,surfaceY()-4,1.7f,1.3f);
        g.FillEllipse(&aphid,x+1,surfaceY()-5,1.5f,1.2f);
    }
    int n=0;for(unsigned s:cropsAvailable)if(garden.stock(s)){
        miniature(g,s,{at.X-5+float(n%3)*4.4f,at.Y-8-(n/3)*2.f},8.5f);++n;
    }
}
#include "cat_motion.inc"
void drawKite(Graphics& g,PointF paw){
    float reach=kite.reach();if(reach<.006f)return;
    float sway=std::sin(kite.time*2.1f),side=float(kite.side);
    PointF top{paw.X+side*(34+7*sway)*reach,std::max(9.f,paw.Y-(42+4*std::sin(kite.time*2.7f))*reach)};
    Pen thread(Color(BYTE(185*reach),115,108,79),.72f);
    g.DrawBezier(&thread,paw,{paw.X+(top.X-paw.X)*.4f,paw.Y-4*reach},
                 {top.X-side*6*reach,top.Y+16*reach},top);
    auto pose=g.Save();g.TranslateTransform(top.X,top.Y);g.RotateTransform(side*(12+9*sway));
    g.ScaleTransform(reach,reach);
    PointF peak{0,-6},west{-6,0},east{6,0},bottom{0,9};
    PointF left[]={peak,west,bottom},right[]={peak,east,bottom};
    SolidBrush ochre(Color(255,218,158,86)),red(Color(255,173,91,65));
    g.FillPolygon(&ochre,left,3);g.FillPolygon(&red,right,3);
    line(g,Color(230,242,210,153),.55f,west,east);line(g,Color(230,242,210,153),.55f,peak,bottom);
    PointF end{side*(4+3*sway),17};
    Pen ribbon(Color(235,149,129,92),.7f);
    g.DrawBezier(&ribbon,bottom,{side*2,11},{end.X-side*3,15},end);
    PointF bow[]={{end.X-2,end.Y-1.8f},{end.X+2,end.Y+.8f},{end.X+1.8f,end.Y-1.6f},{end.X-2,end.Y+.7f}};
    g.FillPolygon(&ochre,bow,4);g.Restore(pose);
}
void drawWateringCan(Graphics& g,PointF paw,float t,float grip){
    float sign=catFacing.body.x<0?-1.f:1.f;
    float tip=ease((t-1240)/230)*(1-ease((t-1720)/180));
    float angle=tip*31-.5f;
    auto pose=g.Save();g.TranslateTransform(paw.X,paw.Y);g.ScaleTransform(sign*grip,grip);g.RotateTransform(angle);
    Pen handle(Color(255,72,111,101),1.1f);g.DrawEllipse(&handle,-4.f,-1.7f,4.f,4.8f);
    PointF spout[]={{2,2},{4.1f,2.7f},{7.5f,-1.7f},{6.7f,-2.2f},{3,1}};
    SolidBrush metal(Color(255,112,156,145));g.FillPolygon(&metal,spout,5);
    LinearGradientBrush glaze(PointF(-2,1),PointF(3,4),Color(255,162,187,162),Color(255,75,126,117));
    g.FillRectangle(&glaze,-2.f,-.3f,5.5f,4.8f);g.FillEllipse(&glaze,-2.f,3.5f,5.5f,2.f);
    line(g,Color(255,196,208,175),.85f,{-2.f,-.2f},{3.5f,-.2f});
    line(g,Color(255,84,119,104),1.4f,{6.2f,-2.6f},{8.f,-.9f});
    g.Restore(pose);
    if(tip<.02f)return;
    float a=angle*.017453293f;
    PointF mouth{paw.X+sign*grip*(7*std::cos(a)+1.6f*std::sin(a)),paw.Y+grip*(7*std::sin(a)-1.6f*std::cos(a))};
    float soilY=surfaceY()+2;
    for(int i=0;i<6;i++){
        float f=std::fmod((t-1240)/250.f+i/6.f,1.f);
        PointF drop{mouth.X+sign*(3+i%3)*f,mouth.Y+(soilY-mouth.Y)*f*f};
        line(g,Color(BYTE(205*tip*(1-.6f*f)),132,189,194),.75f,{drop.X-.28f*sign,drop.Y-.9f},drop);
    }
}
void drawEmployee(Graphics& g){
    auto& w=garden.work;
    PointF foot=employeeFoot();float t=float(w.ms);
    PointF paw=drawCatRig(g,foot);
    if(kite.active)drawKite(g,paw);
    if(w.task==Task::Water){
        float grip=ease((t-930)/310)*(1-ease((t-1950)/320));
        if(grip>.01f)drawWateringCan(g,paw,t,grip);
    }
    if(w.task==Task::Pick && w.picked){
        if(runner(w.species)){
            auto fruit=runnerFruitAt(w.slot,float(profiles[w.species].ripening));
            float gather=ease((t-pickTime)/340),drop=ease((t-3030)/190);
            fruit.size+=(20-fruit.size)*gather;fruit.size+=(9-fruit.size)*drop;
            fruit.tilt*=1-gather;
            auto basket=basketFoot();float towardBasket=basket.X>=foot.X?1.f:-1.f;
            auto push=mixPosition(fruit.center,{foot.X+towardBasket*12,foot.Y+1-fruit.size*.45f},gather);
            fruit.center=mixPosition(push,{basket.X,basket.Y-8},drop);
            fruit.center.Y-=std::sin(drop*3.14159f)*8;
            fruit.draw(g);return;
        }
        if(w.species==Radish && t<pickTime+360){
            float u=ease((t-pickTime)/360);
            float fit=std::min(1.f,bedWidth/216.f);
            float size=61*fit+(12-61*fit)*u;
            float rootX=bedLeft()+bedWidth*(w.slot+.5f)/3;
            PointF top=mixPosition({rootX-.013f*61*fit,surfaceY()-6*fit},{paw.X,paw.Y-6},u);
            top.Y-=std::sin(u*3.14159f)*4;
            auto raised=g.Save();
            g.SetClip(RectF(0,0,width/scale,soilBottom()),CombineModeIntersect);
            bedSprite(g,3,RectF(top.X-size*.5f,top.Y,size,size));
            g.TranslateTransform(top.X+.013f*size,top.Y);g.ScaleTransform(size/61,size/61);
            drawRadish(g,float(seasonAge(crop(w.slot),Radish)),0,1-u);
            g.Restore(raised);return;
        }
        float deposit=ease((t-3030)/165);
        auto basket=basketFoot();auto fruit=mixPosition(paw,{basket.X,basket.Y-8},deposit);
        fruit.Y-=3.6f*std::sin(3.14159f*deposit);miniature(g,w.species,fruit,12-3*deposit);
    }
    if(w.task==Task::Mist || w.task==Task::Feed || w.task==Task::Sow){
        float grip=ease((t-930)/310)*(1-ease((t-1950)/320));
        if(grip>.01f){
            auto prop=g.Save();g.TranslateTransform(paw.X,paw.Y);g.ScaleTransform(grip*(catFacing.body.x<0?-1.f:1.f),grip);
            g.RotateTransform((w.task==Task::Mist?-12.f:40.f)*ease((t-1290)/320));
            if(w.task==Task::Mist){
                SolidBrush glass(Color(248,128,157,137)),shine(Color(224,209,222,182));
                g.FillEllipse(&glass,-2.f,-.4f,5.3f,5.f);g.FillEllipse(&shine,-1.f,.3f,1.4f,2.3f);
                line(g,Color(255,128,106,75),1.3f,{.7f,0},{.8f,-2.2f});
                line(g,Color(255,149,130,91),1.1f,{.5f,-2.2f},{3.f,-2.2f});
            }else{
                SolidBrush linen(Color(255,183,151,98));g.FillEllipse(&linen,-1.8f,-.4f,5.f,4.7f);
                line(g,Color(255,117,102,68),.8f,{-.2f,-.1f},{2.f,-.1f});
            }
            g.Restore(prop);
        }
    }
    if(t>1100 && t<2110 && (w.task==Task::Mist || w.task==Task::Feed || w.task==Task::Sow)){
        for(int i=0;i<5;i++){
            float f=std::fmod((t-1100)/520.f+i*.21f,1.f);
            bool mist=w.task==Task::Mist;
            SolidBrush dot(mist?Color(BYTE(140*(1-f)),159,204,195):Color(BYTE(220*(1-f)),166,132,71));
            g.FillEllipse(&dot,paw.X+catFacing.body.x*(f*(mist?11:4)+i*.4f),paw.Y+(mist?-3*f:11*f*f)+std::sin(i*2.f)*2,1.6f,1.4f);
        }
    }
}
