float runnerVariation(int slot,int key){
    uint32_t x=garden.seed^(uint32_t(key+3791)*0x9e3779b9u)^(uint32_t(slot+3)*0x85ebca6bu);
    x^=x>>16;x*=0x7feb352du;x^=x>>15;return float(x&65535)/65535;
}
float runnerRoot(int slot){return bedLeft()+bedWidth*(slot+.5f)/3;}
int runnerDirection(int slot){
    float x=runnerRoot(slot),w=width/scale;
    if(std::min(x,w-x)>.38f*w)return slot==1?1:-1;
    return x<w*.5f?1:-1;
}
float runnerAge(int slot){
    const Plant& p=crop(slot);auto s=garden.plots[slot];
    double lag=motion.ticking && !p.autumnMs?std::max(0.,inputAge()-motion.shown):0.;
    return float(std::max(0.,double(seasonAge(p,s))-lag));
}
float runnerReach(int slot){
    float root=runnerRoot(slot);
    return std::max(0.f,std::min(430.f+slot*50.f,(runnerDirection(slot)>0?width/scale-root:root)-12.f));
}
float runnerLength(int slot){return std::min(runnerReach(slot),std::max(0.f,runnerAge(slot)-30)*.84f);}
float runnerLeafDistance(int slot,int n){return 5+n*19.f+8*runnerVariation(slot,n+140);}
float runnerFruitDistance(int slot){
    // Spacing the three plots also separates fruit when several runners share one edge.
    float edge=bedLeft()+(runnerDirection(slot)>0?bedWidth:0);
    float desired=std::min(runnerReach(slot)*.79f,std::abs(edge-runnerRoot(slot))+48+slot*55.f);
    int n=std::max(0,int((desired-5)/19));
    if(n>0 && runnerLeafDistance(slot,n)>desired)--n;
    return runnerLeafDistance(slot,n);
}
float runnerFloor(float x){
    float outside=std::max({0.f,bedLeft()-x,x-bedLeft()-bedWidth});
    return bedBottom()-1-(bedBottom()-9-surfaceY())*(1-ease(outside/45));
}
PointF runnerPoint(int slot,float d){
    float x=runnerRoot(slot)+runnerDirection(slot)*d;
    float segment=d/31.f;int k=int(segment);
    float a=runnerVariation(slot,k+400),b=runnerVariation(slot,k+401);
    float wave=(1.3f*std::sin(d*.041f+slot*1.7f)+5.f*(a+(b-a)*ease(segment-k)-.40f))*ease(d/15);
    return {x,runnerFloor(x)-3.2f-slot*1.5f-wave};
}
void gourdSprite(Graphics& g,unsigned species,int tile,RectF rect,float opacity=1){
    if(opacity<=0 || rect.Width<.1f)return;
    ImageAttributes attr;
    if(opacity<1){
        ColorMatrix tint={{{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,opacity,0},{0,0,0,0,1}}};
        attr.SetColorMatrix(&tint);
    }
    g.DrawImage(runnerArt.get(),rect,float(tile*96),species==Pumpkin?96.f:0.f,96.f,96.f,UnitPixel,opacity<1?&attr:nullptr);
}
// Keep one silhouette and one painted stalk tip throughout ripening.
struct RunnerFruit {
    PointF node,center;
    unsigned species;
    int dir;
    int facing()const{return species==Pumpkin?-dir:dir;}
    float size,ripe,tilt;
    PointF point(float x,float y)const{
        float a=tilt*.017453293f,c=std::cos(a),s=std::sin(a);
        x=(x-48)*size/96;y=(y-50)*size/96;
        return {center.X+facing()*(x*c-y*s),center.Y+x*s+y*c};
    }
    PointF socket()const{return species==Pumpkin?point(62,21):point(5,59);}
    void draw(Graphics& g)const{
        if(size<.1f)return;
        auto state=g.Save();g.TranslateTransform(center.X,center.Y);g.ScaleTransform(float(facing()),1.f);g.RotateTransform(tilt);
        float unit=size/96,green=1-ripe;
        // Ripen the opaque rind in place; underlying foliage never bleeds
        // through the pumpkin as it changes from olive to copper.
        ColorMatrix tint={{{1-.68f*green,.40f*green,.11f*green,0,0},
                           {.25f*green,1-.63f*green,.20f*green,0,0},
                           {0,0,1-.52f*green,0,0},{0,0,0,1,0},{0,0,0,0,1}}};
        // Young melons lighten along the same stripes, retaining the painted stem.
        ColorMatrix melon={{{1-.16f*green,0,0,0,0},{0,1-.13f*green,0,0,0},{0,0,1-.09f*green,0,0},
                           {0,0,0,1,0},{.14f*green,.18f*green,.06f*green,0,1}}};
        ImageAttributes attr;if(green>0)attr.SetColorMatrix(species==Pumpkin?&tint:&melon);
        g.DrawImage(runnerArt.get(),RectF(-48*unit,-50*unit,size,size),288.f,species==Pumpkin?96.f:0.f,96.f,96.f,UnitPixel,green>0?&attr:nullptr);
        g.Restore(state);
    }
};
RunnerFruit runnerFruitAt(int slot,float elapsed){
    RunnerFruit f{};f.species=garden.plots[slot];f.dir=runnerDirection(slot);f.node=runnerPoint(slot,runnerFruitDistance(slot));
    float bud=ease((elapsed-30)/42),fill=ease((elapsed-145)/(profiles[f.species].ripening-145.f));
    f.size=bud*(5+(f.species==Pumpkin?38:34)*fill);f.ripe=ease((fill-.38f)/.54f);f.tilt=f.species==Pumpkin?45.f:0.f;
    f.center.X=f.node.X+f.dir*(5.5f*bud+f.size*.78f);
    float resting=runnerFloor(f.center.X)-f.size*(f.species==Pumpkin?.464f:41.f/96);
    f.center.Y=f.node.Y+(resting-f.node.Y)*bud;
    return f;
}
float runnerHarvestX(int slot){
    return runnerFruitAt(slot,float(profiles[garden.plots[slot]].ripening)).socket().X;
}
void drawAttachedFruit(Graphics& g,int slot,float elapsed){
    auto f=runnerFruitAt(slot,elapsed);if(f.size<.1f)return;
    auto tip=f.socket();float adult=ease((f.size-4)/39);
    PointF first{f.node.X+(tip.X-f.node.X)*.32f,f.node.Y-1.f-adult*4};
    PointF last{tip.X-f.dir*(1.2f+adult*5),tip.Y+adult*1.4f};
    // Let the far end overlap the painted cut face; the fruit body cannot hide
    // the portion of stalk running between the leaf axil and the calyx.
    f.draw(g);
    Pen bark(Color(255,86+int(adult*22),116-int(adult*14),55),1.2f+1.5f*adult);
    bark.SetStartCap(LineCapRound);bark.SetEndCap(LineCapRound);
    g.DrawBezier(&bark,f.node,first,last,tip);
    Pen ridge(Color(235,162+int(adult*19),164-int(adult*13),87),.5f+.38f*adult);
    g.DrawBezier(&ridge,PointF{f.node.X,f.node.Y-.35f},{first.X,first.Y-.5f},{last.X,last.Y-.5f},{tip.X,tip.Y-.35f});
    float bloom=ease((elapsed-45)/55)*(1-ease((elapsed-175)/66));
    if(bloom>.01f){
        auto blossom=f.species==Pumpkin?f.point(22,58):f.point(89,62);float extent=(f.species==Pumpkin?18:12)*bloom;
        gourdSprite(g,f.species,1,{blossom.X-extent*.35f,blossom.Y-extent*.94f,extent,extent});
    }
}
void drawRunnerLeaves(Graphics& g,int slot){
    unsigned s=garden.plots[slot];const auto& p=crop(slot);
    float age=runnerAge(slot),length=runnerLength(slot),decay=ease(p.autumnMs/float(seasonEndMs));
    float fade=1-decay;int dir=runnerDirection(slot);auto root=runnerPoint(slot,0);
    float breeze=std::sin(float(motion.phase)*3.14159f);
    float seed=ease(age/25.f)*(1-ease((age-140)/160));
    if(seed>.01f){
        for(int k:{-1,1}){
            auto pose=g.Save();g.TranslateTransform(root.X,root.Y);g.RotateTransform(k*37.f);
            SolidBrush leaf(Color(BYTE(235*seed*fade),139,164,93));g.FillEllipse(&leaf,-2.f,-8*seed,4.f,8*seed);
            g.Restore(pose);
        }
    }
    if(length<=.01f || fade<=0)return;
    GraphicsPath vine;PointF prev=root;
    for(float start=0;start<length;start+=4){
        auto next=runnerPoint(slot,std::min(start+4,length));vine.AddLine(prev,next);prev=next;
    }
    Pen stem(Color(BYTE(245*fade),107+int(decay*32),133-int(decay*18),65),s==Pumpkin?2.05f:1.55f);
    stem.SetLineJoin(LineJoinRound);stem.SetEndCap(LineCapRound);g.DrawPath(&stem,&vine);
    for(int n=0;;n++){
        float d=runnerLeafDistance(slot,n);if(d>length)break;
        auto node=runnerPoint(slot,d);float expand=ease((age-31-d/.84f)/116);
        float v=runnerVariation(slot,n*7+1),v2=runnerVariation(slot,n*7+2),v3=runnerVariation(slot,n*7+3);
        float lean=dir*(n%2?-.65f:.70f)+(v-.5f);
        float stalk=expand*(2.8f+9.5f*v2);float tipScale=.5f+.5f*ease((length-d)/39);
        PointF leafBase{node.X+lean*stalk,node.Y-stalk*(.40f+.68f*v)};
        Color petiole(BYTE(240*fade),115+int(22*v),143,75);
        line(g,petiole,.75f+.45f*v,node,leafBase);
        float size=(s==Pumpkin?26.f:22.f)*(.62f+.59f*v3)*expand*tipScale;
        auto leaf=[&](PointF base,float extent,float angle,bool reverse){
            auto pose=g.Save();g.TranslateTransform(base.X,base.Y);
            g.RotateTransform(angle+breeze*std::sin(d*.028f+float(motion.phase)*6)*5+decay*18);
            g.ScaleTransform(reverse?-.91f:1.f,1);
            gourdSprite(g,s,0,{-extent*.5f,-extent*.95f,extent,extent},fade);g.Restore(pose);
        };
        float angle=lean*(20+59*v2);
        if(v2>.62f && expand>.1f){
            // Laterals emerge from a node and carry their own smaller leaf and tendril.
            float side=dir*(v>.30f?1:-1),span=expand*(15+19*v3);
            PointF elbow{node.X+side*span*.52f,node.Y-3-10*v},end{node.X+side*span,node.Y-2-4*v3};
            Pen lateral(petiole,1.f);g.DrawBezier(&lateral,node,{node.X+side*5,node.Y-.5f},elbow,end);
            leaf(elbow,size*.70f,-angle*.65f,v>.5f);
            PointF coil{end.X+side*3,end.Y-4};
            g.DrawBezier(&lateral,end,{end.X+side*4,end.Y},{coil.X+side*2,coil.Y-2},coil);
            g.DrawBezier(&lateral,coil,{coil.X-side*3,coil.Y-1},{coil.X-side*3,coil.Y+3},{coil.X-side,coil.Y+2});
        }
        leaf(leafBase,size,angle,v>.48f);
    }
    auto tip=runnerPoint(slot,length);float curlSize=ease(length/20)*3.1f;
    Pen tender(Color(BYTE(220*fade),151,168,91),.85f);
    g.DrawBezier(&tender,tip,{tip.X+dir*curlSize,tip.Y},{tip.X+dir*curlSize*2,tip.Y-4},{tip.X+dir*curlSize,tip.Y-4.6f});
}
void drawRunnerFlowersAndFruit(Graphics& g,int slot){
    const Plant& p=crop(slot);if(p.autumnMs)return;
    unsigned s=garden.plots[slot];int dir=runnerDirection(slot);
    float length=runnerLength(slot),elapsed=runnerAge(slot)-profiles[s].firstFlower;
    float dist=runnerFruitDistance(slot);if(elapsed<=0 || length<dist*.55f)return;
    float open=ease(elapsed/55)*(1-ease((elapsed-146)/85));
    // The earlier flower is staminate. The later flower sits above a swelling ovary.
    if(open>.01f){
        auto node=runnerPoint(slot,dist*.55f);
        float size=(s==Pumpkin?18.f:12.f)*open;PointF flower{node.X+dir*3,node.Y-5*open};
        line(g,Color(245,118,137,74),1,node,flower);
        gourdSprite(g,s,1,{flower.X-size/2,flower.Y-size*.88f,size,size});
        drawVisit(g,slot,{flower.X,flower.Y-size*.48f});
    }
    if(length>=dist)drawAttachedFruit(g,slot,elapsed);
}
void runnerExtents(float& left,float& right){
    for(int i=0;i<3;i++)if(runner(garden.plots[i]) && !needsSeed(i)){
        auto end=runnerPoint(i,runnerLength(i));left=std::min(left,end.X-36);right=std::max(right,end.X+36);
    }
}
