#pragma once
#include <cmath>
#include <algorithm>
struct SmoothLook {
    float h=0,p=0,vx=0,vy=0;
    float held=0,dir=0;
    bool tracking=false;
    float gain=1.f;
    void reset(){tracking=false;vx=vy=held=dir=0;}
    static float wrap(float a){return std::remainder(a,6.283185307f);}
    bool update(float actualH,float actualP,float x,float y,float dt,bool invert){
        if(!std::isfinite(actualH)||!std::isfinite(actualP)||!std::isfinite(dt)||
           !std::isfinite(x)||!std::isfinite(y)||dt<=0||dt>.10f){reset();return false;}
        const float len=std::hypot(x,y);
        if(len<=.20f){reset();return false;}
        const float t=std::min(1.f,(len-.20f)/.80f);
        if(!tracking || std::abs(wrap(h-actualH))>.32f || std::abs(p-actualP)>.32f){
            reset();h=actualH;p=actualP;tracking=true;
        }
        // Measured on the stock follow camera while stationary.
        const float curve=std::pow(t,1.40f)/len;
        if(x*dir<0 || std::abs(x)<.82f)held=0;
        dir=x;
        if(std::abs(x)>=.82f)held=std::min(.70f,held+dt);
        const float ramp=std::clamp((held-.28f)/.40f,0.f,1.f);
        const float boost=std::clamp((std::abs(x)-.82f)/.18f,0.f,1.f);
        float tx=-x*curve*(2.67f+1.04f*ramp*boost)*gain;
        float ty=y*curve*1.86f*gain*(invert?-1.f:1.f);
        // Integrate exponential velocity response over the actual time step.
        auto advance=[dt](float& velocity,float command){
            if(velocity*command<0)velocity=0;
            constexpr float tau=.025f;
            const float change=(command-velocity)*(-std::expm1(-dt/tau));
            velocity+=change;
            return command*dt-change*tau;
        };
        const float dh=advance(vx,tx),dp=advance(vy,ty);
        h=wrap(actualH+std::clamp(wrap(h+dh-actualH),-.27f,.27f));
        p=actualP+std::clamp(p+dp-actualP,-.12f,.12f);
        p=std::clamp(p,std::min(-1.34f,actualP),std::max(1.34f,actualP));
        return true;
    }
};

