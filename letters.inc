struct FlyingLetter {
    wchar_t glyph=0;
    double born=0;
    float lane=0,drift=0;
};
FlyingLetter letters[8];
unsigned nextLetter=0;
constexpr double LetterLife=.84;
void clearLetters(){for(auto& item:letters)item={};}
bool lettersAlive(double now){
    for(auto& item:letters)if(item.glyph && now-item.born<LetterLife)return true;
    return false;
}
void emitLetter(unsigned vk,double now){
    if(!placement.letters || (vk!=VK_SPACE && (vk<'A' || vk>'Z')))return;
    auto& last=letters[(nextLetter+7)%8];
    if(last.glyph && now-last.born<.065)return;
    unsigned n=nextLetter%8;
    if(letters[n].glyph && now-letters[n].born<LetterLife)return;
    ++nextLetter;
    letters[n]={wchar_t(vk),now,.18f+.62f*noise(810+n*13),noise(930+n)*22-11};
}
void drawLetters(Graphics& g,double now){
    Font face(L"Segoe UI",10.5f,FontStyleBold,UnitPixel);
    StringFormat center;
    center.SetAlignment(StringAlignmentCenter);center.SetLineAlignment(StringAlignmentCenter);
    for(auto& item:letters){
        if(!item.glyph)continue;
        float t=float((now-item.born)/LetterLife);
        if(t>=1){item={};continue;}
        float up=1-(1-t)*(1-t),pop=.72f+.28f*ease(t/.14f);
        float alpha=(1-ease((t-.48f)/.52f))*(.66f+.34f*ease(t/.06f));
        float x=bedLeft()+bedWidth*item.lane+item.drift*up+3*std::sin(t*4.f);
        float y=surfaceY()+(surfaceY()>55?-1:1)*(4+40*up);
        auto pose=g.Save();g.TranslateTransform(x,y);g.RotateTransform(item.drift*(up-.3f));g.ScaleTransform(pop,pop);
        GraphicsPath leaf;
        leaf.AddBezier(-8.f,3.f,-10.f,-5.f,-4.f,-9.f,8.f,-7.f);
        leaf.AddBezier(8.f,-7.f,10.f,3.f,5.f,9.f,-8.f,3.f);
        SolidBrush paper(Color(BYTE(232*alpha),230,237,191)),ink(Color(BYTE(252*alpha),58,87,54));
        Pen rim(Color(BYTE(190*alpha),121,150,93),.75f);
        g.FillPath(&paper,&leaf);g.DrawPath(&rim,&leaf);
        if(item.glyph==L' '){
            PointF keycap[]={{-3.8f,-1.7f},{-3.8f,1.1f},{3.8f,1.1f},{3.8f,-1.7f}};
            Pen stroke(Color(BYTE(252*alpha),58,87,54),1.2f);g.DrawLines(&stroke,keycap,4);
        }else g.DrawString(&item.glyph,1,&face,PointF(0,-.75f),&center,&ink);
        g.Restore(pose);
    }
}
