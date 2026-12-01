#pragma once
#include <chrono>
#include <initguid.h>
#include <uianimation.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;

// Two independent timelines: botanical age, and a brief response of flexible leaves.
class GardenMotion {
    ComPtr<IUIAnimationManager> manager;
    ComPtr<IUIAnimationTransitionLibrary> transitions;
    ComPtr<IUIAnimationVariable> age, breeze;
    double targetAge=0, growthEnd=0, breezeEnd=0;
    bool schedule(IUIAnimationVariable* track,double time,double seconds,double target){
        ComPtr<IUIAnimationStoryboard> story;
        ComPtr<IUIAnimationTransition> curve;
        return SUCCEEDED(manager->CreateStoryboard(&story))
            && SUCCEEDED(transitions->CreateAccelerateDecelerateTransition(seconds,target,.18,.38,&curve))
            && SUCCEEDED(story->AddTransition(track,curve.Get()))
            && SUCCEEDED(story->Schedule(time));
    }
public:
    double shown=0, phase=1;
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
    bool reset(double value){
        manager->AbandonAllStoryboards();
        age.Reset();breeze.Reset();
        targetAge=shown=value;phase=1;growthEnd=breezeEnd=0;ticking=false;
        return SUCCEEDED(manager->CreateAnimationVariable(value,&age)) && SUCCEEDED(manager->CreateAnimationVariable(1,&breeze));
    }
    bool sample(double time,double target,bool stir){
        manager->Update(time);
        age->GetValue(&shown);breeze->GetValue(&phase);
        if(time>=growthEnd && target!=targetAge){
            if(schedule(age.Get(),time,.42,target)){targetAge=target;growthEnd=time+.42;}
        }
        if(stir && time>=breezeEnd){
            ComPtr<IUIAnimationVariable> next;
            if(SUCCEEDED(manager->CreateAnimationVariable(0,&next)) && schedule(next.Get(),time,2.35,1)){
                breeze=next;phase=0;breezeEnd=time+2.35;
            }
        }
        ticking=time<growthEnd || time<breezeEnd || target!=targetAge;
        return ticking;
    }
    void close(){age.Reset();breeze.Reset();transitions.Reset();manager.Reset();}
};
