struct FlowerVisit {int slot=-1;unsigned ms=0;uint64_t lastPress=0;} bee;
bool needsSeed(int slot){return (garden.work.seedMask&(1u<<slot))!=0;}
void drawVisit(Graphics& g,int slot,PointF flower){
    if(bee.slot!=slot || bee.ms>=2200)return;
    float t=bee.ms/2200.f;
    float alpha=ease(t/.15f)*(1-ease((t-.80f)/.20f));
    float hover=1-ease(t/.44f)+ease((t-.71f)/.29f);
    float x=flower.X+3+hover*8+std::sin(t*11)*1.2f;
    float y=flower.Y-2-hover*5+std::sin(t*18)*.65f;
    SolidBrush wing(Color(BYTE(165*alpha),244,240,214)),honey(Color(BYTE(248*alpha),227,175,76)),dark(Color(BYTE(235*alpha),74,63,44));
    float flap=1.6f+.7f*std::sin(t*130);
    g.FillEllipse(&wing,x-.9f,y-flap,1.8f,flap);g.FillEllipse(&honey,x-1.9f,y-1,3.8f,2.1f);
    g.FillEllipse(&dark,x-2.15f,y-.95f,1.35f,1.8f);line(g,Color(BYTE(230*alpha),94,74,45),.55f,{x+.4f,y-.8f},{x+.35f,y+.7f});
}
