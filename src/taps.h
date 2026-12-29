#pragma once
struct Taps {
    using Time = unsigned long long;
    Time down=0, released=0, hold=250, gap=350;
    bool active=false; int key=0;
    bool pending=false, second=false, blocked=true;
    void clear(){key=0; pending=second=false; blocked=true;}
    int update(Time now,int k,bool allow){
        if(!allow || k==2){clear();return 0;}
        if(blocked){blocked=k!=0;return 0;}
        if(key && k && key!=k){clear();return 0;}
        if(key && !k){
            int old=key; key=0;
            if(now-down>=hold || second){second=false;return 0;}
            if(old==1 || active)return old;
            pending=true; released=now;
        }
        if(k && !key){
            key=k; down=now; second=pending && k==-1 && now-released<=gap;
            pending=false;
        }
        if(pending && now-released>gap){pending=false;return -1;}
        return 0;
    }
};
inline int neighbor(int i,int n,int d){
    if(n<2 || n>=255 || i<0 || i>=n || (d!=1 && d!=-1))return -1;
    return (i+n+d)%n;
}


struct ActiveLeft {
    unsigned long long released=0,until=0;
    bool down=false;
    void reset(){released=until=0;down=false;}
    bool sample(unsigned long long now,int key,unsigned long long gap){
        if(key==2 || key==1){reset();return false;}
        if(key==-1 && !down){
            down=true;
            if(released && now-released<=gap)until=now+300;
        }
        if(!key && down){down=false;released=now;}
        return until && now<until;
    }
};