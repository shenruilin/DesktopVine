struct BedPlacement {
    wchar_t device[CCHDEVICENAME]{};
    float x=1,y=1;
    DWORD letters=1;
} placement;
HMONITOR bedMonitor=nullptr;

BOOL CALLBACK matchMonitor(HMONITOR m,HDC,LPRECT,LPARAM){
    MONITORINFOEXW info{};info.cbSize=sizeof(info);
    if(GetMonitorInfoW(m,&info) && wcscmp(info.szDevice,placement.device)==0){
        bedMonitor=m;return FALSE;
    }
    return TRUE;
}
void readPlacement(){
    DWORD size=sizeof(placement);BedPlacement p;
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"BedPlacement",RRF_RT_REG_BINARY,nullptr,&p,&size)
       && size==sizeof(p) && p.x>=0 && p.x<=1 && p.y>=0 && p.y<=1){
        p.device[CCHDEVICENAME-1]=0;placement=p;placement.y=1;
    }
    if(placement.device[0])EnumDisplayMonitors(nullptr,nullptr,matchMonitor,0);
}
void writePlacement(){
    auto docked=placement;docked.y=1;
    RegSetKeyValueW(HKEY_CURRENT_USER,key,L"BedPlacement",REG_BINARY,&docked,sizeof(docked));
}
void selectWorkArea(HMONITOR monitor){
    MONITORINFOEXW info{};info.cbSize=sizeof(info);
    if(!monitor || !GetMonitorInfoW(monitor,&info)){
        monitor=MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY);
        if(!GetMonitorInfoW(monitor,&info))return;
    }
    bedMonitor=monitor;work=info.rcWork;width=work.right-work.left;height=work.bottom-work.top;
    UINT dpi=96,dpiY=96;
    if(FAILED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dpi,&dpiY)))dpi=96;
    scale=dpi/96.f;
}
float bedLeft(){return std::max(0.f,width/scale-bedWidth)*placement.x;}
float bedBottom(){return 9+std::max(0.f,height/scale-9)*placement.y;}
float surfaceY(){return std::max(0.f,bedBottom()-9-BedLift*lift);}
float soilBottom(){return std::min(height/scale,surfaceY()+9+BedLift*lift);}
float rootX(){return bedLeft()+bedWidth*5/6;}
int edgeSign(){return bedLeft()+bedWidth*.5f<width/scale*.5f?-1:1;}
float edgeX(){return edgeSign()>0?width/scale-5:5;}
float approach(){return std::abs(edgeX()-rootX());}
float dropDistance(){return std::max(0.f,height/scale-bedBottom());}
float edgeRise(){return std::max(0.f,height/scale-14);}
float upright(){return dropDistance()+approach()+edgeRise();}
float route(){return upright()+width/scale*.56f;}
PointF supportedPoint(float d){
    const float reach=approach(),rise=edgeRise(),sign=float(edgeSign()),base=height/scale-9;
    const float drop=dropDistance();
    if(d<drop)return {rootX()+sign*3*std::sin(d/drop*3.14159f),base-drop+d};
    d-=drop;
    float phase=noise(1)*5;
    // A quarter circle joins the low runner and the upright stem at their common tangent.
    float radius=std::min({22.f,reach*.65f,rise*.45f});
    float bendStart=reach-radius;
    if(d<bendStart){
        float wave=std::min({1.f,d/22,(bendStart-d)/22});
        return {rootX()+sign*d,base-wave*(3+2*std::sin(d/26+phase))};
    }
    if(radius>0 && d<reach+radius){
        float a=(d-bendStart)/(2*radius)*1.5707963f;
        return {edgeX()-sign*radius*(1-std::sin(a)),base-radius*(1-std::cos(a))};
    }
    if(d<=reach+rise){
        float up=d-reach;
        float fade=std::clamp(std::min((up-radius)/36,(rise-up)/32),0.f,1.f);
        float wiggle=14*std::sin(up/43+phase)+10*std::sin(up/79-phase)+5*std::sin(up/18);
        return {edgeX()+sign*wiggle*fade,base-up};
    }
    float across=d-reach-rise;
    return {edgeX()-sign*across,base-rise+std::min(1.f,across/24)*(7*std::sin(across/31)+6*std::sin(across/59))};
}


// The root follows the soil. Existing nodes keep their screen position and settle
// toward the new support with gravity; attachments use these same samples.
struct VineNode { PointF pos;float fallSpeed=0,climb=0;bool detached=false,recovering=false; };
std::vector<VineNode> settling;
constexpr float nodeStep=12;
PointF point(float d){
    if(settling.size()<2 || d<0 || d>(settling.size()-1)*nodeStep)return supportedPoint(d);
    size_t i=std::min(size_t(d/nodeStep),settling.size()-2);
    float t=d/nodeStep-i;
    auto a=settling[i].pos,b=settling[i+1].pos;
    return {a.X+(b.X-a.X)*t,a.Y+(b.Y-a.Y)*t};
}
void captureVine(float end){
    if(!settling.empty())return;
    size_t count=size_t(std::ceil(end/nodeStep))+2;
    settling.reserve(count);
    for(size_t i=0;i<count;i++)settling.push_back({supportedPoint(i*nodeStep)});
}
float advanceTowards(float current,float goal,float step){
    return current+std::clamp(goal-current,-step,step);
}
bool settleVine(float dt){
    if(settling.empty())return false;
    bool moving=false;
    const float floor=height/scale-9,foot=dropDistance()+approach();
    for(size_t i=0;i<settling.size();i++){
        auto& n=settling[i];float d=i*nodeStep;
        PointF aim=supportedPoint(d);
        if(!i){n.pos=aim;continue;}
        if(n.detached){
            n.fallSpeed=std::min(n.fallSpeed+2800*dt,1900.f);
            n.pos.Y=std::min(floor,n.pos.Y+n.fallSpeed*dt);
            if(n.pos.Y>=floor-.5f){n.detached=false;n.recovering=true;n.climb=0;}
            moving=true;continue;
        }
        if(n.recovering && d>foot){
            aim=supportedPoint(foot+n.climb);
            if(std::abs(aim.X-n.pos.X)<32)n.climb+=dt*(780+d*.3f);
            if(n.climb>=d-foot)n.recovering=false;
        }else n.recovering=false;
        float blend=1-std::exp(-dt*(8+10*std::exp(-d/50)));
        float dx=aim.X-n.pos.X,dy=aim.Y-n.pos.Y;
        n.pos.X+=dx*blend;
        if(dy>1){
            n.fallSpeed=std::min(n.fallSpeed+3000*dt,2000.f);
            n.pos.Y=advanceTowards(n.pos.Y,aim.Y,std::min(dy*blend,n.fallSpeed*dt));
        }else{
            n.fallSpeed=0;n.pos.Y+=dy*blend;
        }
        if(n.recovering || std::abs(dx)+std::abs(dy)>.65f)moving=true;
    }
    return moving;
}
