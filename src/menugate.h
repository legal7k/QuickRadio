#pragma once
struct MenuGate {
    using Time=unsigned long long;
    bool gameplayCursorHidden=false,tequila=false,prevF=false,cursorSeen=false,prevEsc=false;
    Time until=0;
    bool check(Time now,bool f,bool esc,bool cursor,bool other){
        if(f && !prevF){
            tequila=!tequila;
            cursorSeen=false;
            until=now+250;
        }
        if(tequila && cursor)cursorSeen=true;
        if((esc&&!prevEsc) || (tequila && cursorSeen && !cursor && !f)){
            tequila=false;cursorSeen=false;until=now+250;
        }
        prevF=f;prevEsc=esc;
        if(!other && !tequila && !cursor && !f && !esc)gameplayCursorHidden=true;
        if(gameplayCursorHidden && cursor)other=true;
        if(other||f||esc)until=now+200;
        return other||tequila||f||esc||now<until;
    }
};

