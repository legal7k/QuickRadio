#pragma once
#include <atomic>
#include <cstdint>
struct PadBus {
    std::atomic<uint64_t> stamp{0};
    bool put(const char* s,size_t n,uint64_t now){
        if(!s || !n || n>18)return false;
        uint64_t v=0;size_t i=0;
        for(;i<n && s[i]>='0' && s[i]<='9';++i){
            v=10*v+s[i]-'0';
            if(v>0x3fffffff)return false;
        }
        if(!i || (v&0x3ffff)>260103)return false;
        if(i<n){
            if(s[i++]!='.' || i==n)return false;
            for(;i<n;i++)if(s[i]!='0')return false;
        }
        stamp.store((now<<30)|v);return true;
    }
    bool axes(uint64_t now,float& x,float& y)const{
        auto value=stamp.load();
        unsigned xy=(value&0x3ffff)>>2;
        if(!xy || now<(value>>30) || now-(value>>30)>120)return false;
        --xy;x=(int(xy%255)-127)/127.f;y=(int(xy/255)-127)/127.f;
        return true;
    }
    struct Pedals {
        float rt=0,lt=0;
        int mask()const{return (rt>0?1:0)|(lt>0?2:0);}
        float throttle()const{return rt>0?rt:-lt;}
    };
    Pedals pedals(uint64_t now)const{
        auto v=stamp.load();
        if(!v || now<(v>>30) || now-(v>>30)>120 || (v&3)==3)return {};
        return {float((v>>18)&63)/63.f,float((v>>24)&63)/63.f};
    }
    int read(uint64_t now)const{
        auto value=stamp.load();
        if(!value || now<(value>>30)||now-(value>>30)>500)return 2;
        constexpr int keys[4]={0,-1,1,2};
        return keys[value&3];
    }
};


