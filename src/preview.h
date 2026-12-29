#pragma once
struct PreviewTimer {
    using Tick=unsigned long long;
    Tick began=0,shown=0,lastVisible=0;
    enum Result { Wait, Show, Finish, Timeout };
    void refresh(Tick now){if(shown)shown=now;}
    Result step(Tick now,bool valid,bool blur){
        if(!valid || now<began || (!shown && now-began>=2800))return Finish;
        if(!shown && now-began>=800)return Timeout;
        if(!shown && blur)shown=now;
        if(!shown)return Wait;
        if(blur)lastVisible=now;
        if(now-shown>=2000 || (!blur && now-lastVisible>=250))return Finish;
        return blur ? Show : Wait;
    }
};



// One event per short physical press. Only dispatch while the native menu is visible.
struct NextStationQueue {
    using Time=unsigned long long;
    Time pressed=0, next=0;
    int down=0, directions[12]={};
    unsigned count=0,head=0;
    bool update(Time now,int key,Time hold,bool visible=false){
        if(key==down)return false;
        if(key!=0){
            if(down || (key!=1 && !(key==-1 && visible))){
                down=2;return false;
            }
            down=key;pressed=now;return true;
        }
        int direction=down;down=0;
        if(!direction || direction==2 || now-pressed>=hold || (direction==-1 && !visible) || count>=12)return false;
        directions[(head+count)%12]=direction;
        ++count;return true;
    }
    int front()const{return count?directions[head]:0;}
    bool ready(Time now,bool shown,bool busy)const{
        return shown && !busy && count && now>=next;
    }
    void sent(Time now){head=(head+1)%12;--count;next=now+130;}
};

// Track only the ending of an effect from an automatic preview.
struct ExitFade {
    using Tick=unsigned long long;
    Tick start=0,manualSince=0;
    bool active=false;
    enum Action { Ignore, Quiet, Manual };
    void begin(Tick now,bool ours){start=now;manualSince=0;active=ours;}
    Action update(Tick now,bool playing,bool manual,Tick hold){
        if(!active)return Ignore;
        if(!playing||now<start||now-start>=1200){active=false;return Ignore;}
        if(!manual)manualSince=0;
        else if(!manualSince)manualSince=now;
        else if(now-manualSince>=hold){active=false;return Manual;}
        return Quiet;
    }
};


struct ControlTransition {
    using Tick=unsigned long long;
    Tick released=0;
    bool engaged=false;
    void reset(){released=0;engaged=false;}
    bool opening(Tick elapsed,bool shown){
        // Get ahead of the usual 250-300 ms UI activation.
        if(shown || elapsed>=155)engaged=true;
        return engaged;
    }
    void close(Tick now,bool normal){
        if(normal && engaged)released=now;else reset();
    }
    bool continuing(Tick now,bool valid,bool hud,bool nativeReady){
        if(!released)return false;
        Tick elapsed=now-released;
        if(!valid || elapsed>=180 || (!hud && elapsed>=90 && nativeReady)){
            reset();return false;
        }
        return true;
    }
};
