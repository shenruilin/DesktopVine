#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>

enum Species : unsigned { Grape, Tomato, Potato, MorningGlory, Radish, Watermelon=7, Pumpkin, SpeciesCount };
// IDs 5 and 6 are part of the version 4 on-disk layout.
constexpr unsigned LegacyCabbage=5, Empty=6;
constexpr unsigned originalSpecies=5;
constexpr unsigned cropsAvailable[]={Grape,Tomato,Potato,MorningGlory,Radish,Watermelon,Pumpkin};
inline bool runner(unsigned s){return s==Watermelon || s==Pumpkin;}
struct Plant {
    uint64_t age = 0, lastTrim = 0, lastCrop = 0;
    uint32_t cuts = 0, crops = 0, milestones = 0;
    uint32_t autumnMs = 0;
    uint64_t seasonStart = 0, woodAge = 0;
};
struct Profile {
    const wchar_t *name, *produce;
    int firstLeaf, interval, firstFlower, ripening, nextBloom;
};
constexpr Profile profiles[] = {
    {L"葡萄",L"串葡萄",55,80,55+12*80,900,750},
    {L"樱桃番茄",L"串番茄",45,62,45+7*62,620,360},
    {L"土豆",L"窝土豆",20,65,20+7*65,520,0},
    {L"圆叶牵牛",L"包种子",50,74,50+9*74,450,330},
    {L"萝卜",L"根萝卜",28,54,280,440,0},
    {},{}, // retired IDs keep older plot selections readable
    {L"西瓜",L"个西瓜",28,49,440,650,0},
    {L"南瓜",L"个南瓜",32,58,510,740,0}
};
enum class Task : uint32_t { Rest, Feed, Mist, Pick, Sow, Water };
struct FarmWork {
    uint64_t basket[originalSpecies]{};
    uint64_t lastCare=0;
    Task task=Task::Rest;
    uint32_t slot=0,species=Empty,ms=0,seedMask=0,pestMask=0,turn=0;
    bool picked=false;
};
struct Garden {
    uint32_t version=6, seed=0;
    uint64_t presses=0;
    uint32_t paused=0, hidden=0, active=Grape;
    Plant plants[originalSpecies]{};
    Plant retiredCabbageHistory{};
    uint32_t plots[3]={Potato,Radish,Grape};
    Plant vegetables[3]{};
    uint32_t day=0;
    uint64_t today=0;
    FarmWork work{};
    Plant runnerHistory[2]{};
    uint64_t runnerBasket[2]{};
    float restPosition=-1;
    uint32_t strollCount=0;
    Plant& history(unsigned s){return runner(s)?runnerHistory[s-Watermelon]:plants[s];}
    uint64_t& stock(unsigned s){return runner(s)?runnerBasket[s-Watermelon]:work.basket[s];}
};
inline uint64_t seasonAge(const Plant& p, unsigned s) {
    return (p.autumnMs?p.lastCrop:p.age)-p.seasonStart;
}
inline int leafCount(const Plant& p,unsigned s) {
    const auto a=seasonAge(p,s);
    const auto& v=profiles[s];
    return a<uint64_t(v.firstLeaf)?0:1+int(std::min<uint64_t>(180,(a-v.firstLeaf)/v.interval));
}
// Set from the actual primary work area before evaluating a grape season.
inline int grapeFlowerAge=profiles[Grape].firstFlower;
inline uint64_t bloomAt(const Plant& p,unsigned s) {
    return p.seasonStart+(s==Grape?grapeFlowerAge:profiles[s].firstFlower);
}
inline bool ripe(const Plant& p,unsigned s) {
    return !p.autumnMs && p.age>=bloomAt(p,s)+profiles[s].ripening;
}
inline bool canTrim(const Plant& p,unsigned s) {
    return !p.autumnMs && s!=Potato && s!=Radish && !runner(s) && leafCount(p,s)>=6 && (!p.cuts || p.age-p.lastTrim>=260);
}
inline void record(Plant& p,unsigned s) {
    if(leafCount(p,s))p.milestones|=1;
    if(p.age>=bloomAt(p,s))p.milestones|=2;
}
inline bool trim(Plant& p,unsigned s) {
    if(!canTrim(p,s))return false;
    p.lastTrim=p.age;++p.cuts;return true;
}
inline bool harvest(Plant& p,unsigned s) {
    if(!ripe(p,s))return false;
    p.lastCrop=p.age;p.autumnMs=1;++p.crops;return true;
}
constexpr uint32_t seasonEndMs=24000;
constexpr int potatoBloomDuration=260;
// Extra growth after the normal vegetable harvest represents a retained seed plant.
inline int boltAge(unsigned s){return profiles[s].firstFlower+profiles[s].ripening+480;}
inline void advanceAutumn(Plant& p,unsigned s,uint32_t elapsed){
    if(!p.autumnMs)return;
    p.autumnMs+=std::min(elapsed,seasonEndMs);
    if(p.autumnMs<(s==Radish?1500u:seasonEndMs))return;
    if(s==Grape)p.woodAge=std::max(p.woodAge,p.lastCrop-p.seasonStart);
    p.seasonStart=p.age;p.autumnMs=0;
}
inline const wchar_t* stage(const Plant& p,unsigned s) {
    if(p.autumnMs){
        if(s==Radish)return L"拔萝卜";
        if(p.autumnMs<6000)return L"采后渐黄";
        if(p.autumnMs<20500)return L"落叶";
        return s==Grape?L"老藤休眠":s==Potato?L"种薯休眠":L"留种过冬";
    }
    if(s==Grape && p.woodAge && !leafCount(p,s))return L"春芽萌动";
    if(s==Radish){
        auto age=seasonAge(p,s);
        if(age>=unsigned(boltAge(s)+340))return L"留种 · 结荚";
        if(age>=unsigned(boltAge(s)+180))return L"留种 · 开花";
        if(age>=unsigned(boltAge(s)))return L"留种 · 抽薹";
        if(ripe(p,s))return L"可收获";
        if(p.age>=bloomAt(p,s))return L"肉质根膨大";
    }
    if(ripe(p,s))return s==Potato?L"块茎可挖":s==MorningGlory?L"蒴果成熟":L"果实成熟";
    if(p.age>=bloomAt(p,s)) {
        if(p.age-bloomAt(p,s)<(s==Potato?potatoBloomDuration:s==MorningGlory?380:100))return L"开花";
        return s==Potato?L"地上结浆果 · 地下块茎膨大":s==MorningGlory?L"蒴果发育":L"幼果发育";
    }
    if(runner(s) && leafCount(p,s)>2)return L"沿地伸蔓";
    if(leafCount(p,s)>1)return L"枝叶生长";
    if(leafCount(p,s))return L"第一片真叶";
    return s==Potato?L"种薯出芽":L"子叶展开";
}
