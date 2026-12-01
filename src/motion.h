#pragma once
#include <chrono>
#include <array>
#include <initguid.h>
#include <uianimation.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

using PlotAges = std::array<double,3>;

// Each plot follows its own growth target. The breeze is shared by the bed.
class GardenMotion {
    ComPtr<IUIAnimationManager> manager;
    ComPtr<IUIAnimationTransitionLibrary> transitions;
    std::array<ComPtr<IUIAnimationVariable>,3> ages;
    ComPtr<IUIAnimationVariable> breeze;
    PlotAges targets{}, growthEnd{};
    double breezeEnd=0;
    bool schedule(IUIAnimationVariable* track,double time,double seconds,double target){
        ComPtr<IUIAnimationStoryboard> story;
        ComPtr<IUIAnimationTransition> curve;
        return SUCCEEDED(manager->CreateStoryboard(&story))
            && SUCCEEDED(transitions->CreateAccelerateDecelerateTransition(seconds,target,.18,.38,&curve))
            && SUCCEEDED(story->AddTransition(track,curve.Get()))
            && SUCCEEDED(story->Schedule(time));
    }
public:
    PlotAges shown{};
    double phase=1;
    bool ticking=false;
    static double now(){
        using clock=std::chrono::steady_clock;
        static const auto origin=clock::now();
        return std::chrono::duration<double>(clock::now()-origin).count();
    }
    bool init(){
        return SUCCEEDED(CoCreateInstance(CLSID_UIAnimationManager,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&manager)))
            && SUCCEEDED(CoCreateInstance(CLSID_UIAnimationTransitionLibrary,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&transitions)));
    }
    bool pending(const PlotAges& values)const{return targets!=values;}
    bool reset(const PlotAges& values){
        manager->AbandonAllStoryboards();
        targets=shown=values;growthEnd={};phase=1;breezeEnd=0;ticking=false;
        for(size_t i=0;i<ages.size();++i){
            ages[i].Reset();
            if(FAILED(manager->CreateAnimationVariable(values[i],&ages[i])))return false;
        }
        breeze.Reset();return SUCCEEDED(manager->CreateAnimationVariable(1,&breeze));
    }
    bool sample(double time,const PlotAges& values,bool stir){
        manager->Update(time);breeze->GetValue(&phase);
        bool growing=false;
        for(size_t i=0;i<ages.size();++i){
            ages[i]->GetValue(&shown[i]);
            if(time>=growthEnd[i] && targets[i]!=values[i] && schedule(ages[i].Get(),time,.42,values[i])){
                targets[i]=values[i];growthEnd[i]=time+.42;
            }
            growing|=time<growthEnd[i] || targets[i]!=values[i];
        }
        if(stir && time>=breezeEnd){
            ComPtr<IUIAnimationVariable> next;
            if(SUCCEEDED(manager->CreateAnimationVariable(0,&next)) && schedule(next.Get(),time,2.35,1)){
                breeze=next;phase=0;breezeEnd=time+2.35;
            }
        }
        ticking=growing || time<breezeEnd;
        return ticking;
    }
    void close(){for(auto& age:ages)age.Reset();breeze.Reset();transitions.Reset();manager.Reset();}
};
