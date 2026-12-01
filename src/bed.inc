void updateBedWidth(){
    static ULONGLONG checked=0;static int previousWidth=-1;static HMONITOR previousMonitor=nullptr;
    auto now=GetTickCount64();
    if(previousMonitor==bedMonitor && previousWidth==width && now<checked+1500)return;
    checked=now;previousWidth=width;previousMonitor=bedMonitor;
    HWND bar=FindWindowW(L"Shell_TrayWnd",nullptr);
    HWND trayWnd=FindWindowExW(bar,nullptr,L"TrayNotifyWnd",nullptr);
    HWND arrow=trayWnd?GetDlgItem(trayWnd,1502):nullptr;
    RECT r{};
    float available=125;
    if(MonitorFromWindow(bar,MONITOR_DEFAULTTOPRIMARY)!=bedMonitor)available=216;
    else if(arrow && IsWindowVisible(arrow) && GetWindowRect(arrow,&r))
        available=(work.right-r.right)/scale;
    else if(trayWnd && GetWindowRect(trayWnd,&r))
        available=(work.right-r.left)/scale-28;
    bedWidth=std::clamp(available,3.f,216.f);
}
void scheduleMidnight(){
    SYSTEMTIME t;GetLocalTime(&t);
    UINT ms=((23-t.wHour)*3600+(59-t.wMinute)*60+59-t.wSecond)*1000+1000-t.wMilliseconds;
    SetTimer(host,5,std::max(100u,ms),nullptr);
}
bool onSoil(POINT pt){
    float x=(pt.x-work.left)/scale,y=(pt.y-work.top)/scale;
    return x>=bedLeft() && x<bedLeft()+bedWidth && y>=surfaceY()-2 && y<soilBottom();
}
int slotAt(POINT pt){
    float x=(pt.x-work.left)/scale-bedLeft();
    int slot=std::clamp(int(x*3/bedWidth),0,2);
    unsigned s=garden.plots[slot];
    if(x<0 || x>=bedWidth){
        float best=1e6f;int nearest=2;float worldX=x+bedLeft(),worldY=(pt.y-work.top)/scale;
        for(int i=0;i<3;i++)if(runner(garden.plots[i]) && !needsSeed(i)){
            float d=(worldX-runnerRoot(i))*runnerDirection(i);
            if(d<0 || d>runnerLength(i)+34 || std::abs(worldY-runnerFloor(worldX))>47)continue;
            auto fruit=runnerFruitAt(i,runnerAge(i)-profiles[garden.plots[i]].firstFlower).center;
            float diff=std::hypot(worldX-fruit.X,worldY-fruit.Y);
            if(diff<best){best=diff;nearest=i;}
        }
        return nearest;
    }
    if((pt.y-work.top)/scale<surfaceY()-(vegetable(s)?88:49))return 2;
    return slot;
}
void bedSprite(Graphics& g,int tile,RectF dest,float opacity=1){
    ImageAttributes attr;
    ColorMatrix matrix={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,opacity,0},{0,0,0,0,1}}};
    attr.SetColorMatrix(&matrix);
    g.DrawImage(bedArt.get(),dest,float(tile%3*128),float(tile/3*128),128.f,128.f,UnitPixel,&attr);
}
// The bed sprite has transparent space between the tips of the grass.
float turfHeight[128]{};
bool prepareTurf(){
    constexpr int columns=128,rows=32;
    BYTE alpha[rows][columns];
    for(int y=0;y<rows;y++)for(int x=0;x<columns;x++){
        Color c;if(bedArt->GetPixel(256+x,128+y,&c)!=Ok)return false;
        alpha[y][x]=c.GetAlpha();
    }
    for(int x=0;x<columns;x++){
        int y=0;
        for(;y<rows-1;y++){
            int solid=0;
            for(int k=-4;k<=4;k++){
                int col=std::clamp(x+k,0,columns-1);
                solid+=alpha[y][col]>=190 && alpha[y+1][col]>=190;
            }
            if(solid>=8)break;
        }
        turfHeight[x]=(float(y)+1.5f)*(BedLift+13)/128.f;
    }
    return true;
}
RectF bedTile(int i){
    float step=bedWidth/3;
    return {bedLeft()+i*step-.4f,surfaceY(),step+1,BedLift+13};
}
float catWalkY(){
    return std::min(surfaceY()+8.f,soilBottom()-.55f/scale);
}
float catGroundY(float x){
    int tile=std::clamp(int((x-bedLeft())/(bedWidth/3)),0,2);
    auto rect=bedTile(tile);
    float u=std::clamp((x-rect.X)/rect.Width*128.f-.5f,0.f,127.f);
    int lo=int(u),hi=std::min(lo+1,127);
    float grass=turfHeight[lo]+(turfHeight[hi]-turfHeight[lo])*(u-lo);
    // A tuft can occlude a toe, and a tiny gap can be spanned by its pad.
    // Only the sole conforms to the painted surface, within its contact depth.
    float level=catWalkY();
    return std::clamp(surfaceY()+grass+1.15f,level,std::min(level+1.2f,soilBottom()-.55f/scale));
}
void potatoFlowers(Graphics& g,PointF tip,float bloom,float fade,int slot){
    // Three pedicels fork from the upper shoot. Each corolla is one fused five-pointed star.
    for(int i=0;i<3;i++){
        float opened=ease((bloom-i*.11f)/.30f);
        if(opened==0)continue;
        float fruit=i==1?0.f:ease((bloom-.78f-i*.045f)/.92f);
        float petalsLeft=1-ease((bloom-.65f-i*.06f)/.23f);
        if(!petalsLeft && i==1)continue;
        PointF flower(tip.X+(i-1)*(6.1f+1.8f*fruit)*opened,tip.Y-(i==1?9.f:5.f)*opened+fruit*8);
        line(g,Color(BYTE(235*fade),103,123,68),.65f,tip,flower);
        PointF petals[10];
        for(int k=0;k<10;k++){
            float a=k*.628319f-.82f+i*.55f;
            float r=(k%2?1.85f:4.15f)*opened*petalsLeft;
            petals[k]={flower.X+std::cos(a)*r,flower.Y+std::sin(a)*r*.83f};
        }
        LinearGradientBrush petal(PointF(flower.X-2,flower.Y-3),PointF(flower.X+2,flower.Y+3),
                                 Color(BYTE(255*fade),255,250,242),Color(BYTE(255*fade),191,165,208));
        SolidBrush pollen(Color(BYTE(255*fade),241,177,49));
        if(petalsLeft>0){
            g.FillPolygon(&petal,petals,10);
            if(i==1 && petalsLeft>.45f && opened>.5f)drawVisit(g,slot,flower);
            float cone=opened*petalsLeft;
            g.FillEllipse(&pollen,flower.X-cone,flower.Y-.6f*cone,2.f*cone,2.45f*cone);
        }
        if(fruit>0){
            float r=.15f+4.1f*fruit;
            LinearGradientBrush skin(PointF(flower.X-r,flower.Y),PointF(flower.X+r,flower.Y+r),
                                     Color(BYTE(255*fade),182,194,106),Color(BYTE(255*fade),79,117,54));
            g.FillEllipse(&skin,flower.X-r,flower.Y,r*2,r*1.95f);
            line(g,Color(BYTE(240*fade),91,118,57),.65f,flower,{flower.X-r*.72f,flower.Y+r*.42f});
        }
    }
}
void drawPotatoShoots(Graphics& g,float age,const Plant& plantState,float wind,int slot){
    float gold=ease(plantState.autumnMs/9000.f),fade=1-ease(plantState.autumnMs/19000.f);
    if(fade<=0)return;
    // A seed tuber sends up separate shoots. Draw back stems before the main shoot.
    constexpr float starts[]={82,175,0}, heights[]={44,37,59}, lean[]={-13,13,2};
    for(int stem=0;stem<3;stem++){
        int id=2100+slot*193+stem*43;
        float time=age-starts[stem];
        if(time<0)continue;
        float rise=ease(time/430);
        float h=(stem==2?2.f:0.f)+(heights[stem]+3*noise(id))*rise;
        if(h<.1f)continue;
        float base=(stem-1)*1.7f, bend=(lean[stem]+4*noise(id+1)-2)*rise;
        auto point=[&](float t){
            return PointF(base+t*(bend*(1.4f-.4f*t)+wind*t*1.6f)+std::sin(t*4.7f+stem)*rise*t*1.4f,-t*h);
        };
        Color stalk(BYTE(250*fade),BYTE(88+46*gold),BYTE(113-16*gold),57);
        PointF last=point(0);
        for(int k=1;k<=6;k++){
            float t=k/6.f;
            PointF next=point(t);
            line(g,stalk,.55f+rise*(1-t*.8f),last,next);
            last=next;
        }
        for(int n=0;n<6;n++){
            float open=ease((time-profiles[Potato].firstLeaf-n*profiles[Potato].interval)/115);
            if(open<=0)continue;
            float t=.26f+.14f*n;
            bool left=(n+stem)%2==0;
            float tilt=-.83f+.99f*(1-t)+.36f*open+.33f*(noise(id+n+6)-.5f)+.28f*gold;
            float flutter=std::sin(float(motion.phase)*3.14159f)*std::sin(float(motion.phase)*7-t*2-stem*.4f);
            float angle=(left?3.141593f-tilt:tilt)+flutter*t*.18f;
            float length=(9+9.5f*std::sin(3.14159f*t))*(stem==2?1:.82f)*(.87f+.24f*noise(id+n+13))*open;
            paintedLeaf(g,point(t),length,angle,id+n,open,gold,fade,Potato);
        }
        PointF tip=point(1);
        float bud=1.05f+rise*.42f;
        float tipLeaf=ease((time-profiles[Potato].firstLeaf)/65);
        if(tipLeaf>0){
            paintedLeaf(g,tip,2.6f*tipLeaf,-1.01f,id+20,.15f,gold,fade,Potato);
            paintedLeaf(g,tip,1.9f*tipLeaf,-2.28f,id+21,.08f,gold,fade,Potato);
        }
        SolidBrush young(Color(BYTE(247*fade),BYTE(150+20*gold),BYTE(159-34*gold),83));
        g.FillEllipse(&young,tip.X-bud*.55f,tip.Y-bud,bud,bud*1.4f);
        float bloom=(age-profiles[Potato].firstFlower)/potatoBloomDuration;
        if(stem==2 && bloom>0)potatoFlowers(g,tip,bloom,fade,slot);
    }
}
void rosetteLeaf(Graphics& g,PointF base,float length,float angle,int index,float fade){
    if(length<.2f)return;
    auto state=g.Save();g.TranslateTransform(base.X,base.Y);g.RotateTransform(angle);
    int pose=(index/2)%2;
    constexpr float anchors[]={.50f,.42f};
    if(index%2==0)g.ScaleTransform(-1,1);
    float extent=length*128/124;
    ImageAttributes attr;
    ColorMatrix m={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,fade,0},{0,0,0,0,1}}};
    attr.SetColorMatrix(&m);
    g.DrawImage(rosetteArt.get(),RectF(-extent*anchors[pose],-extent*126/128,extent,extent),
                pose*128.f,0.f,128.f,128.f,UnitPixel,&attr);
    g.Restore(state);
}
void drawRadish(Graphics& g,float age,float wind,float fade,int slot=-1){
    float late=age-boltAge(Radish);
    if(late>0){
        float stretch=ease(late/180);
        PointF tip{stretch*(5+wind*2),-stretch*54.f};
        Color stem(BYTE(255*fade),109,132,67);
        auto stemPoint=[&](float t){return PointF(tip.X*t*t-2.2f*stretch*std::sin(t*3.14f),tip.Y*t);};
        for(int k=1;k<=8;k++)line(g,stem,1.35f-.58f*k/8,stemPoint((k-1)/8.f),stemPoint(k/8.f));
        for(int j=0;j<5;j++){
            float node=.74f+.06f*j,dir=j%2?1.f:-1.f;
            PointF base=stemPoint(node);
            PointF end(base.X+dir*(6-j*.65f)*stretch,base.Y-(2.8f+.55f*j)*stretch);
            line(g,stem,.75f,base,end);
            float petals=ease((late-180-j*10)/40)*(1-ease((late-310-j*10)/45));
            if(petals>0){
                if(slot>=0 && j==1 && petals>.4f)drawVisit(g,slot,end);
                SolidBrush petal(Color(BYTE(255*fade),242,223,243));
                for(int k=0;k<4;k++){
                    auto lob=offset(end,k*1.5708f+j*.45f,1.6f*petals);
                    g.FillEllipse(&petal,lob.X-1.24f*petals,lob.Y-1.24f*petals,2.48f*petals,2.48f*petals);
                }
            }
            float pod=ease((late-340-j*10)/125);
            if(pod>0){
                auto pose=g.Save();g.TranslateTransform(end.X,end.Y);g.RotateTransform(dir*(35+j*4));g.ScaleTransform(pod,pod);
                GraphicsPath husk;
                husk.AddBezier(0.f,0.f,-1.8f,-1.f,-2.f,-3.2f,-.8f,-5.2f);
                husk.AddLine(-.8f,-5.2f,0.f,-8.f);
                husk.AddBezier(0.f,-8.f,1.2f,-5.5f,2.5f,-1.6f,0.f,0.f);
                SolidBrush huskColor(Color(BYTE(250*fade),148,151,88));g.FillPath(&huskColor,&husk);
                line(g,Color(BYTE(178*fade),197,189,122),.45f,{0,-1},{-.2f,-5});
                g.Restore(pose);
            }
        }
    }
    float seed=ease(age/18)*(1-ease((age-115)/100));
    if(seed>0){
        for(int side:{-1,1}){
            PointF end(side*4.9f*seed,-3.8f*seed);
            line(g,Color(BYTE(fade*255),119,148,69),.8f,{0,0},end);
            SolidBrush cotyledon(Color(BYTE(245*fade),151,175,87));
            g.FillEllipse(&cotyledon,end.X-2.8f*seed,end.Y-1.9f*seed,5.6f*seed,3.8f*seed);
        }
    }
    for(int i=0;i<9;i++){
        float expanded=ease((age-profiles[Radish].firstLeaf-i*40)/210);
        float side=i%2?1.f:-1.f;
        float spread=(i<2?54.f:i<5?34.f:12.f)+(noise(620+i)-.5f)*18;
        float len=47.f*(.72f+.30f*noise(656+i))*expanded;
        rosetteLeaf(g,{side,0},len,side*spread+wind*(i%3+1),i,fade);
    }
}
void liftedRadish(Graphics& g,float age,float ms,float shoulder,float wind,float visibleDepth){
    const float pull=ease((ms-115)/560),finish=ease((ms-800)/420);
    auto whole=g.Save();
    g.SetClip(RectF(-72,-175,144,175+visibleDepth),CombineModeIntersect);
    g.TranslateTransform(-5*pull+11*finish,shoulder-64*pull-9*finish);
    g.RotateTransform(3*std::sin(std::min(ms/320,1.f)*6.283f)-7*pull);
    if(finish<1){
        bedSprite(g,3,RectF(-61*.513f,0,61,61),1-finish);
        drawRadish(g,age,wind+1.4f*pull,1-finish);
    }
    g.Restore(whole);
    // Only detached crumbs return to the soil; the harvested root travels upward.
    for(int k=0;k<6;k++){
        float t=std::clamp((ms-275-k*23)/440.f,0.f,1.f);
        if(t<=0 || t>=1)continue;
        float x=(k%2?1:-1)*(2+float(k)*2)*t;
        float y=-4*t*(1-t)*(4+k%3);
        SolidBrush crumb(Color(BYTE(170*(1-t)),121+k*7,88+k*4,58));
        g.FillEllipse(&crumb,x,y,1.5f,1.2f);
    }
}
void drawBed(Graphics& g){
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    const float h=soilBottom(),x0=bedLeft(),y=surfaceY(),step=bedWidth/3;
    // Natural soil depth stays constant; the viewport reveals more of it on lift.
    auto saved=g.Save();
    g.SetClip(RectF(x0,y,bedWidth,h-y),CombineModeIntersect);
    for(int i=0;i<3;i++)bedSprite(g,5,bedTile(i));
    g.Restore(saved);
    for(int i=0;i<3;i++)if(runner(garden.plots[i]) && !needsSeed(i))drawRunnerLeaves(g,i);
    for(int i=0;i<3;i++)if(runner(garden.plots[i]) && !needsSeed(i))drawRunnerFlowersAndFruit(g,i);
    if(trained(garden.plots[2]) && !needsSeed(2))draw(g);
    RectF viewport;g.GetVisibleClipBounds(&viewport);
    for(int i=0;i<3;i++){
        if(!viewport.IntersectsWith(RectF(x0+step*(i+.5f)-82,y-175,164,250)))continue;
        unsigned s=garden.plots[i];if(!vegetable(s) || needsSeed(i))continue;
        const auto& p=crop(i);
        float age=float(seasonAge(p,s));
        if(!p.autumnMs && motion.ticking)age=std::max(0.f,age-float(std::max(0.,inputAge()-motion.shown)));
        // Fit the entire plant, including its roots, in the same coordinate system.
        float fit=std::min(1.f,step/72.f);
        auto pose=g.Save();
        g.TranslateTransform(x0+step*(i+.5f),y);
        g.ScaleTransform(fit,fit);
        float shootBase=1;
        bool potato=s==Potato;
        float start=potato?profiles[s].firstFlower-90.f:profiles[s].firstFlower;
        float full=ease((age-start)/(profiles[s].firstFlower+profiles[s].ripening-start));
        float extent=(potato?66.f:61.f)*full;
        if(!potato){
            // The hypocotyl thickens around the taproot. Only the shoulder rises above soil.
            shootBase=-6*full;
            if(p.autumnMs){
                if(garden.work.task==Task::Pick && garden.work.picked && garden.work.slot==unsigned(i)){g.Restore(pose);continue;}
                liftedRadish(g,age,float(p.autumnMs),shootBase,0,(h-y)/fit);
                g.Restore(pose);continue;
            }
        }
        if(!p.autumnMs){
            auto soil=g.Save();g.SetClip(RectF(-step/fit,-7,2*step/fit,(h-y)/fit+7),CombineModeIntersect);
            float radicle=ease(age/140);
            if(radicle>0)line(g,Color(210,205,182,137),.7f,{0,1},{radicle,1+radicle*13});
            if(potato){
                float stolon=ease((age-150)/260);
                for(int dir:{-1,1})if(stolon>0)line(g,Color(195,199,166,107),.8f,{0,3},{dir*6*stolon,3+stolon*7});
            }
            if(full>0)bedSprite(g,potato?4:3,RectF(-extent*.513f,potato?2.f:shootBase,extent,extent));
            g.Restore(soil);
        }
        float wind=std::sin(float(motion.phase)*3.14159f)*std::sin(float(motion.phase)*6.28f+i*.7f);
        g.TranslateTransform(0,shootBase);
        if(s==Potato)drawPotatoShoots(g,age,p,wind,i);
        else drawRadish(g,age,wind,1-ease(float(p.autumnMs)/19000),i);
        g.Restore(pose);
    }
    if(lift>.1f){
        wchar_t label[64];swprintf(label,64,L"今日 %llu 次",static_cast<unsigned long long>(garden.today));
        Font font(L"Microsoft YaHei UI",10,FontStyleRegular,UnitPixel);
        SolidBrush ink(Color(BYTE(240*lift),255,248,222)),shadow(Color(BYTE(210*lift),62,42,27));
        g.DrawString(label,-1,&font,PointF(x0+5,h-13),&shadow);
        g.DrawString(label,-1,&font,PointF(x0+5,h-14),&ink);
    }
}
