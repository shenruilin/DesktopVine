#define _WIN32_WINNT 0x0A00
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commctrl.h>
#include <shellscalingapi.h>
#include <shlwapi.h>
#include <memory>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "growth.h"
#include "motion.h"
using namespace Gdiplus;

namespace {
constexpr wchar_t StateKey[] = L"Software\\DesktopVine";
constexpr wchar_t RunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr UINT TrayEvent = WM_APP + 1;
constexpr int Band = 55;
constexpr float BedLift=58.f;
Garden garden;
GardenMotion motion;
bool vegetable(unsigned s){return s==Potato || s==Radish;}
bool trained(unsigned s){return s==Grape || s==MorningGlory || s==Tomato;}
bool allowed(int slot,unsigned s){return slot>=0 && slot<3 && (vegetable(s) || runner(s) || (slot==2 && trained(s)));}
Plant& crop(int slot){
    unsigned s=garden.plots[slot];
    return trained(s)?garden.plants[s]:garden.vegetables[slot];
}
PlotAges plotAges(){
    PlotAges ages{};
    for(int i=0;i<3;i++)if(garden.plots[i]!=Empty)ages[i]=double(crop(i).age);
    return ages;
}
float displayedSeasonAge(int slot){
    const Plant& p=crop(slot);
    double age=p.autumnMs?double(p.lastCrop):motion.ticking?motion.shown[slot]:double(p.age);
    return float(std::max(0.,age-double(p.seasonStart)));
}
void rollDay(){SYSTEMTIME t;GetLocalTime(&t);DWORD d=t.wYear*10000+t.wMonth*100+t.wDay;
    if(d!=garden.day){garden.day=d;garden.today=0;}}
float bedWidth=182,lift=0,liftStart=0,liftTarget=0;
ULONGLONG liftTick=0;
int menuSlot=2;

HWND host, side, top, ground, helper;
RECT work;
UINT taskbarCreated;
float scale = 1;
int width, height;
bool dirty;
NOTIFYICONDATAW tray{sizeof(tray)};
const wchar_t* key = StateKey;

Language loadLanguage(){
    wchar_t value[32]{};DWORD size=sizeof(value);
    LSTATUS status=RegGetValueW(HKEY_CURRENT_USER,key,L"Language",RRF_RT_REG_SZ,nullptr,value,&size);
    // Older installers recorded the selection only in their uninstall entry.
    if(status==ERROR_FILE_NOT_FOUND && key==StateKey){
        constexpr wchar_t previousSetup[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{30649BE5-F47C-480A-AB3B-9AA51E752165}_is1";
        size=sizeof(value);
        status=RegGetValueW(HKEY_CURRENT_USER,previousSetup,L"Inno Setup: Language",RRF_RT_REG_SZ,nullptr,value,&size);
    }
    return status==ERROR_SUCCESS && wcscmp(value,L"chinesesimp")==0?Language::SimplifiedChinese:Language::English;
}
bool saveLanguage(Language choice){
    const wchar_t* value=choice==Language::English?L"english":L"chinesesimp";
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Language",REG_SZ,value,
                           DWORD((wcslen(value)+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}

bool load(Garden& value) {
    DWORD size = sizeof(value);
    Garden candidate;
    if (RegGetValueW(HKEY_CURRENT_USER,key,L"Garden",RRF_RT_REG_BINARY,nullptr,&candidate,&size))return false;
    bool legacy=candidate.version<5;
    if(candidate.version==1 && size==24) {
        candidate.version=3;
        candidate.plants[Grape].age=candidate.presses;
        record(candidate.plants[Grape],Grape);
    } else if(candidate.version==2){
        struct OldPlant {uint64_t age, trim, crop;uint32_t cuts,crops,marks;};
        struct OldGarden {uint32_t version,seed;uint64_t presses;uint32_t paused,hidden,active;OldPlant plants[4];};
        if(size!=sizeof(OldGarden))return false;
        OldGarden old;std::memcpy(&old,&candidate,sizeof(old));
        if(old.active>=4)return false;
        candidate=Garden{};candidate.seed=old.seed;candidate.presses=old.presses;
        candidate.paused=old.paused;candidate.hidden=old.hidden;candidate.active=old.active;
        for(unsigned i=0;i<4;i++){
            auto& n=candidate.plants[i];auto& o=old.plants[i];
            n.age=o.age;n.lastTrim=o.trim;n.lastCrop=o.crop;n.cuts=o.cuts;n.crops=o.crops;n.milestones=o.marks;
            if(i==Potato)n.seasonStart=o.crop;
            record(n,i);
        }
    } else if(candidate.version==3 && size==offsetof(Garden,plants)+4*sizeof(Plant)){
        if(candidate.active>=4)return false;
    } else if(candidate.version==4 && size==offsetof(Garden,work)){
        candidate.version=5;
    } else if(candidate.version==5 && size==offsetof(Garden,runnerHistory)){
        candidate.version=6;
    } else if(candidate.version!=6 || size!=sizeof(candidate))return false;
    if(size<offsetof(Garden,work)){
        candidate.plots[2]=candidate.active==Potato?Grape:candidate.active;
        candidate.active=candidate.plots[2];candidate.vegetables[0]=candidate.plants[Potato];
        candidate.version=5;
    }
    candidate.version=6;
    for(int i=0;i<3;i++){
        if(candidate.plots[i]==LegacyCabbage){
            candidate.plots[i]=Empty;
            candidate.vegetables[i]=Plant{};
        }
        if(candidate.plots[i]!=Empty && !allowed(i,candidate.plots[i]))return false;
    }
    if(candidate.active>LegacyCabbage)return false;
    if(legacy)for(unsigned s=0;s<originalSpecies;s++)candidate.work.basket[s]=candidate.plants[s].crops;
    if(candidate.active==LegacyCabbage)
        candidate.active=trained(candidate.plots[2])?candidate.plots[2]:Grape;
    auto& job=candidate.work;
    if(job.task>Task::Water || job.slot>=3 || (job.task!=Task::Rest && !allowed(job.slot,job.species)))return false;
    if(!std::isfinite(candidate.restPosition) || candidate.restPosition>1 || candidate.restPosition<0)candidate.restPosition=-1;
    value = candidate; return true;
}
bool save() {
    if (RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Garden",REG_BINARY,&garden,sizeof(garden)) != ERROR_SUCCESS)
        return false;
    dirty = false;
    KillTimer(host,1);
    return true;
}
bool autoStart() {
    return RegGetValueW(HKEY_CURRENT_USER,RunKey,L"DesktopVine",RRF_RT_REG_SZ,nullptr,nullptr,nullptr)==ERROR_SUCCESS;
}
bool setAuto(bool enabled) {
    if (!enabled) return RegDeleteKeyValueW(HKEY_CURRENT_USER,RunKey,L"DesktopVine")==ERROR_SUCCESS;
    wchar_t exe[32768];
    DWORD length=GetModuleFileNameW(nullptr,exe,32768);
    if (!length || length>=32768) return false;
    std::wstring command=L"\""+std::wstring(exe)+L"\"";
    return RegSetKeyValueW(HKEY_CURRENT_USER,RunKey,L"DesktopVine",REG_SZ,command.c_str(),
                          DWORD((command.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
float noise(int n) {
    uint32_t x=uint32_t(n)*0x9e3779b9u+garden.seed+garden.active*8191;
    x^=x>>16; x*=0x7feb352du; x^=x>>15; return (x&65535)/65535.f;
}
#include "layout.inc"
void line(Graphics& g,Color color,float size,PointF a,PointF b) {
    Pen p(color,size); p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound);g.DrawLine(&p,a,b);
}
std::unique_ptr<Bitmap> runnerArt;
std::unique_ptr<Bitmap> art,leafArt,smallLeaves,bedArt,rosetteArt,gardenerArt,morningArt;
bool prepareLeaves(){
    smallLeaves=std::make_unique<Bitmap>(128,128,PixelFormat32bppPARGB);
    Graphics g(smallLeaves.get());
    g.SetCompositingMode(CompositingModeSourceCopy);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    return g.DrawImage(leafArt.get(),Rect(0,0,128,128),0,0,384,384,UnitPixel)==Ok;
}
bool loadArt(HINSTANCE instance,int id,UINT w,UINT h,std::unique_ptr<Bitmap>& output) {
    HRSRC resource=FindResourceW(instance,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!resource)return false;
    auto data=static_cast<const BYTE*>(LockResource(LoadResource(instance,resource)));
    IStream* stream=SHCreateMemStream(data,SizeofResource(instance,resource));
    if(!stream)return false;
    {
        Bitmap decoded(stream);
        if(decoded.GetLastStatus()==Ok && decoded.GetWidth()==w && decoded.GetHeight()==h)
            output.reset(decoded.Clone(0,0,int(w),int(h),PixelFormat32bppPARGB));
    }
    stream->Release();
    return output && output->GetLastStatus()==Ok;
}
// Each tile is anchored at the actual petiole, not at its bounding-box centre.
void sprite(Graphics& g,int tile,PointF anchor,float extent,float rotation,float opacity) {
    static constexpr float pin[]={.50f,.583f,.498f,.533f,.504f,.457f};
    auto state=g.Save();
    g.TranslateTransform(anchor.X,anchor.Y);
    g.RotateTransform(rotation);
    ImageAttributes attr;
    attr.SetWrapMode(WrapModeTileFlipXY);
    if(opacity<1){
        ColorMatrix matrix={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,opacity,0},{0,0,0,0,1}}};
        attr.SetColorMatrix(&matrix);
    }
    g.DrawImage(art.get(),RectF(-extent*pin[tile],-extent/96,extent,extent),(tile%3)*96.f,(tile/3)*96.f,96.f,96.f,UnitPixel,&attr);
    g.Restore(state);
}
float ease(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
void paintedLeaf(Graphics& g,PointF base,float length,float angle,int id,float open,float autumn=0,float fade=1,unsigned species=SpeciesCount) {
    if(species==SpeciesCount)species=garden.active;
    const int pose=1+std::min(2,int(noise(id+53)*3));
    constexpr float anchors[4][4]={{.523f,.582f,.604f,.727f},{.537f,.494f,.518f,.573f},
                                    {.487f,.504f,.488f,.574f},{.520f,.538f,.602f,.574f}};
    auto state=g.Save();
    g.TranslateTransform(base.X,base.Y);g.RotateTransform(angle*57.29578f-90);
    g.SetInterpolationMode(InterpolationModeBilinear);
    float extent=length*1.38f;
    float mix=ease((open-.16f)/.54f);
    auto poseLayer=[&](int col,float alpha){
        if(alpha<=0)return;
        ImageAttributes attr;
        ColorMatrix mat={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,alpha,0},{0,0,0,0,1}}};
        mat.m[0][0]=1+.22f*autumn;mat.m[1][0]=.29f*autumn;
        mat.m[1][1]=1-.37f*autumn;mat.m[2][2]=1-.55f*autumn;
        mat.m[3][3]*=fade;
        bool tint=autumn>0 || alpha<1 || fade<1;
        if(tint)attr.SetColorMatrix(&mat);
        bool small=length*scale<30;
        float cell=small?32.f:96.f;
        g.DrawImage(small?smallLeaves.get():leafArt.get(),RectF(-extent*anchors[species][col],-extent/96,extent,extent),
                    col*cell,species*cell,cell,cell,UnitPixel,tint?&attr:nullptr);
    };
    poseLayer(0,1-mix);poseLayer(pose,mix);g.Restore(state);
}
#include "pollinator.inc"
#include "botanical.inc"
#include "runners.inc"
#include "bed.inc"
#include "letters.inc"
#include "gardener.inc"
struct PaintedArea {
    RECT rect{};
    std::vector<BYTE> alpha;
    bool contains(POINT p) const {
        if(!PtInRect(&rect,p))return false;
        int w=rect.right-rect.left;
        for(int y=std::max(0,int(p.y-rect.top)-2);y<=std::min(int(rect.bottom-rect.top)-1,int(p.y-rect.top)+2);y++)
            for(int x=std::max(0,int(p.x-rect.left)-2);x<=std::min(w-1,int(p.x-rect.left)+2);x++)
                if(alpha[y*w+x]>30)return true;
        return false;
    }
};
PaintedArea sideArea,topArea,groundArea;
HHOOK mouseHook;
constexpr UINT PlantMenu=WM_APP+2, BrushLeaves=WM_APP+3, MoveBed=WM_APP+4, DragBed=WM_APP+5;
struct SoilGesture {
    bool held=false,dragged=false,queued=false,inspecting=false;
    POINT start{},latest{};
    float gripX=0,gripY=0;
} gesture;
bool dropping=false,peekPinned=false;
double layoutClock=0;
float dropSpeed=0;
void animateLayout(){
    if(!layoutClock){layoutClock=GardenMotion::now();SetTimer(host,7,16,nullptr);}
}
void advanceLayout(float dt){
    if(dropping){
        float range=std::max(1.f,height/scale-9),gap=range*(1-placement.y);
        dropSpeed=std::min(2400.f,dropSpeed+dt*3400);
        float step=std::min(dropSpeed,std::max(36.f,gap*15))*dt;
        placement.y=std::min(1.f,placement.y+step/range);
        if(placement.y>=1){placement.y=1;dropping=false;}
    }
    bool moving=settleVine(dt);
    if(!gesture.dragged && !moving && !dropping){
        settling.clear();KillTimer(host,7);layoutClock=0;
    }
}
void dragTo(POINT pt){
    const int oldSide=edgeSign();
    HMONITOR dest=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
    bool climbing=garden.plots[2]==Grape || garden.plots[2]==MorningGlory;
    if(climbing && bedMonitor==dest)captureVine(shootLength());
    else settling.clear();
    selectWorkArea(dest);
    updateBedWidth();
    float dx=width/scale-bedWidth,dy=height/scale-9;
    float left=(pt.x-work.left)/scale-gesture.gripX*bedWidth;
    float bottom=(pt.y-work.top)/scale-gesture.gripY;
    placement.x=dx>0?std::clamp(left/dx,0.f,1.f):1;
    placement.y=dy>0?std::clamp((bottom-9)/dy,0.f,1.f):1;
    if(oldSide!=edgeSign()){
        for(size_t i=1;i<settling.size();i++){
            auto& n=settling[i];
            n.detached=i*nodeStep>65 && n.pos.Y<height/scale-35;
            n.recovering=!n.detached;n.climb=0;n.fallSpeed=0;
        }
    }
    if(!settling.empty()){
        auto root=supportedPoint(0),oldRoot=settling.front().pos;
        for(size_t i=0;i<settling.size();i++){
            auto& n=settling[i];float d=i*nodeStep,attached=1-ease(d/95);
            n.pos.X+=(root.X-oldRoot.X)*attached;n.pos.Y+=(root.Y-oldRoot.Y)*attached;
            if(!n.detached && !n.recovering && d>dropDistance()+35 && d<dropDistance()+approach()-15
                && n.pos.Y<height/scale-44){n.detached=true;n.fallSpeed=0;}
        }
        animateLayout();
    }
    MONITORINFOEXW m{};m.cbSize=sizeof(m);
    if(GetMonitorInfoW(bedMonitor,&m))wcscpy_s(placement.device,m.szDevice);
}

LRESULT CALLBACK mouseProc(int code,WPARAM event,LPARAM data){
    static bool grabbed=false;
    if(code==HC_ACTION && (event==WM_LBUTTONDOWN || event==WM_LBUTTONUP)){
        POINT pt=reinterpret_cast<MSLLHOOKSTRUCT*>(data)->pt;
        if(event==WM_LBUTTONDOWN && !garden.hidden && onSoil(pt)){
            gesture.held=true;gesture.dragged=false;gesture.inspecting=false;gesture.start=gesture.latest=pt;
            gesture.gripX=((pt.x-work.left)/scale-bedLeft())/bedWidth;
            gesture.gripY=(pt.y-work.top)/scale-bedBottom();
            SetTimer(host,6,200,nullptr);return 1;
        }
        if(event==WM_LBUTTONUP && gesture.held){
            gesture.held=false;KillTimer(host,6);
            if(gesture.dragged){
                dragTo(pt);storeCane();gesture.dragged=false;dropping=true;dropSpeed=0;animateLayout();writePlacement();
            }else if(gesture.inspecting){
                peekPinned=false;PostMessageW(host,MoveBed,0,0);
            }else{
                peekPinned=!peekPinned;PostMessageW(host,MoveBed,peekPinned,0);
            }
            return 1;
        }
    }
    if(code==HC_ACTION && event==WM_MOUSEMOVE && gesture.held){
        POINT pt=reinterpret_cast<MSLLHOOKSTRUCT*>(data)->pt;
        if(!gesture.inspecting && !gesture.dragged && std::hypot(double(pt.x-gesture.start.x),double(pt.y-gesture.start.y))>=5*scale){
            if(garden.plots[2]==Grape || garden.plots[2]==MorningGlory){
                float length=shootLength();
                cane={plant().seasonStart,garden.active,nominalLength(),length};
            }
            gesture.dragged=true;dropping=false;peekPinned=false;KillTimer(host,6);PostMessageW(host,MoveBed,0,0);
        }
        if(gesture.dragged){
            gesture.latest=pt;
            if(!gesture.queued){gesture.queued=true;PostMessageW(host,DragBed,0,0);}
        }
        return CallNextHookEx(mouseHook,code,event,data);
    }
    static ULONGLONG nextGust=0;
    if(code==HC_ACTION && event==WM_MOUSEMOVE && !garden.hidden && !garden.paused){
        POINT pt=reinterpret_cast<MSLLHOOKSTRUCT*>(data)->pt;
        auto now=GetTickCount64();
        if(now>=nextGust && (sideArea.contains(pt)||topArea.contains(pt)||groundArea.contains(pt))){
            nextGust=now+3000;PostMessageW(host,BrushLeaves,0,0);
        }
    }
    if(code==HC_ACTION && (event==WM_RBUTTONDOWN || event==WM_RBUTTONUP)){
        POINT pt=reinterpret_cast<MSLLHOOKSTRUCT*>(data)->pt;
        if(event==WM_RBUTTONDOWN){
            grabbed=!garden.hidden && (sideArea.contains(pt)||topArea.contains(pt)||groundArea.contains(pt));
            if(grabbed){menuSlot=slotAt(pt);return 1;}
        }else if(grabbed){
            grabbed=false;PostMessageW(host,PlantMenu,0,0);return 1;
        }
    }
    return CallNextHookEx(mouseHook,code,event,data);
}
// Walking only changes the small employee layer. Reuse its premultiplied
// surface instead of creating a bitmap and device context for every footstep.
struct LayerSurface {
    HDC dc=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ old=nullptr;
    BYTE* bits=nullptr;int width=0,height=0;
    void release(){
        if(old)SelectObject(dc,old);
        if(bitmap)DeleteObject(bitmap);
        if(dc)DeleteDC(dc);
        dc=nullptr;bitmap=nullptr;old=nullptr;bits=nullptr;width=height=0;
    }
    ~LayerSurface(){release();}
    bool reserve(int w,int h){
        if(dc && width>=w && height>=h)return true;
        release();dc=CreateCompatibleDC(nullptr);if(!dc)return false;
        BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
        void* pixels=nullptr;bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!bitmap){release();return false;}
        old=SelectObject(dc,bitmap);bits=static_cast<BYTE*>(pixels);width=w;height=h;return true;
    }
} employeeSurface;
std::unique_ptr<Bitmap> employeeDetail;
void renderEmployee(Graphics& dest,int x,int y,int w,int h){
    // Preserve fractional paw and body positions in the little 31-DIP sprite.
    // Use two samples per axis at normal desktop densities; reuse this buffer.
    const int samples=scale<1.75f?2:1;
    if(samples>1){
        UINT sw=w*samples,sh=h*samples;
        if(!employeeDetail || employeeDetail->GetWidth()<sw || employeeDetail->GetHeight()<sh){
            employeeDetail=std::make_unique<Bitmap>((sw+31)/32*32,(sh+31)/32*32,PixelFormat32bppPARGB);
        }
        if(employeeDetail->GetLastStatus()==Ok){
            {
                Graphics detail(employeeDetail.get());detail.Clear(Color(0,0,0,0));
                detail.SetSmoothingMode(SmoothingModeAntiAlias);
                Matrix view(scale*samples,0,0,scale*samples,float(-x*samples),float(-y*samples));
                detail.SetTransform(&view);drawEmployee(detail);
            }
            dest.SetCompositingMode(CompositingModeSourceCopy);
            dest.SetInterpolationMode(InterpolationModeHighQualityBilinear);
            dest.SetPixelOffsetMode(PixelOffsetModeHalf);
            dest.DrawImage(employeeDetail.get(),Rect(0,0,w,h),0,0,sw,sh,UnitPixel);
            return;
        }
    }
    Matrix view(scale,0,0,scale,float(-x),float(-y));dest.SetTransform(&view);drawEmployee(dest);
}
void paintStrip(HWND target,int x,int y,int w,int h) {
    auto& area=target==side?sideArea:target==top?topArea:groundArea;
    if(w<=0||h<=0){ShowWindow(target,SW_HIDE);if(target!=helper)area.rect={};return;}
    LayerSurface transient;auto& surface=target==helper?employeeSurface:transient;
    if(!surface.reserve(target==helper?(w+15)/16*16:w,target==helper?(h+15)/16*16:h))return;
    {
        Bitmap bitmap(w,h,surface.width*4,PixelFormat32bppPARGB,surface.bits);
        Graphics g(&bitmap);g.Clear(Color(0,0,0,0));g.SetSmoothingMode(SmoothingModeAntiAlias);
        if(target==helper)renderEmployee(g,x,y,w,h);
        else {
            Matrix matrix(scale,0,0,scale,float(-x),float(-y));g.SetTransform(&matrix);
            drawBed(g);drawBasket(g);drawLetters(g,GardenMotion::now());
        }
    }
    POINT dest{work.left+x,work.top+y},src{};SIZE size{w,h};
    BLENDFUNCTION alpha{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    UpdateLayeredWindow(target,nullptr,&dest,&size,surface.dc,&src,0,&alpha,ULW_ALPHA);
    if(target!=helper){
    area.rect={dest.x,dest.y,dest.x+w,dest.y+h};
    area.alpha.resize(size_t(w)*h);
    auto* pixels=surface.bits;
    for(size_t i=0;i<area.alpha.size();i++)area.alpha[i]=pixels[i*4+3];
    }
    if(!IsWindowVisible(target)){
        SetWindowPos(target,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
        if(target!=helper && IsWindowVisible(helper))SetWindowPos(helper,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    }
}
void paintEmployee(){
    PointF foot=employeeFoot();
    bool pulling=garden.work.task==Task::Pick && garden.work.picked && garden.work.species==Radish && garden.work.ms<pickTime+360;
    bool rolling=garden.work.task==Task::Pick && garden.work.picked && runner(garden.work.species);
    float left=foot.X-(kite.active?66:pulling?74:rolling?64:23), upper=foot.Y-(kite.active?84:pulling?112:rolling?49:36);
    int x=std::max(0,int(std::floor(left*scale))),y=std::max(0,int(std::floor(upper*scale)));
    int right=std::min(width,int(std::ceil((foot.X+(kite.active?66:pulling?82:rolling?64:49))*scale)));
    int bottom=std::min(height,int(std::ceil((foot.Y+(pulling?64:6))*scale)));
    paintStrip(helper,x,y,right-x,bottom-y);
}
void refresh() {
    if(!side || !top)return;

    selectWorkArea(bedMonitor);
    updateBedWidth();
    updateFlowerSite();
    if(garden.hidden){
        for(HWND w:{side,ground,top,helper})ShowWindow(w,SW_HIDE);
        return;
    }
    paintEmployee();
    // Partition the visible trail into disjoint strips so a long L-shaped vine
    // never needs a desktop-sized transparent bitmap.
    bool climbing=garden.plots[2]==Grape || garden.plots[2]==MorningGlory;
    float end=trained(garden.plots[2])?shootLength():0;
    float margin=plant().autumnMs?156.f:90.f;
    if(climbing && !settling.empty()){
        // A falling unsupported piece can be between the old and new screen edges.
        // Bound the moving geometry itself until all three strips can return to the normal layout.
        HWND strips[]={top,side,ground};
        for(int k=0;k<3;k++){
            int y0=height*k/3,y1=height*(k+1)/3;
            float x0=width/scale,x1=0,lo=y1/scale,hi=y0/scale;
            auto include=[&](float x,float y,float r){
                if((y+r)*scale<y0 || (y-r)*scale>y1)return;
                x0=std::min(x0,x-r);x1=std::max(x1,x+r);lo=std::min(lo,y-r);hi=std::max(hi,y+r);
            };
            float runnerLeft=bedLeft(),runnerRight=bedLeft()+bedWidth;runnerExtents(runnerLeft,runnerRight);
            if((bedBottom()+2)*scale>=y0 && (surfaceY()-58)*scale<=y1){
                x0=std::min(x0,runnerLeft);x1=std::max(x1,runnerRight);lo=std::min(lo,surfaceY()-58);hi=std::max(hi,bedBottom()+2);
            }
            for(auto& n:settling)include(n.pos.X,n.pos.Y,margin+22);
            include(bedLeft()+bedWidth*.5f,surfaceY(),std::max(155.f,bedWidth*.5f+12));
            int l=std::clamp(int(std::floor(x0*scale)),0,width),r=std::clamp(int(std::ceil(x1*scale)),0,width);
            int t=std::clamp(int(std::floor(lo*scale)),y0,y1),b=std::clamp(int(std::ceil(hi*scale)),y0,y1);
            paintStrip(strips[k],l,t,r-l,b-t);
        }
        return;
    }
    float left=bedLeft()-3,right=bedLeft()+bedWidth+3;
    runnerExtents(left,right);
    float high=surfaceY()-158,low=std::max(soilBottom(),surfaceY()+54);
    if(climbing){
        float runner=rootX()+edgeSign()*std::min(end,approach());
        left=std::min(left,runner-margin);right=std::max(right,runner+margin);
    }else if(trained(garden.plots[2])){
        high=std::min(high,surfaceY()-end-margin);
        left=std::min(left,rootX()-margin);right=std::max(right,rootX()+margin);
    }
    auto px=[&](float v){return std::clamp(int(std::floor(v*scale)),0,width);};
    auto py=[&](float v){return std::clamp(int(std::ceil(v*scale)),0,height);};
    int l=px(left),r=px(right+1),y=py(high-1),bottom=py(low+1);
    if(!climbing || end+margin<approach()){
        paintStrip(side,l,y,r-l,bottom-y);paintStrip(ground,0,0,0,0);paintStrip(top,0,0,0,0);return;
    }
    bool east=edgeSign()>0;
    int band=std::min(width,int(std::ceil(std::max(bedWidth,margin+20)*scale)));
    int split=east?width-band:band;
    int columnY=py(std::min(high,bedBottom()-9-std::max(0.f,end-approach())-margin));
    paintStrip(side,east?split:0,columnY,band,bottom-columnY);
    if(east)r=std::min(r,split);else l=std::max(l,split);
    int crownDepth=end>upright()?py(margin+26):0;
    float across=std::max(0.f,end-upright());
    int tip=px(edgeX()-edgeSign()*(across+margin+3));
    int crownL=east?tip:split,crownR=east?split:tip;
    if(crownDepth && y<crownDepth){
        crownL=std::min(crownL,l);crownR=std::max(crownR,r);
        y=crownDepth;
    }
    paintStrip(ground,l,y,r-l,bottom-y);
    paintStrip(top,crownL,0,crownR-crownL,crownDepth);

}
void tooltip() {
    rollDay();swprintf(tray.szTip,128,tr(garden.today==1?L"Desktop Vine · %llu key press today%ls":L"Desktop Vine · %llu key presses today%ls", L"桌边菜畦 · 今日 %llu 次按键%ls"),static_cast<unsigned long long>(garden.today),garden.paused?tr(L" · Paused", L" · 已暂停"):L"");
    Shell_NotifyIconW(NIM_MODIFY,&tray);
}
ULONGLONG autumnTick;
bool seasonAnimating(){
    for(int i=0;i<3;i++){
        unsigned s=garden.plots[i];
        if(s!=Empty && crop(i).autumnMs && (!garden.paused || s==Radish))return true;
    }
    return false;
}
void armSeasonClock(){
    KillTimer(host,3);
    if(seasonAnimating() && !garden.hidden){
        autumnTick=GetTickCount64();
        SetTimer(host,3,20,nullptr);
    }
}
std::wstring harvestSummary(unsigned species,uint64_t count){
    const auto& p=profiles[species];
    std::wstring entry=p.name.get();
    entry+=tr(L" · ",L"　");entry+=std::to_wstring(count);
    if(language==Language::English){entry+=L" ";entry+=count==1?p.unit:p.units;}
    else entry+=p.zhUnit;
    return entry;
}
int gardenDialog(const wchar_t* title,const wchar_t* message,bool confirm=false){
    TASKDIALOG_BUTTON choices[]={{IDYES,tr(L"Remove plant",L"铲除植物")},{IDCANCEL,tr(L"Cancel",L"取消")}};
    TASKDIALOG_BUTTON ok{IDOK,tr(L"OK",L"确定")};
    TASKDIALOGCONFIG config{};config.cbSize=sizeof(config);config.hwndParent=host;
    config.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION;config.pszWindowTitle=title;config.pszContent=message;
    config.pButtons=confirm?choices:&ok;config.cButtons=confirm?2:1;config.nDefaultButton=confirm?IDCANCEL:IDOK;
    int result=IDCANCEL;
    TaskDialogIndirect(&config,&result,nullptr,nullptr);return result;
}
HMENU gardenMenu() {
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING|MF_GRAYED,0,tray.szTip);
    HMENU album=CreatePopupMenu();
    for(int slot=0;slot<3;slot++){
        HMENU actions=CreatePopupMenu();
        auto species=garden.plots[slot];std::wstring caption=slot==0?tr(L"Left plot · ", L"左格 · "):slot==1?tr(L"Middle plot · ", L"中格 · "):tr(L"Right plot · ", L"右格 · ");
        caption+=species==Empty?tr(L"Empty plot", L"待播种"):profiles[species].name.get();
        if(species==Empty){
            for(unsigned s:cropsAvailable)if(allowed(slot,s))
                AppendMenuW(actions,MF_STRING,100+slot*16+s,profiles[s].name.get());
        }else{
            AppendMenuW(actions,MF_GRAYED,0,needsSeed(slot)?tr(L"Waiting for the cat to sow", L"等待小猫播种"):stage(crop(slot),species));
            AppendMenuW(actions,MF_STRING|(ripe(crop(slot),species)?0:MF_GRAYED),100+slot*16+8,tr(L"Harvest", L"收获"));
            if(trained(species))AppendMenuW(actions,MF_STRING|(canTrim(crop(slot),species)?0:MF_GRAYED),100+slot*16+9,tr(L"Prune side shoots", L"修剪侧枝"));
            AppendMenuW(actions,MF_STRING,100+slot*16+10,tr(L"Remove plant…", L"铲除这株…"));
        }
        AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(actions),caption.c_str());
        if(slot==menuSlot)SetMenuDefaultItem(m,slot+1,TRUE);
    }
    for(unsigned s:cropsAvailable){
        const auto& history=garden.history(s);
        std::wstring entry=harvestSummary(s,history.crops);
        if(history.milestones&1)entry+=tr(L"  ✓ True leaves", L"　✓ 真叶");
        if(history.milestones&2)entry+=vegetable(s)&&s!=Potato?tr(L"  ✓ Root formed", L"　✓ 成形"):tr(L"  ✓ First bloom", L"　✓ 初花");
        if(history.milestones&4)entry+=tr(L"  ✓ Bee visit", L"　✓ 访花");
        if(history.cuts)entry+=tr(L"  ✓ Pruned", L"　✓ 修剪");
        AppendMenuW(album,MF_GRAYED,0,entry.c_str());
    }
    AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(album),tr(L"Garden journal", L"种植图鉴"));
    HMENU basket=CreatePopupMenu();
    for(unsigned s:cropsAvailable){
        std::wstring stock=harvestSummary(s,garden.stock(s));
        AppendMenuW(basket,MF_GRAYED,0,stock.c_str());
    }
    AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(basket),tr(L"Harvest basket", L"果实筐"));
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,1,garden.paused?tr(L"Resume counting", L"继续生长"):tr(L"Pause counting", L"暂停计数"));
    AppendMenuW(m,MF_STRING,2,garden.hidden?tr(L"Show garden", L"显示葡萄藤"):tr(L"Hide garden", L"隐藏葡萄藤"));
    AppendMenuW(m,MF_STRING|(autoStart()?MF_CHECKED:0),3,tr(L"Launch at sign-in", L"登录 Windows 时启动"));
    AppendMenuW(m,MF_STRING|(peekPinned?MF_CHECKED:0),6,tr(L"Show underground crops", L"查看地下作物"));
    AppendMenuW(m,MF_STRING|(placement.letters?MF_CHECKED:0),5,tr(L"Floating letters", L"打字飘出字母"));
    HMENU languages=CreatePopupMenu();
    AppendMenuW(languages,MF_STRING,7,tr(L"English",L"英语"));
    AppendMenuW(languages,MF_STRING,8,tr(L"Simplified Chinese",L"简体中文"));
    CheckMenuRadioItem(languages,7,8,language==Language::English?7:8,MF_BYCOMMAND);
    AppendMenuW(m,MF_POPUP,reinterpret_cast<UINT_PTR>(languages),tr(L"Language",L"语言"));
    AppendMenuW(m,MF_STRING,4,tr(L"Save and exit", L"保存并退出"));
    return m;
}
void menu() {
    HMENU m=gardenMenu();
    POINT p;GetCursorPos(&p);SetForegroundWindow(host);
    int cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,host,nullptr);
    DestroyMenu(m);PostMessageW(host,WM_NULL,0,0);
    if(cmd>=100 && cmd<148){
        int slot=(cmd-100)/16,action=(cmd-100)%16;unsigned s=garden.plots[slot];
        if(s==Empty && allowed(slot,action)){
            garden.plots[slot]=action;
            if(!trained(action))garden.vegetables[slot]=Plant{};
            if(slot==2)garden.active=trained(action)?action:Grape;
        }else if(s!=Empty){
            if(action==8 && ripe(crop(slot),s)){
                if(!garden.paused && garden.work.task==Task::Rest)assignTask(Task::Pick,slot);
                else if(!(garden.work.task==Task::Pick && garden.work.slot==unsigned(slot)) && pickCrop(slot))
                    ++garden.stock(s);
            }
            if(action==9)trim(crop(slot),s);
            if(action==10 && gardenDialog(profiles[s].name.get(),tr(L"Remove this plant to free up the plot? Your harvest record will be kept.", L"铲除这一株并腾出种植格？已收获的记录会保留。"),true)==IDYES){
                if(garden.work.slot==unsigned(slot))stopTask();
                if(bee.slot==slot)bee.slot=-1;
                garden.work.seedMask&=~(1u<<slot);garden.work.pestMask&=~(1u<<slot);
                if(s==Grape)setFlowerSite({});
                if(cane.species==s){cane={};storeCane();}
                if(trained(s)){
                    auto history=crop(slot);crop(slot)=Plant{};
                    crop(slot).crops=history.crops;crop(slot).cuts=history.cuts;crop(slot).milestones=history.milestones;
                }
                garden.plots[slot]=Empty;garden.vegetables[slot]=Plant{};
            }
        }
    }
    if(cmd==7 || cmd==8){
        Language choice=cmd==7?Language::English:Language::SimplifiedChinese;
        if(!saveLanguage(choice)){
            gardenDialog(tr(L"Desktop Vine",L"桌边葡萄藤"),tr(L"Could not save the language preference.",L"无法保存语言设置。"));
            return;
        }
        language=choice;SetWindowTextW(host,tr(L"Desktop Vine",L"桌边葡萄藤"));tooltip();refresh();
    }
    if(cmd==6){peekPinned=!peekPinned;PostMessageW(host,MoveBed,peekPinned,0);}
    if(cmd==5){placement.letters=!placement.letters;clearLetters();writePlacement();refresh();}
    if(cmd==1 || cmd==2)clearLetters();
    if(cmd==1)garden.paused=!garden.paused;
    if(cmd==2)garden.hidden=!garden.hidden;
    if(cmd==3 && !setAuto(!autoStart()))gardenDialog(tr(L"Desktop Vine", L"桌边葡萄藤"),tr(L"Could not change the sign-in setting for this user.", L"无法修改当前用户的启动设置。"));
    if(cmd==4){DestroyWindow(host);return;}
    if(cmd==1||cmd==2||cmd>=10){
        if(garden.plots[2]!=Grape && garden.plots[2]!=MorningGlory)settling.clear();
        stopFrames();catResponse={};motion.reset(plotAges());save();refresh();tooltip();armSeasonClock();armEmployee();
    }
}
// Raw Input repeats make events while a key is held. Track only keys that
// are currently down, separately per device and per extended scan code.
struct HeldKey { HANDLE device; unsigned code; };
std::vector<HeldKey> heldKeys;
void releaseKeyboard(HANDLE device){
    heldKeys.erase(std::remove_if(heldKeys.begin(),heldKeys.end(),[device](const HeldKey& k){return k.device==device;}),heldKeys.end());
}
bool firstKeyDown(HANDLE device,const RAWKEYBOARD& k){
    if(k.MakeCode==KEYBOARD_OVERRUN_MAKE_CODE){releaseKeyboard(device);return false;}
    if(k.VKey==255 || !k.VKey)return false;
    // Pause can arrive as an E1 pulse with no corresponding break.
    if(k.VKey==VK_PAUSE && (k.Flags&RI_KEY_E1))return !(k.Flags&RI_KEY_BREAK);
    unsigned code=k.MakeCode?k.MakeCode:0x10000u+k.VKey;
    code|=unsigned(k.Flags&(RI_KEY_E0|RI_KEY_E1))<<17;
    auto same=std::find_if(heldKeys.begin(),heldKeys.end(),[&](const HeldKey& h){return h.device==device && h.code==code;});
    if(k.Flags&RI_KEY_BREAK){
        if(same!=heldKeys.end())heldKeys.erase(same);
        return false;
    }
    if(same!=heldKeys.end())return false;
    heldKeys.push_back({device,code});return true;
}
void countKey(const RAWKEYBOARD& keyboard,HANDLE device=nullptr){
    if(!firstKeyDown(device,keyboard) || garden.paused)return;
    lastTyping=GardenMotion::now();kite.recall();
    rollDay();++garden.today;++garden.presses;
    for(int slot=0;slot<3;slot++){
        unsigned s=garden.plots[slot];if(s==Empty || needsSeed(slot))continue;
        auto& current=crop(slot);++current.age;record(current,s);
        garden.history(s).milestones|=current.milestones;
    }
    if(!garden.hidden){catResponse.key();scheduleWork();startFrames();}
    if(!garden.hidden)emitLetter(keyboard.VKey,GardenMotion::now());
    if(!garden.hidden && !motion.ticking){
        motion.sample(GardenMotion::now(),plotAges(),true);
        startFrames();
    }
    if(!dirty){dirty=true;SetTimer(host,1,2000,nullptr);}
}
LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if(taskbarCreated && msg==taskbarCreated){Shell_NotifyIconW(NIM_ADD,&tray);return 0;}
    switch(msg) {
    case WM_ENTERMENULOOP:
        inPopup=true;if(frameTimer && animationClock)SetTimer(host,2,16,nullptr);
        return 0;
    case WM_EXITMENULOOP:
        inPopup=false;
        if(frameTimer && animationClock){
            KillTimer(host,2);lastFrame=GardenMotion::now();frameDeadline=lastFrame+framePeriod;
            frameTimer=armDeadline();
        }
        return 0;
    case WM_INPUT_DEVICE_CHANGE:
        if(wp==GIDC_REMOVAL)releaseKeyboard(reinterpret_cast<HANDLE>(lp));
        return 0;
    case WM_POWERBROADCAST:
        if(wp==PBT_APMRESUMEAUTOMATIC)heldKeys.clear();
        break;
    case WM_INPUT:{
        RAWINPUT raw{};UINT bytes=sizeof(raw);
        if(GetRawInputData((HRAWINPUT)lp,RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))!=UINT(-1)
            && raw.header.dwType==RIM_TYPEKEYBOARD){
            countKey(raw.data.keyboard,raw.header.hDevice);
        }
        break;
    }
    case WM_TIMER:
        if(wp==1){save();tooltip();}
        if(wp==4){
            float t=std::min(1.f,float(GetTickCount64()-liftTick)/380.f);
            lift=liftStart+(liftTarget-liftStart)*ease(t);
            if(t>=1)KillTimer(hwnd,4);
            refresh();
        }
        if(wp==6){KillTimer(hwnd,6);if(gesture.held && !gesture.dragged){
            gesture.inspecting=true;PostMessageW(host,MoveBed,1,0);
        }}
        if(wp==7 && layoutClock){
            double now=GardenMotion::now();float dt=float(std::clamp(now-layoutClock,.001,.065));layoutClock=now;
            advanceLayout(dt);refresh();
        }
        if(wp==9 && !garden.paused && !garden.hidden && garden.work.task==Task::Rest){
            catFacing.idleGlance();idleActivity(GardenMotion::now());
        }
        if(wp==5){rollDay();tooltip();refresh();save();scheduleMidnight();}
        if(wp==3 && seasonAnimating() && !garden.hidden){
            auto now=GetTickCount64();auto delta=DWORD(std::min<ULONGLONG>(now-autumnTick,500));
            for(int i=0;i<3;i++){
                unsigned s=garden.plots[i];
                if(s==Empty || (garden.paused && s!=Radish))continue;
                if(garden.work.task==Task::Pick && garden.work.slot==unsigned(i) && garden.work.picked)continue;
                auto& p=crop(i);bool fading=p.autumnMs!=0;advanceAutumn(p,s,delta);
                if(fading && !p.autumnMs && s!=Grape)garden.work.seedMask|=1u<<i;
            }
            if(garden.work.seedMask && !garden.paused)scheduleWork();
            autumnTick=now;
            if(!seasonAnimating()){motion.reset(plotAges());armSeasonClock();}
            if(!dirty){dirty=true;SetTimer(host,1,2000,nullptr);}
            refresh();
        }
        if(wp==2 && frameTimer){
            double now=GardenMotion::now(),dt=std::clamp(now-lastFrame,0.,.25);
            bool hadLetters=lettersAlive(lastFrame);lastFrame=now;
            auto before=garden.work;
            bool visit=bee.slot>=0;
            catResponse.step(float(dt));
            if(!garden.paused && !garden.hidden){
                stepEmployee(dt);catFacing.step(float(dt));
                if(before.task==Task::Pick && garden.work.task==Task::Rest)armSeasonClock();
                if(garden.work.task==Task::Rest && garden.work.seedMask)scheduleWork();
            }
            bool contact=before.task!=garden.work.task || before.picked!=garden.work.picked ||
                         (before.ms<pickTime && garden.work.ms>=pickTime);
            const auto ages=plotAges();
            bool plantFrame=motion.pending(ages) || motion.ticking || hadLetters || lettersAlive(now);
            if(plantFrame)motion.sample(now,ages,now-lastTyping<.2);
            static double lastScene=-1;
            // Foliage and bee can share a less frequent pass. On the frames
            // between, only the cat's small transparent surface is repainted.
            if(!garden.hidden && (contact || (visit && bee.slot<0) ||
               ((plantFrame || visit) && (now-lastScene>=.029 || (plantFrame && !motion.ticking && !lettersAlive(now)))))){
                refresh();lastScene=now;
            }else if(!garden.hidden)paintEmployee();
            if(dirty && (contact || (visit && bee.slot<0)))SetTimer(host,1,2000,nullptr);
            if(garden.hidden || garden.paused || (!motion.ticking && !lettersAlive(now) && !catResponse.active() && !catFacing.moving()
                && garden.work.task==Task::Rest && bee.slot<0 && !stroll.active() && !kite.active))stopFrames();
        }
        return 0;
    case WM_TIMECHANGE: rollDay();scheduleMidnight();tooltip();refresh();return 0;
    case WM_SETTINGCHANGE: case WM_DISPLAYCHANGE: case WM_DPICHANGED: refresh();return 0;
    case DragBed:
        gesture.queued=false;
        if(gesture.held && gesture.dragged){dragTo(gesture.latest);refresh();}
        return 0;
    case MoveBed:
        liftStart=lift;liftTarget=wp?1.f:0.f;liftTick=GetTickCount64();SetTimer(hwnd,4,16,nullptr);return 0;
    case BrushLeaves:
        if(!garden.paused && !garden.hidden && !plant().autumnMs){
            motion.sample(GardenMotion::now(),plotAges(),true);startFrames();
        }
        return 0;
    case PlantMenu: menu();return 0;
    case TrayEvent: if(lp==WM_RBUTTONUP||lp==WM_LBUTTONUP)menu();return 0;
    case WM_QUERYENDSESSION: save();return TRUE;
    case WM_ENDSESSION: if(wp)save();return 0;
    case WM_DESTROY: stroll.park();if(mouseHook)UnhookWindowsHookEx(mouseHook);save();Shell_NotifyIconW(NIM_DELETE,&tray);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bool test=wcscmp(args,L"/verify")==0;
    HANDLE mutex=CreateMutexW(nullptr,FALSE,test?L"Local\\DesktopVine.Verify":L"Local\\DesktopVine.1");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    if(test)key=L"Software\\DesktopVine.Verification";
    language=loadLanguage();
    if(!test)readPlacement();
    bool first=!load(garden);
    if(!test){readFlowerSite();readCane();}
    if(first)garden.seed=GetTickCount()^GetCurrentProcessId();
    ULONG_PTR token;GdiplusStartupInput startup;
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)) || !motion.init()
       || !motion.reset(plotAges())
       || GdiplusStartup(&token,&startup,nullptr)!=Ok
       || !loadArt(instance,101,288,192,art) || !loadArt(instance,102,384,384,leafArt) || !prepareLeaves() || !loadArt(instance,103,384,256,bedArt) || !loadArt(instance,104,256,128,rosetteArt) || !loadArt(instance,105,288,192,gardenerArt) || !loadArt(instance,106,192,192,morningArt) || !loadArt(instance,107,1088,64,catHeads) || !loadArt(instance,108,384,192,runnerArt) || !prepareCat() || !prepareTurf())return 1;
    WNDCLASSW wc{};wc.hInstance=instance;wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));wc.lpfnWndProc=proc;wc.lpszClassName=L"DeskVineHost";
    RegisterClassW(&wc);
    host=CreateWindowW(wc.lpszClassName,tr(L"Desktop Vine", L"桌边葡萄藤"),WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
    wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=L"DeskVineArt";RegisterClassW(&wc);
    auto strip=[&](){return CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
         wc.lpszClassName,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);};
    side=strip();top=strip();ground=strip();helper=strip();
    RAWINPUTDEVICE keyboard{1,6,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,host};
    if(!host||!side||!top||!ground||!helper||!RegisterRawInputDevices(&keyboard,1,sizeof(keyboard)))return 2;
    if(test){
        auto primaryAge=[](double value){auto ages=plotAges();ages[2]=value;return ages;};
        garden.plots[2]=Grape;garden.active=Grape;garden.presses=12345; garden.plants[Grape].age=12345;garden.hidden=0;
        motion.reset(primaryAge(12300));double t=GardenMotion::now();
        motion.sample(t,primaryAge(12345),true);motion.sample(t+.21,primaryAge(12345),false);
        bool playing=motion.shown[2]>12300 && motion.shown[2]<12345;
        motion.sample(t+3,primaryAge(12345),false);
        playing=playing && !motion.ticking && std::abs(motion.shown[2]-12345)<.001;
        refresh();
        struct OldGarden { DWORD version,seed;uint64_t presses;DWORD paused,hidden; };
        OldGarden legacy{1,98765,321,1,0};
        Garden imported;
        bool lifecycle=RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Garden",REG_BINARY,&legacy,sizeof(legacy))==ERROR_SUCCESS
            && load(imported) && imported.seed==98765 && imported.presses==321 && imported.paused==1
            && imported.plants[Grape].age==321 && imported.plants[Tomato].age==0;
        for(unsigned s:cropsAvailable){
            Plant sample{};const auto& config=profiles[s];
            lifecycle &= leafCount(sample,s)==0 && !harvest(sample,s) && !trim(sample,s);
            sample.age=config.firstLeaf;record(sample,s);
            lifecycle &= leafCount(sample,s)==1 && sample.milestones==1;
            sample.age+=config.interval;lifecycle &= leafCount(sample,s)==2;
            sample.age=bloomAt(sample,s)+config.ripening;record(sample,s);
            lifecycle &= sample.milestones==3 && (trim(sample,s)==(trained(s))) && !trim(sample,s);
            lifecycle &= harvest(sample,s) && !harvest(sample,s);
            lifecycle &= sample.autumnMs==1 && !ripe(sample,s) && !canTrim(sample,s);
            advanceAutumn(sample,s,10000);
            lifecycle &= s==Radish?sample.autumnMs==0:sample.autumnMs==10001;
            ++sample.age;
            advanceAutumn(sample,s,40000);
            lifecycle &= sample.autumnMs==0 && leafCount(sample,s)==0 && !ripe(sample,s)
                         && (s!=Grape || sample.woodAge>0);
            sample.age=bloomAt(sample,s)+config.ripening;
            lifecycle &= harvest(sample,s) && sample.crops==2;
        }
        garden.active=Potato;motion.reset(primaryAge(750));float potatoMiddle=shootLength();
        motion.reset(primaryAge(1350));lifecycle &= shootLength()>potatoMiddle+20;
        garden.active=Grape;motion.reset(primaryAge(grapeFlowerAge));
        lifecycle &= shootLength()>=grapeClusterDistance()
                  && shootPoint(grapeClusterDistance()).Y<20 && route()-upright()>width/scale*.50f;
        motion.reset(primaryAge(12345));
        lifecycle &= sideArea.contains({work.right-15,work.bottom-4}) && !sideArea.contains({work.left,work.top});

        lifecycle &= !allowed(0,Grape) && !allowed(1,MorningGlory) && allowed(2,Grape)
                     && allowed(0,Radish) && !allowed(1,LegacyCabbage) && !allowed(2,LegacyCabbage);
        Garden withCabbage;
        withCabbage.plots[0]=withCabbage.plots[2]=withCabbage.active=LegacyCabbage;
        withCabbage.vegetables[0].age=900;withCabbage.vegetables[1].age=513;
        withCabbage.today=221;withCabbage.plants[Grape].crops=3;
        lifecycle &= RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Garden",REG_BINARY,&withCabbage,sizeof(withCabbage))==ERROR_SUCCESS
                  && load(imported) && imported.plots[0]==Empty && imported.plots[2]==Empty
                  && imported.vegetables[0].age==0 && imported.active==Grape
                  && imported.plots[1]==Radish && imported.vegetables[1].age==513
                  && imported.today==221 && imported.plants[Grape].crops==3;
        garden.plots[0]=Radish;garden.plots[1]=Radish;
        crop(0).age=513;crop(1).age=210;garden.day=19990101;garden.today=321;rollDay();
        lifecycle &= crop(0).age==513 && crop(1).age==210 && garden.today==0;
        garden.today=27;rollDay();lifecycle &= garden.today==27;
        POINT inSoil{work.right-12,work.bottom-4};
        lifecycle &= onSoil(inSoil) && slotAt(inSoil)==2;
        Garden readback;RECT a{},b{};
        bool ok=playing&&lifecycle&&save()&&load(readback)&&std::memcmp(&garden,&readback,sizeof(garden))==0
             &&GetWindowRect(side,&a)&&a.right==work.right&&IsWindowVisible(side)
             &&GetWindowRect(top,&b)&&b.top==work.top&&IsWindowVisible(top)&&b.right==a.left;
        // Exercise the same placement and drawing paths used by a completed drag.
        gesture.gripX=.5f;gesture.gripY=-4;
        for(float fraction:{.26f,.74f}){
            POINT release{work.left+LONG(width*fraction),work.top+height/2};
            dragTo(release);refresh();
            auto root=point(0),edge=supportedPoint(dropDistance()+approach()+edgeRise()*.5f),corner=supportedPoint(upright());
            ok &= onSoil(release) && !onSoil(inSoil) && slotAt(release)==1
                && std::abs(root.X-rootX())<.01f && std::abs(root.Y-surfaceY())<.01f
                && std::abs(edge.X-edgeX())<33 && edge.Y<height/scale-15 && corner.Y<8
                && edgeSign()==(fraction>.5f?1:-1)
                && (supportedPoint(upright()+60).X-corner.X)*edgeSign()<0;
        }
        writePlacement();auto location=placement;placement=BedPlacement{};readPlacement();
        ok &= location.x==placement.x && placement.y==1 && !wcscmp(location.device,placement.device);
        settling.clear();
        POINT soil{work.left+LONG((bedLeft()+bedWidth/2)*scale),work.top+LONG((bedBottom()-4)*scale)};
        MSLLHOOKSTRUCT mouse{};mouse.pt=soil;
        auto pumpGesture=[&](){
            MSG e{};
            while(PeekMessageW(&e,host,MoveBed,DragBed,PM_REMOVE))DispatchMessageW(&e);
        };
        ok &= mouseProc(HC_ACTION,WM_LBUTTONDOWN,(LPARAM)&mouse)==1 && gesture.held;
        proc(host,WM_TIMER,6,0);pumpGesture();ok &= liftTarget==1;
        mouseProc(HC_ACTION,WM_LBUTTONUP,(LPARAM)&mouse);pumpGesture();ok &= liftTarget==0;
        mouseProc(HC_ACTION,WM_LBUTTONDOWN,(LPARAM)&mouse);
        mouse.pt.x-=LONG(72*scale);
        mouseProc(HC_ACTION,WM_MOUSEMOVE,(LPARAM)&mouse);pumpGesture();
        ok &= gesture.dragged && onSoil(mouse.pt);
        mouseProc(HC_ACTION,WM_LBUTTONUP,(LPARAM)&mouse);pumpGesture();
        ok &= !gesture.held && placement.x<location.x;
        // Drop from above the taskbar, then check that the old shoot has settled
        // onto its supported route and that both inspection gestures still work.
        placement.y=.45f;dropping=true;dropSpeed=0;
        for(int i=0;i<900 && (dropping || !settling.empty());i++)advanceLayout(1.f/60);
        ok &= placement.y==1 && !dropping && settling.empty() && bedBottom()==height/scale;
        mouse.pt={work.left+LONG((bedLeft()+bedWidth*.5f)*scale),work.bottom-3};
        mouseProc(HC_ACTION,WM_LBUTTONDOWN,(LPARAM)&mouse);
        mouseProc(HC_ACTION,WM_LBUTTONUP,(LPARAM)&mouse);pumpGesture();
        ok &= peekPinned && liftTarget==1;
        mouseProc(HC_ACTION,WM_LBUTTONDOWN,(LPARAM)&mouse);
        mouseProc(HC_ACTION,WM_LBUTTONUP,(LPARAM)&mouse);pumpGesture();
        ok &= !peekPinned && liftTarget==0;
        auto priorGrape=plant();
        garden.plants[Grape].seasonStart=6000;garden.plants[Grape].woodAge=2400;
        motion.reset(primaryAge(6500));
        ok &= grapeWoodAge()==6500 && shootPoint(0).Y>surfaceY()+6 && shootPoint(0).Y<soilBottom();
        garden.plants[Grape]=priorGrape;motion.reset(plotAges());
        rollDay();auto today=garden.today,total=garden.presses,radishAge=crop(0).age,grapeAge=crop(2).age;
        RAWKEYBOARD space{};space.VKey=VK_SPACE;garden.paused=0;garden.hidden=0;placement.letters=1;clearLetters();
        countKey(space);space.Flags=RI_KEY_BREAK;countKey(space);
        ok &= garden.today==today+1 && garden.presses==total+1 && crop(0).age==radishAge+1 && crop(2).age==grapeAge+1
           && letters[(nextLetter-1)%8].glyph==L' ';
        clearLetters();
        emitLetter('K',10);ok &= lettersAlive(10.1) && !lettersAlive(11);
        clearLetters();placement.letters=0;emitLetter('B',12);ok &= !lettersAlive(12);
        Garden v4=garden;v4.version=4;v4.plants[Radish].crops=7;
        ok &= RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Garden",REG_BINARY,&v4,offsetof(Garden,work))==ERROR_SUCCESS
           && load(readback) && readback.version==6 && readback.work.basket[Radish]==7 && readback.today==garden.today;
        garden=Garden{};garden.plots[0]=Empty;garden.plots[1]=Radish;garden.plots[2]=Empty;
        crop(1).age=1000;scheduleWork();
        ok &= garden.work.task==Task::Pick && garden.work.slot==1;
        advanceWork(pickTime);ok &= garden.work.picked && crop(1).autumnMs && garden.work.basket[Radish]==0;
        ok &= save() && load(readback);garden=readback;
        advanceWork(jobDuration-pickTime);advanceWork(25);
        ok &= garden.work.task==Task::Rest && garden.work.basket[Radish]==1 && garden.plants[Radish].crops==1;
        garden.work.seedMask=2;advanceAutumn(crop(1),Radish,2000);scheduleWork();
        ok &= garden.work.task==Task::Sow && needsSeed(1);
        advanceWork(jobDuration);ok &= !needsSeed(1) && seasonAge(crop(1),Radish)==0;
        assignTask(Task::Feed,1);auto ageBefore=crop(1).age;advanceWork(jobDuration);ok &= crop(1).age==ageBefore+6;
        garden.work.pestMask=2;assignTask(Task::Mist,1);advanceWork(jobDuration);ok &= garden.work.pestMask==0;
        garden.plots[2]=MorningGlory;garden.active=MorningGlory;
        crop(2).age=profiles[MorningGlory].firstFlower+100;motion.reset(plotAges());bee={};scheduleWork();
        ok &= visitingSeason(2) && bee.slot==2;
        advanceWork(1150);ok &= (crop(2).milestones&4)!=0;
        // Interleaved strokes preserve position at the instant of the next key.
        CatResponse smooth;smooth.key();smooth.step(.034f);float previous=smooth.hand[0].x;
        smooth.key();ok &= previous>.20f && smooth.hand[0].x==previous && smooth.hand[1].v>0;
        auto split=smooth;split.step(.013f);split.step(.027f);smooth.step(.04f);
        ok &= std::abs(split.hand[0].x-smooth.hand[0].x)<.001f;
        for(int i=0;i<200;i++)smooth.step(.016f);ok &= !smooth.active();
        garden.plots[2]=Grape;garden.active=Grape;
        crop(2).age=grapeFlowerAge+4000;motion.reset(plotAges());assignTask(Task::Pick,2);
        bool longClimb=CatRoute().length()>225;
        stepEmployee(.25);ok &= !longClimb || garden.work.ms<200;
        auto footBefore=employeeFoot();stepEmployee(.016);auto footAfter=employeeFoot();
        ok &= std::hypot(footAfter.X-footBefore.X,footAfter.Y-footBefore.Y)<5;
        auto totalPicked=garden.work.basket[Grape];for(int i=0;i<10000 && garden.work.task!=Task::Rest;i++)stepEmployee(.016);
        ok &= garden.work.task==Task::Rest && garden.work.basket[Grape]==totalPicked+1;
        // Follow a complete floor harvest at two different paint cadences:
        // turn to the crop, reverse toward the basket, settle without oscillating.
        for(float frame:{1.f/60,1.f/37}){
            width=800;height=360;scale=1;bedWidth=198;placement.x=.62f;placement.y=1;
            garden=Garden{};garden.plots[1]=Radish;crop(1).age=800;
            assignTask(Task::Pick,1);catFacing={};catResponse={};workRemainder=0;
            bool out=false,back=false,front=false,headLeads=false;
            for(int tick=0;tick<1000 && garden.work.task!=Task::Rest;tick++){
                float previous=catFacing.head.x;
                stepEmployee(frame);catFacing.step(frame);
                ok &= std::abs(catFacing.head.x-previous)<frame*18+.01;
                if(garden.work.ms>500 && garden.work.ms<1100)out|=catFacing.body.x>.80f;
                if(out && garden.work.ms>1740 && garden.work.ms<2500){
                    headLeads|=catFacing.head.x+.20f<catFacing.body.x;
                    front|=std::abs(catFacing.head.x)<.22f;
                    back|=catFacing.head.x<-.8f && catFacing.body.x<-.75f;
                }
            }
            for(int tick=0;tick<240;tick++)catFacing.step(frame);
            ok &= out && front && back && headLeads && !catFacing.moving() && garden.work.basket[Radish]==1;
        }
        // Sample the actual rendered soil alpha below every ground step,
        // including the route to the basket, a raised bed and fractional DPI.
        for(float factor:{1.f,1.25f,1.5f,2.f}){
            scale=factor;width=1920;height=1040;
            for(float raised:{0.f,.5f,1.f})for(float span:{3.f,125.f,216.f}){
                lift=raised;bedWidth=span;placement.x=1;placement.y=raised==.5f?.62f:1.f;
                garden=Garden{};assignTask(Task::Pick,1);CatRoute path;
                for(unsigned ms=0;ms<=jobDuration;ms+=37){
                    auto foot=catPosition(path,float(ms));
                    ok &= foot.X>=bedLeft() && foot.X<=bedLeft()+bedWidth &&
                          std::abs(foot.Y-catWalkY())<.01f && foot.Y<soilBottom();
                    float sole=catGroundY(foot.X);ok &= sole>=foot.Y && sole<=foot.Y+1.201f;
                    int tile=std::clamp(int((foot.X-bedLeft())/(bedWidth/3)),0,2);
                    auto rect=bedTile(tile);Color pixel;
                    int x=std::clamp(int(128*(foot.X-rect.X)/rect.Width),0,127);
                    int y=std::clamp(int(128*(sole-rect.Y)/rect.Height),0,127);
                    ok &= bedArt->GetPixel(256+x,128+y,&pixel)==Ok && pixel.GetAlpha()>100;
                }
            }
        }
        // V5 had five species and could contain a harvest in transit.
        Garden prior{};prior.version=5;prior.plots[1]=Radish;prior.work.task=Task::Pick;
        prior.work.slot=1;prior.work.species=Radish;prior.work.picked=true;prior.work.ms=2050;prior.work.basket[Radish]=9;
        ok &= RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Garden",REG_BINARY,&prior,offsetof(Garden,runnerHistory))==ERROR_SUCCESS
              && load(readback) && readback.version==6 && readback.stock(Radish)==9 && readback.work.picked
              && readback.stock(Watermelon)==0 && readback.restPosition==-1;
        width=1200;height=650;scale=1;lift=0;bedWidth=192;placement.x=.89f;placement.y=1;
        for(unsigned s:{unsigned(Watermelon),unsigned(Pumpkin)}){
            garden=Garden{};garden.plots[0]=s;garden.plots[1]=s;garden.plots[2]=Empty;
            auto& p=crop(0);p.age=profiles[s].firstFlower+70;motion.reset(plotAges());
            ok &= allowed(0,s) && allowed(1,s) && allowed(2,s) && visitingSeason(0) && !ripe(p,s);
            stroll={};auto home=employeeFoot();stroll.begin();stepEmployee(1.35);
            auto walked=employeeFoot();ok &= stroll.active() && walked.X>home.X+3 && garden.presses==0;
            p.age=profiles[s].firstFlower+profiles[s].ripening;scheduleWork();auto takeover=employeeFoot();
            ok &= !stroll.active() && std::abs(walked.X-takeover.X)<.01f && garden.work.task==Task::Pick;
            float fruitX=runnerHarvestX(0);
            ok &= fruitX<bedLeft() && std::abs(CatRoute().goal.X-fruitX)<8 && crop(1).age==0;
            for(int k=0;k<4000 && garden.work.task!=Task::Rest;k++)stepEmployee(.016);
            ok &= garden.stock(s)==1 && garden.history(s).crops==1 && p.autumnMs!=0 && save() && load(readback)
                  && readback.stock(s)==1 && readback.vegetables[1].crops==0;
            advanceAutumn(p,s,seasonEndMs);garden.work.seedMask|=1;scheduleWork();advanceWork(jobDuration);
            ok &= !needsSeed(0) && seasonAge(p,s)==0;
            placement.x=.08f;ok &= runnerDirection(0)==1;placement.x=.89f;
        }
        // Every attached fruit begins at a rendered leaf axil. Its peduncle
        // ends inside the opaque tissue of the same sprite in both directions.
        garden=Garden{};for(unsigned kind:{Pumpkin,Watermelon}){garden.plots[1]=kind;
        for(float x:{.05f,.95f})for(float raised:{0.f,1.f}){
            placement.x=x;lift=raised;float d=runnerFruitDistance(1);
            int index=int((d-5)/19);
            ok &= std::abs(runnerLeafDistance(1,index)-d)<.001f;
            Color stalkPixel;runnerArt->GetPixel(288+(kind==Pumpkin?62:5),kind==Pumpkin?117:59,&stalkPixel);
            ok &= stalkPixel.GetAlpha()>200;
            for(float age:{60.f,145.f,410.f,740.f}){
                auto f=runnerFruitAt(1,age);auto pin=f.socket(),node=runnerPoint(1,d);
                ok &= std::abs(f.node.X-node.X)+std::abs(f.node.Y-node.Y)<.001f
                      && (pin.X-node.X)*f.dir>0 && (f.center.X-pin.X)*f.dir>0;
            }
        }
        }
        garden=Garden{};idleTurn=0;idleSlot=0;stroll={};kite={};lastTyping=0;
        idleActivity(12);ok &= garden.work.task==Task::Water && save() && load(readback) && readback.work.task==Task::Water;
        advanceWork(jobDuration);ok &= crop(0).age==2 && garden.presses==0 && garden.today==0;
        idleTurn=3;idleActivity(24);ok &= garden.work.task==Task::Feed && garden.work.slot==1;
        advanceWork(jobDuration);ok &= crop(1).age==6;
        for(auto& plot:garden.plots)plot=Empty;
        idleTurn=0;idleActivity(36);kite.step(2);ok &= kite.active && kite.reach()>.99f;
        kite.recall();kite.step(.25f);ok &= kite.reach()>0 && kite.reach()<1;
        kite.step(.35f);ok &= !kite.active;
        // Replaying a held space produces one press per keyboard; releasing
        // it permits an immediate second tap, with no debounce interval.
        garden=Garden{};garden.hidden=1;heldKeys.clear();rollDay();
        RAWKEYBOARD keyEvent{};keyEvent.VKey=VK_SPACE;keyEvent.MakeCode=0x39;
        HANDLE kb1=reinterpret_cast<HANDLE>(1),kb2=reinterpret_cast<HANDLE>(2);
        for(int i=0;i<31;i++)countKey(keyEvent,kb1);
        ok &= garden.today==1 && garden.presses==1 && crop(2).age==1;
        countKey(keyEvent,kb2);keyEvent.Flags=RI_KEY_BREAK;countKey(keyEvent,kb1);
        keyEvent.Flags=0;countKey(keyEvent,kb1);
        ok &= garden.presses==3 && crop(0).age==3 && crop(1).age==3;
        releaseKeyboard(kb2);garden.paused=1;countKey(keyEvent,kb2);
        garden.paused=0;countKey(keyEvent,kb2);ok &= garden.presses==3;
        keyEvent.Flags=RI_KEY_BREAK;countKey(keyEvent,kb2);keyEvent.Flags=0;countKey(keyEvent,kb2);
        ok &= garden.presses==4;heldKeys.clear();
        // An idle fertilizer contact starts the vine timeline on that frame.
        // Adjacent crops stay still, and the next tap only adds one unit.
        garden.hidden=0;crop(0).age=100;crop(1).age=200;crop(2).age=300;
        // Earlier animation checks advanced their manager three seconds into the future.
        motion.close();if(!motion.init() || !motion.reset(plotAges()))return 3;
        clearLetters();catResponse={};bee={};stroll={};kite={};
        assignTask(Task::Feed,2);advanceWork(pickTime);startFrames();
        ok &= plotAges()[2]==306 && motion.pending(plotAges()) && garden.presses==4;
        SendMessageW(host,WM_TIMER,2,0);
        ok &= motion.ticking && !motion.pending(plotAges()) && motion.shown[0]==100 && motion.shown[1]==200;
        motion.sample(GardenMotion::now()+1.,plotAges(),false);
        ok &= std::abs(motion.shown[2]-306.)<.001 && displayedSeasonAge(0)==100;
        countKey(keyEvent,kb1);ok &= plotAges()[2]==307 && garden.presses==5;
        // Exercise the installer preference through the same registry reader and
        // menu builder as the normal startup path, including harvested quantities.
        RegDeleteKeyValueW(HKEY_CURRENT_USER,key,L"Language");ok &= loadLanguage()==Language::English;
        for(Language choice:{Language::English,Language::SimplifiedChinese}){
            ok &= saveLanguage(choice);language=loadLanguage();ok &= language==choice;
            bool en=choice==Language::English;tooltip();
            HMENU entries=gardenMenu();wchar_t caption[96]{};
            GetMenuStringW(entries,4,caption,96,MF_BYCOMMAND);DestroyMenu(entries);
            ok &= wcscmp(caption,en?L"Save and exit":L"保存并退出")==0
               && harvestSummary(Grape,1)==(en?L"Grape · 1 bunch":L"葡萄　1串葡萄")
               && harvestSummary(Grape,2)==(en?L"Grape · 2 bunches":L"葡萄　2串葡萄")
               && wcscmp(stage(Plant{},Potato),en?L"Seed potato sprouting":L"种薯出芽")==0;
        }
        RegDeleteKeyW(HKEY_CURRENT_USER,key);return ok?0:3;
    }
    animationClock=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_MODIFY_STATE|SYNCHRONIZE);
    mouseHook=SetWindowsHookExW(WH_MOUSE_LL,mouseProc,instance,0);
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    tray.hWnd=host;tray.uID=1;tray.uCallbackMessage=TrayEvent;
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.hIcon=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(1),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));
    Shell_NotifyIconW(NIM_ADD,&tray);tooltip();
    if(first){if(!setAuto(true))gardenDialog(tr(L"Desktop Vine", L"桌边葡萄藤"),tr(L"Could not enable launch at sign-in. You can try again in the tray menu.", L"未能启用登录自启，可在托盘菜单重试。"));save();}
    refresh();
    save();
    armSeasonClock();armEmployee();scheduleMidnight();SetTimer(host,9,6500,nullptr);
    runMessageLoop();
    stopFrames();if(animationClock)CloseHandle(animationClock);
    employeeDetail.reset();
    DestroyWindow(side);DestroyWindow(top);DestroyWindow(ground);DestroyWindow(helper);runnerArt.reset();catHeads.reset();for(auto& part:catParts)part.reset();art.reset();gardenerArt.reset();morningArt.reset();bedArt.reset();rosetteArt.reset();leafArt.reset();smallLeaves.reset();GdiplusShutdown(token);motion.close();CoUninitialize();CloseHandle(mutex);return 0;
}
