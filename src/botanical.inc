const Plant& plant(){return garden.plants[garden.active];}
struct GrapeFlowerSite {
    uint64_t season=0;
    float distance=0;
    int age=0;
} flowerSite;
float grapeClusterDistance(){
    if(flowerSite.distance>0 && flowerSite.season==garden.plants[Grape].seasonStart)return flowerSite.distance;
    return upright()+std::min(90.f,width/scale*.15f);
}
void setFlowerSite(GrapeFlowerSite site){
    flowerSite=site;
    RegSetKeyValueW(HKEY_CURRENT_USER,key,L"GrapeFlowerSite",REG_BINARY,&site,sizeof(site));
}
void updateFlowerSite(){
    const auto& grape=garden.plants[Grape];
    if(flowerSite.distance>0 && flowerSite.season!=grape.seasonStart)setFlowerSite({});
    float d=grapeClusterDistance();
    grapeFlowerAge=flowerSite.distance>0?flowerSite.age:
        profiles[Grape].firstLeaf+profiles[Grape].interval*int(std::ceil(d/16.f));
    if(garden.plots[2]==Grape && !flowerSite.distance && seasonAge(grape,Grape)>=uint64_t(grapeFlowerAge))
        setFlowerSite({grape.seasonStart,d,grapeFlowerAge});
}
void readFlowerSite(){
    DWORD size=sizeof(flowerSite);GrapeFlowerSite site{};
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"GrapeFlowerSite",RRF_RT_REG_BINARY,nullptr,&site,&size)
        && size==sizeof(site) && site.distance>0 && site.distance<100000 && site.age>0)flowerSite=site;
}
float nodeDistance(int n){
    if(garden.active==Potato)return 11+n*4.6f;
    return 12+n*(garden.active==Tomato?12.f:16.f)+noise(850+n)*3;
}
double visibleAge(){
    return std::max(0.,(plant().autumnMs?double(plant().lastCrop):motion.shown[2])-double(plant().seasonStart));
}
int nodesAt(double age){
    const auto& v=profiles[garden.active];
    double n=(age-v.firstLeaf)/v.interval;
    return n<0?0:1+int(std::min(2048.,n));
}
float nominalLength(){
    unsigned s=garden.active;
    double age=std::max(visibleAge(),double(plant().woodAge));
    int n=nodesAt(age);
    if(!n)return 6+(nodeDistance(0)-6)*float(age/profiles[s].firstLeaf);
    float fraction=std::clamp(float((age-profiles[s].firstLeaf)/profiles[s].interval-(n-1)),0.f,1.f);
    return nodeDistance(n-1)*(1-fraction)+nodeDistance(n)*fraction;
}
struct CaneCheckpoint{
    uint64_t season=0;unsigned species=Empty;float nominal=0,length=0;
} cane;
bool hasCaneCheckpoint(){return cane.species==garden.active && cane.season==plant().seasonStart;}
float shootLength(){
    unsigned s=garden.active;
    float length=nominalLength(),limit=s==Potato?106.f:s==Tomato?360.f:route();
    if(s==Grape && flowerSite.distance>0)limit=std::max(limit,flowerSite.distance+237);
    if(hasCaneCheckpoint()){
        length=cane.length+std::max(0.f,length-cane.nominal);
        limit=std::max(limit,cane.length);
    }
    return std::min(limit,length);
}
void storeCane(){RegSetKeyValueW(HKEY_CURRENT_USER,key,L"CaneCheckpoint",REG_BINARY,&cane,sizeof(cane));}
void readCane(){
    DWORD size=sizeof(cane);CaneCheckpoint old{};
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"CaneCheckpoint",RRF_RT_REG_BINARY,nullptr,&old,&size)
       && size==sizeof(old) && (old.species==Grape || old.species==MorningGlory)
       && old.length>=0 && old.length<100000 && old.nominal>=0 && old.nominal<100000)cane=old;
}
// Season age drives leaves. The rootstock retains all previous seasons of growth.
float grapeWoodAge(){
    return float(std::max(double(plant().woodAge),double(plant().seasonStart)+visibleAge()));
}
PointF shootPoint(float d){
    bool climbing=garden.active==Grape || garden.active==MorningGlory;
    PointF p=climbing?point(d):PointF(rootX()+3*std::sin(d/21),bedBottom()-9-d);
    // The same travelling gust moves stem, petioles and flower attachments.
    float phase=float(motion.phase), wave=std::sin(3.14159f*phase);
    float flex=(1-std::exp(-d/45.f))*wave*wave*std::sin(phase*6.28f-d*.022f);
    if(climbing && d>upright())p.Y+=1.65f*flex;
    else p.X+=(garden.active==Potato?1.2f:2.f)*flex;
    float lifted=climbing?1-ease(d/std::max(1.f,std::min(340.f,upright()))):1;
    p.Y-=(bedBottom()-9-surfaceY())*lifted;
    if(climbing && d<64){
        // Sink the collar into the grassy rim. The first internodes rise from
        // the soil before the flexible runner bends toward its support.
        float mature=garden.active==Grape?ease(grapeWoodAge()/2900.f):0;
        float u=d/64,release=ease(u);
        p.X=rootX()+(p.X-rootX())*(.27f+.73f*release);
        p.Y+=7.4f*(1-ease(d/10))-(6+14*mature)*std::sin(3.14159f*u)*(1-u)*(1-u);
    }
    return p;
}
void blade(Graphics& g,PointF p,float len,float a,bool heart){
    GraphicsState saved=g.Save();
    g.TranslateTransform(p.X,p.Y);g.RotateTransform(a*57.29578f);
    GraphicsPath path;
    if(heart){
        path.AddBezier(0.f,0.f,-len*.16f,-len*.68f,len*.55f,-len*.48f,len,0.f);
        path.AddBezier(len,0.f,len*.55f,len*.40f,-len*.22f,len*.65f,0.f,0.f);
    }else{
        path.AddBezier(0.f,0.f,len*.2f,-len*.34f,len*.8f,-len*.26f,len,0.f);
        path.AddBezier(len,0.f,len*.65f,len*.3f,len*.23f,len*.3f,0.f,0.f);
    }
    LinearGradientBrush fill(PointF(0,-len*.31f),PointF(0,len*.31f),Color(255,183,196,111),Color(255,79,122,64));
    g.FillPath(&fill,&path);
    line(g,Color(190,205,201,122),.55f,{0,0},{len*.87f,0});g.Restore(saved);
}
PointF offset(PointF p,float a,float d){return {p.X+std::cos(a)*d,p.Y+std::sin(a)*d};}
// A tapering ribbon has continuous shoulders and keeps highlights inside the bark.
void stemRibbon(Graphics& g,float end,float crown,float shoulder,float halfWidth,Color color){
    std::vector<PointF> left,right;
    const int segments=std::max(1,int(std::ceil(end/3)));
    left.reserve(2*segments+2);right.reserve(segments+1);
    for(int i=0;i<=segments;i++){
        float d=std::min(end,i*3.f);
        auto p=shootPoint(d),a=shootPoint(std::max(0.f,d-.5f)),b=shootPoint(d+.5f);
        float dx=b.X-a.X,dy=b.Y-a.Y,norm=std::max(.01f,std::hypot(dx,dy));
        float ratio=1-d/std::max(end,.01f);
        float radius=.38f+crown*std::pow(ratio,1.35f);
        radius*=1+.035f*std::sin(d*.14f)+.025f*std::sin(d*.31f);
        PointF normal{-dy/norm,dx/norm};
        left.emplace_back(p.X+normal.X*radius*(shoulder-halfWidth),p.Y+normal.Y*radius*(shoulder-halfWidth));
        right.emplace_back(p.X+normal.X*radius*(shoulder+halfWidth),p.Y+normal.Y*radius*(shoulder+halfWidth));
    }
    left.insert(left.end(),right.rbegin(),right.rend());
    SolidBrush fill(color);g.FillPolygon(&fill,left.data(),int(left.size()));
}
struct CaneSection {
    PointF center,normal;
    float radius,age;
    PointF at(float side)const{return {center.X+normal.X*radius*side,center.Y+normal.Y*radius*side};}
};
Color caneTint(Color green,Color bark,float t){
    auto mix=[t](int a,int b){return BYTE(a+(b-a)*t);};
    return Color(255,mix(green.GetR(),bark.GetR()),mix(green.GetG(),bark.GetG()),mix(green.GetB(),bark.GetB()));
}
void drawGrapeCane(Graphics& g,float end,float age){
    const float collarLength=std::min(end,64.f);
    int basalSteps=std::max(1,int(std::ceil(collarLength/1.5f)));
    int count=basalSteps+int(std::ceil((end-collarLength)/4.f));
    std::vector<CaneSection> sections;sections.reserve(count+1);
    float years=1-std::exp(-age/3600.f);
    for(int i=0;i<=count;i++){
        float d=i<=basalSteps?collarLength*i/basalSteps:
            collarLength+(end-collarLength)*(i-basalSteps)/(count-basalSteps);
        auto a=shootPoint(std::max(0.f,d-.75f)),b=shootPoint(d+.75f);
        float norm=std::max(.001f,std::hypot(b.X-a.X,b.Y-a.Y));
        float taper=1-d/end;
        float wood=ease((age-d*4.9f-85)/1850.f)*ease((end-d)/68.f);
        float radius=.46f+(.55f+3.9f*years)*taper+years*std::exp(-d/37.f)*(3.5f+1.8f*std::exp(-d/8.f));
        radius*=1+wood*(.07f*std::sin(d*.21f)+.04f*std::sin(d*.37f));
        sections.push_back({shootPoint(d),{-(b.Y-a.Y)/norm,(b.X-a.X)/norm},radius,wood});
    }
    // Paint adjoining lengths in small groups with a shared cross section.
    // Narrow highlights follow the twisted grain, including the bend above soil.
    std::vector<PointF> band;
    auto paint=[&](int first,int last,float lo,float hi,Color color,float twist){
        band.clear();
        auto pt=[&](int i,float side){
            float grain=twist*std::sin(i*.23f+.8f)*sections[i].age;
            return sections[i].at(side+grain);
        };
        for(int i=first;i<=last;i++)band.push_back(pt(i,lo));
        for(int i=last;i>=first;i--)band.push_back(pt(i,hi));
        SolidBrush b(color);g.FillPolygon(&b,band.data(),int(band.size()),FillModeWinding);
    };
    RectF clip;g.GetVisibleClipBounds(&clip);
    // Each five-section bark strip is at most twenty units long.
    // Allow room for bark width and a moving detached cane.
    clip.Inflate(40,40);
    // A continuous undercoat also bridges antialiased joins at colour changes.
    paint(0,count,-1,1,Color(255,100,120,58),0);
    for(int i=0;i<count;){
        int j=std::min(count,i+5);
        bool visible=false;
        for(int k=i;k<=j;k++)if(clip.Contains(sections[k].center)){visible=true;break;}
        if(!visible){i=j;continue;}
        float wood=sections[(i+j)/2].age;
        paint(i,j,-1,1,caneTint(Color(255,128,155,71),Color(255,103,71,48),wood),0);
        paint(i,j,-.78f,-.24f,caneTint(Color(255,169,179,90),Color(255,158,121,79),wood),.13f);
        if(wood>.04f)
            paint(i,j,.27f,.49f,caneTint(Color(255,131,151,71),Color(255,74,53,39),wood),.17f);
        i=j;
    }
    for(int i=1;i+2<count && i<basalSteps+18;i+=3){
        auto& node=sections[i];if(node.age<.1f)continue;
        float side=noise(195+i)*1.35f-.68f;
        auto from=node.at(side),to=sections[i+2].at(side+.1f);
        line(g,Color(BYTE(162*node.age),199,157,102),.58f,from,to);
    }
    for(int i:{8,23,37}){
        if(i+1>=basalSteps)break;
        const auto& section=sections[i];
        float scar=years*section.age;
        if(scar<.06f)continue;
        auto at=section.at(i==23?-.25f:.18f);
        auto pose=g.Save();g.TranslateTransform(at.X,at.Y);
        g.RotateTransform(std::atan2(-section.normal.X,section.normal.Y)*57.29578f);
        float size=section.radius*.68f;
        SolidBrush ridge(Color(BYTE(180*scar),176,135,88)),knot(Color(BYTE(218*scar),84,59,43));
        g.FillEllipse(&ridge,-size,-size*.44f,size*2,size*.88f);
        g.FillEllipse(&knot,-size*.72f,-size*.40f,size*1.48f,size*.6f);
        g.Restore(pose);
    }
    // Small asymmetric root flares merge with the lowest piece of bark.
    auto foot=sections.front().center;
    float mass=years*sections.front().age;
    if(mass>.01f){
        auto collar=sections[std::min(1,count)].center;
        for(int sign:{-1,1}){
            float spread=sign*(sign<0?11.f:8.5f)*mass;
            GraphicsPath flare;
            flare.AddBezier(collar.X,collar.Y-1,foot.X+spread*.5f,foot.Y-2,foot.X+spread*.54f,foot.Y,foot.X+spread,foot.Y+1);
            flare.AddBezier(foot.X+spread,foot.Y+1,foot.X+spread*.62f,foot.Y+2,foot.X,foot.Y+1,collar.X,collar.Y-1);
            SolidBrush bark(Color(BYTE(250*mass),118,84,55));g.FillPath(&bark,&flare);
        }
    }
    // Lay the foreground lip over the cut end so the trunk enters the soil.
    const float soil=surfaceY(),spread=2.4f+9*mass;
    GraphicsPath earth;
    earth.AddBezier(foot.X-spread,soil+8.8f,foot.X-spread*.78f,soil+7.4f,foot.X-spread*.51f,soil+7.8f,foot.X-spread*.28f,soil+6.8f);
    earth.AddBezier(foot.X-spread*.28f,soil+6.8f,foot.X,soil+8.1f,foot.X+spread*.28f,soil+5.8f,foot.X+spread,soil+8.8f);
    earth.CloseFigure();
    SolidBrush loam(Color(246,102,83,44));g.FillPath(&loam,&earth);
    for(int k=0;k<7;k++){
        float x=foot.X+(noise(319+k)*2-1)*spread*.86f;
        line(g,Color(230,129+int(noise(481+k)*32),137,64),.70f,
             {x,soil+8.1f},{x+noise(864+k)*1.9f-1,soil+6.5f+noise(519+k)});
    }
}
void blossom(Graphics& g,PointF p,float r,Color c){
    SolidBrush petal(c),centre(Color(255,204,158,49));
    for(int i=0;i<5;i++){
        auto tip=offset(p,i*1.2566f,r*.58f);
        g.FillEllipse(&petal,tip.X-r*.46f,tip.Y-r*.46f,r*.92f,r*.92f);
    }
    g.FillEllipse(&centre,p.X-r*.24f,p.Y-r*.24f,r*.48f,r*.48f);
}
void grapeTrusses(Graphics& g,float end,double ageSinceBloom){
    // Each truss begins at its own site on the overhead cane.
    constexpr float spacing[]={0,108,237}, matureHeight[]={73,61,67};
    for(int i=0;i<3;i++){
        float d=grapeClusterDistance()+spacing[i];
        float age=float(ageSinceBloom)-spacing[i]*profiles[Grape].interval/16.f;
        if(age<=0 || end<d)continue;
        int nearest=std::max(0,int(std::round((d-13)/16)));
        float node=std::min(end,nodeDistance(nearest));
        PointF joint=shootPoint(node);
        float emerge=ease(age/42.f);
        float fill=ease((age-64)/(profiles[Grape].ripening-64.f));
        float phase=float(motion.phase),swing=std::sin(phase*3.14159f)*std::sin(phase*6.28f-d*.022f-.7f);
        float floorLean=ease((joint.Y+10+fill*matureHeight[i]-(height/scale-9))/std::max(10.f,fill*matureHeight[i]));
        float side=(i%2?1.f:-1.f)*edgeSign();
        PointF stalk(joint.X+(side*4+swing)*emerge,joint.Y+(2+3*fill)*emerge*(1-1.7f*floorLean));
        PointF elbow(joint.X+side*3.0f*emerge,joint.Y+.45f);
        Pen neck(Color(255,129,137,71),.7f+1.3f*emerge);
        neck.SetStartCap(LineCapRound);neck.SetEndCap(LineCapRound);
        g.DrawBezier(&neck,joint,elbow,PointF(stalk.X,stalk.Y-1.8f),stalk);
        float flowers=emerge*(1-ease((age-67)/51));
        if(flowers>.01f){
            for(int j=0;j<10;j++){
                float spread=(1-j*.06f)*emerge;
                PointF bud(stalk.X+spread*((j%3)-1)*3.7f,stalk.Y+emerge*(1+j*.82f));
                line(g,Color(BYTE(210*flowers),141,151,93),.6f,stalk,bud);
                SolidBrush flower(Color(BYTE(246*flowers),214,216,145));
                g.FillEllipse(&flower,bud.X-1.2f,bud.Y-.95f,2.4f,1.9f);
            }
        }
        float set=ease((age-67)/51);
        if(set<=0)continue;
        float extent=8+fill*(matureHeight[i]-8);
        float purple=ease((fill-.42f)/.58f);
        float angle=(i%2?3.f:-4.f)+swing*(5.2f-2.6f*fill)+edgeSign()*107.f*floorLean;
        if(purple<1)sprite(g,4,stalk,extent,angle,set);
        if(purple>0)sprite(g,3,stalk,extent,angle,purple*set);
    }
}
void morningFlowers(Graphics& g,float end,float elapsed){
    for(int i=0;i<3;i++){
        float local=elapsed-i*86;
        if(local<=0)continue;
        int wave=int(local/540);
        float days=std::fmod(local,540.f);
        float d=nodeDistance(6+i*2+wave%4);if(d>end)continue;
        auto joint=shootPoint(d);
        float arm=ease(days/32),side=joint.X>width/scale*.5f?1.f:-1.f;
        float vertical=joint.Y<24?-1.f:1.f;
        PointF base{std::clamp(joint.X-side*(7+i),4.f,width/scale-4),
                    std::clamp(joint.Y-vertical*4,4.f,height/scale-4)};
        base={joint.X+(base.X-joint.X)*arm,joint.Y+(base.Y-joint.Y)*arm};
        float remaining=1-ease((days-495)/45);
        if(remaining<=0)continue;
        line(g,Color(BYTE(255*remaining),114,137,69),1,joint,base);
        float half=ease((days-18)/30),open=ease((days-45)/32),close=ease((days-225)/64);
        float seed=ease((days-275)/44);
        float extent=(8+arm*8+open*8+i*.8f)*(1-.45f*close);
        auto transform=g.Save();g.TranslateTransform(base.X,base.Y);g.ScaleTransform(side,vertical);
        auto paint=[&](int tile,float opacity){
            if(opacity<.005f)return;
            ImageAttributes attr;ColorMatrix tint={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,opacity,0},{0,0,0,0,1}}};
            attr.SetColorMatrix(&tint);
            g.DrawImage(morningArt.get(),RectF(-extent*.947f,-extent*.947f,extent,extent),
                        float(tile%2*96),float(tile/2*96),96.f,96.f,UnitPixel,&attr);
        };
        paint(0,arm*(1-half));
        paint(1,half*(1-open)+close*(1-seed));
        paint(2,open*(1-close));paint(3,seed*remaining);
        g.Restore(transform);
        if(i==0 && open>.18f && close<.8f)
            drawVisit(g,2,{base.X-side*.43f*extent,base.Y-vertical*.45f*extent});
    }
}
void reproductiveGrowth(Graphics& g,float end){
    auto& p=plant();unsigned s=garden.active;
    uint64_t bloom=bloomAt(p,s);
    if(p.autumnMs || motion.shown[2]<double(bloom))return;
    double elapsed=motion.shown[2]-double(bloom);
    if(s==Grape){grapeTrusses(g,end,elapsed);return;}
    if(s==MorningGlory){morningFlowers(g,end,float(elapsed));return;}
    bool tomato=s==Tomato;
    int node=(tomato?5:8)+int(p.crops%3);
    auto joint=shootPoint(std::min(end,nodeDistance(node)));
    float x=std::clamp(joint.X-9,12.f,width/scale-13);
    float extend=ease(float(elapsed)/25);
    PointF stalk{joint.X+(x-joint.X)*extend,joint.Y-4*extend};
    line(g,Color(255,127,141,73),1,joint,stalk);
    for(int i=0;i<(tomato?3:1);i++){
        float days=float(elapsed)-i*12;
        if(days<=0)continue;
        float opening=ease(days/30);
        float petals=opening*(1-ease((days-72)/45));
        float fruit=ease((days-86)/(profiles[s].ripening-86.f-i*12));
        PointF at{stalk.X+(tomato?(i-1)*8.f:0)*opening,stalk.Y+(4+(i%2)*3+fruit*4)*opening};
        line(g,Color(255,131,146,78),.8f,stalk,at);
        if(petals>.01f){
            blossom(g,at,4.5f*petals,Color(255,247,202,65));
            if(!i && petals>.35f)drawVisit(g,2,at);
        }
        if(days>86){
            float set=ease((days-86)/42);
            float r=set*(1.5f+fruit*(tomato?5.8f:2.9f));
            if(r<.05f)continue;
            PointF center(at.X,at.Y+r*.88f);
            float red=ease((fruit-.48f)/.52f);
            Color skin=tomato?Color(255,100+int(122*red),155-int(89*red),64-int(13*red)):
                              Color(255,119+int(34*fruit),149-int(30*fruit),78-int(13*fruit));
            Color light(255,std::min(255,skin.GetR()+44),std::min(255,skin.GetG()+31),skin.GetB()+22);
            LinearGradientBrush brush(PointF(center.X-r,center.Y-r),PointF(center.X+r,center.Y+r),light,skin);
            g.FillEllipse(&brush,center.X-r,center.Y-r,r*2,r*2);
            for(int j=0;j<3;j++)line(g,Color(245,91,122,58),.65f,at,offset(at,j*1.36f+.14f,r*.66f));
        }
    }
}
void draw(Graphics& g){
    const float w=width/scale,h=height/scale,end=shootLength();
    auto& p=plant();unsigned s=garden.active;
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    int nodes=nodesAt(visibleAge());
    double age=visibleAge();
    float autumn=float(p.autumnMs)*.003125f;
    float stemAlpha=s==Grape?1.f:1-ease((autumn-52)/12);
    if(s==Grape){
        drawGrapeCane(g,end,grapeWoodAge());
    }else{
        const float caps[]={0,2.4f,1.65f,1.25f};
        float crown=.36f+caps[s]*(1-std::exp(-float(age)/850.f));
        stemRibbon(g,end,crown,0,1,Color(BYTE(255*stemAlpha),105,139,68));
        stemRibbon(g,end,crown,-.39f,.22f,Color(BYTE(195*stemAlpha),192,171,102));
        stemRibbon(g,end,crown,.72f,.12f,Color(BYTE(115*stemAlpha),79,76,49));
    }
    if(s==Grape && p.woodAge && !p.autumnMs && age<profiles[s].firstLeaf){
        float opening=ease(float(age)/profiles[s].firstLeaf);
        for(float d=12;d<end;d+=57){
            auto bud=shootPoint(d);
            SolidBrush scaleColor(Color(255,127,108,66));
            g.FillEllipse(&scaleColor,bud.X-1.4f,bud.Y-2.2f,2.8f,3.4f);
            if(opening>0)paintedLeaf(g,bud,opening*3,3.9f,int(d),.04f);
        }
    }
    if(s!=Potato && !p.woodAge && nodes<6){
        float len=std::min(8.f,3.f+float(age)*.1f)*(1-ease(float((age-profiles[s].firstLeaf)/profiles[s].interval-3)/2));
        auto pair=shootPoint(5);
        blade(g,pair,len,3.55f,false);blade(g,pair,len,-.58f,false);
    }
    // The attachment position remains fixed until that individual leaf detaches.
    auto autumnLeaf=[&](PointF tip,float length,float angle,int id,float maturity,float shed){
        float gold=ease((autumn-(2+noise(id+920)*9))/17);
        float flight=std::clamp((autumn-shed)/(2.8f+noise(id+311)*2.8f),0.f,1.f);
        if(flight>=1)return;
        tip.X+=flight*(-9+15*std::sin(flight*7+noise(id+49)*3));
        tip.Y+=flight*flight*(28+noise(id+418)*44);
        angle+=gold*.18f+flight*std::sin(flight*6+noise(id+36)*4)*1.4f;
        paintedLeaf(g,tip,length,angle,id,maturity,gold,1-ease((flight-.55f)/.45f));
    };
    RectF foliageClip;g.GetVisibleClipBounds(&foliageClip);
    foliageClip.Inflate(autumn>0?150.f:82.f,autumn>0?150.f:82.f);
    for(int n=0;n<nodes;n++){
        float d=nodeDistance(n);if(d>end+.1f)break;
        auto base=shootPoint(d);
        if(!foliageClip.Contains(base))continue;
        float elapsed=float(age-profiles[s].firstLeaf-double(n)*profiles[s].interval);
        float maturity=ease(elapsed/(profiles[s].interval*(1.8f+noise(n+750)*1.6f)));
        float phase=float(motion.phase);
        float air=std::sin(phase*3.14159f)*std::sin(phase*7.2f +noise(n+22)*.64f-d*.022f);
        // Leaf expansion, blade opening and the petiole settling have separate timing.
        float lift=(1-maturity)*.58f;
        float turn=ease((d-upright()+14)/28);
        float direction=n%2?-.45f+2.9f*turn:3.20f-2.28f*turn;
        float sign=std::clamp(std::cos(direction)*4,-1.f,1.f);
        float a=direction+sign*(maturity*.48f-lift)+(noise(n+300)-.5f)*1.35f;
        a+=air*(.105f+.12f*(1-maturity));
        if((s==Grape || s==MorningGlory) && d>8){
            float floor=ease((base.Y-(height/scale-38))/27);
            float up=std::atan2(-.40f-std::abs(std::sin(a))*.60f,std::cos(a));
            a+=floor*std::remainder(up-a,6.2831853f);
        }
        auto tip=offset(base,a,(1.1f+4*maturity)*(.62f+noise(n+742)*.7f));
        float shed=19+noise(n+721)*35;
        if(autumn<shed)line(g,Color(255,132,144,75),.7f+ .4f*maturity,base,tip);
        float envelope=.58f+.42f*ease(n/4.f);
        float adult=(9.f+20.f*noise(n+400))*envelope;
        if(s==Grape)adult*=1.5f;
        float length=adult*(.045f+.955f*maturity);
        autumnLeaf(tip,length,a+sign*.20f*maturity,n,maturity,shed);
        if(s==Grape && n>=10 && n%3!=0){
            float dir=a+3.0f;
            auto hook=offset(base,dir,5*maturity);
            line(g,Color(255,157,160,78),.75f,base,hook);
            Pen pen(Color(255,157,160,78),.7f);
            g.DrawArc(&pen,hook.X-1.5f,hook.Y-3,3.f,3.f,85.f,275.f);
        }
    }
    if(s==Potato){
        for(int j=0;j<2;j++){
            float opening=ease(float((age-180-j*220)/520));
            if(opening<=0)continue;
            auto base=shootPoint(10+j*7);
            PointF tip{base.X+opening*(j?12.f:-17.f),base.Y-opening*(29+j*8)};
            float breeze=std::sin(float(motion.phase)*3.14159f)*std::sin(float(motion.phase)*6.28f+j);
            tip.X+=opening*breeze*1.65f;
            line(g,Color(BYTE(255*stemAlpha),118,137,77),1.2f,base,tip);
            autumnLeaf(tip,opening*(13+j*2),j?-.62f:3.55f,1014+j,opening,31+j*8);
        }
    }
    if(nodes>=5 && s!=Potato){
        float length=p.cuts?std::min(16.f,std::max(0.f,float(motion.shown[2]-p.lastTrim))*16/260):std::clamp((end-nodeDistance(4))*.5f,0.f,16.f);
        auto root=shootPoint(nodeDistance(4));auto bud=offset(root,3.85f,length);
        line(g,Color(BYTE(255*stemAlpha),123,144,71),1.f,root,bud);
        if(length>0)autumnLeaf(bud,length*.72f,3.7f,1007,ease(length/16),42);
    }
    reproductiveGrowth(g,end);
}
