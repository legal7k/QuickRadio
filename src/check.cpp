#include "padbus.h"
#include "look.h"
#include "taps.h"
#include <cstdio>
#include <algorithm>
#define QR_TEST

#include "preview.h"
#include "menugate.h"
#include <windows.h>
static bool keys[256]{};
struct RadioKeyboard {
    int last=3;
    int sample(bool enabled){
        auto down=[](int vk){return ((keys[vk]?0x8000:0)&0x8000)!=0;};
        int held=(down('Q')?1:0)|(down('E')?2:0);
        int edge=held & ~last;
        last=held;
        if(!enabled || held==3 || down(VK_CONTROL) || down(VK_MENU) ||
           down(VK_LWIN) || down(VK_RWIN) || down(VK_TAB) || down('K'))return 0;
        return edge==1?-1:edge==2?1:0;
    }
};
static bool testKeys(){
    RadioKeyboard k;
    auto step=[&](bool q,bool e,bool allow=true){keys['Q']=q;keys['E']=e;return k.sample(allow);};
    if(step(0,0)||step(1,0)!=-1||step(1,0)||step(0,0)||step(0,1)!=1||step(0,1)||step(0,0))return false;
    if(step(1,1)||step(0,0)||step(1,0,false)||step(1,0)||step(0,0))return false;
    keys[VK_TAB]=true; return !step(0,1);
}
int main(){
    if(!testKeys())return 1;
    puts("Keyboard Q/E tests passed");
 ActiveLeft pair;
 if(pair.sample(10,-1,350)||pair.sample(40,0,350)||!pair.sample(130,-1,350))return 121;
 if(pair.sample(450,0,350)||pair.sample(850,-1,350))return 122;
 pair.reset();
 if(pair.sample(950,-1,350)||pair.sample(970,0,350)||pair.sample(980,2,350)||pair.sample(990,-1,350))return 123;
 puts("active-only left pair and menu cancellation passed");
 Taps left;
 left.update(1,0,true);left.update(10,-1,true);
 if(left.update(50,0,true)||left.update(400,0,true)||left.update(401,0,true)!=-1)return 110;
 left.update(500,-1,true);left.update(550,0,true);left.update(900,-1,true);
 if(left.update(950,0,true)||left.update(1400,0,true))return 111;
 left.active=true;
 for(int n=0;n<2;++n){left.update(1450+n*100,-1,true);if(left.update(1500+n*100,0,true)!=-1)return 112;}
 left.active=false;left.update(1700,-1,true);left.update(1750,0,true);left.update(1800,2,true);
 if(left.update(2300,0,true))return 113;
 puts("left single, native double, active double and cancel passed");
 Taps radio;
 radio.update(0,0,true);radio.update(5,-1,true);
 if(radio.update(60,0,true))return 101;
 radio.update(90,1,true);if(radio.update(135,0,true)!=1)return 102;
 radio.active=true;
 for(int i=0;i<10;++i){
    int direction=i<7?1:-1;
    radio.update(150+i*60,direction,true);
    if(radio.update(190+i*60,0,true)!=direction)return 103;
 }
 radio.update(800,-1,true);if(radio.update(1150,0,true))return 104;
 radio.update(1200,1,true);radio.clear();if(radio.update(1250,0,true))return 105;
 puts("independent native text: quick taps, hold and cancel passed");
 ControlTransition edge;
 if(edge.opening(100,false)||!edge.opening(160,false)||!edge.opening(270,true))return 91;
 edge.close(2000,true);
 if(!edge.continuing(2031,true,true,false)||!edge.continuing(2062,true,false,false)||
    !edge.continuing(2099,true,false,false)||edge.continuing(2109,true,false,true))return 92;
 edge.opening(10,true);edge.close(3000,true);
 if(edge.continuing(3001,false,true,false))return 93;
 edge.opening(300,true);edge.close(4000,true);
 if(edge.continuing(4180,true,true,false))return 94;
 edge.opening(300,true);edge.close(5000,false);
 if(edge.continuing(5010,true,true,false))return 95;
 puts("input handoff, cancellation and timeout tests passed");
 MenuGate gate;
 if(!gate.check(100,true,false,false,false)||!gate.check(125,false,false,true,false)||!gate.check(800,false,false,true,false))return 81;
 if(gate.check(1250,false,false,false,false)==false||gate.check(1600,false,false,false,false))return 82;
 if(!gate.check(2000,true,false,false,false)||!gate.check(3000,false,false,false,false)||!gate.check(3100,true,false,false,false)||gate.check(3500,false,false,false,false))return 83;
 if(!gate.check(4000,false,false,false,true)||!gate.check(4100,false,false,false,false)||gate.check(4400,false,false,false,false))return 84;
 if(!gate.check(5000,true,false,false,false)||!gate.check(5500,false,true,false,false)||gate.check(6000,false,false,false,false))return 85;
 if(!gate.check(6100,false,false,true,false) || gate.check(6500,false,false,false,false))return 86;
 Taps latch;
 latch.update(0,0,true);latch.update(20,1,true);latch.clear();
 if(latch.update(100,1,true)||latch.update(130,0,true)||latch.update(150,1,true)||latch.update(230,0,true)!=1)return 87;
 puts("menu guards, cursor capture, held D-pad and rearm passed");
 ExitFade fade;
 fade.begin(100,true);
 if(fade.update(120,true,false,250)!=fade.Quiet || fade.update(400,false,false,250)!=fade.Ignore || fade.update(500,true,true,250)!=fade.Ignore)return 40;
 fade.begin(600,true);
 if(fade.update(650,true,true,250)!=fade.Quiet || fade.update(900,true,true,250)!=fade.Manual)return 41;
 fade.begin(1000,false);if(fade.update(1050,true,false,250)!=fade.Ignore)return 42;
 fade.begin(2000,true);if(fade.update(3200,true,false,250)!=fade.Ignore)return 43;
 puts("exit fade and manual takeover tests passed");
 NextStationQueue queue;
 for(unsigned i=0;i<5;++i){
    if(!queue.update(100*i,true,250)||queue.update(100*i+20,true,250)||!queue.update(100*i+55,false,250))return 30;
 }
 if(queue.count!=5 || queue.ready(500,false,false) || queue.ready(500,true,true))return 31;
 for(unsigned i=0;i<5;++i){
    unsigned t=500+130*i;
    if(!queue.ready(t,true,false))return 32;
    queue.sent(t);
    if(queue.ready(t+100,true,false))return 33;
 }
 queue.update(2000,true,250);
 if(queue.update(2300,false,250)||queue.count)return 34;
 NextStationQueue mix;
 mix.update(10,-1,250,false);mix.update(70,0,250,true);
 if(mix.count)return 50;
 for(int i=0;i<3;++i){int k=i==1?-1:1;mix.update(100+i*90,k,250,true);mix.update(160+i*90,0,250,true);}
 for(int i=0;i<3;++i){if(mix.front()!=(i==1?-1:1))return 51;mix.sent(400+140*i);}
 mix.update(1000,-1,250,true);mix.update(1300,0,250,true);if(mix.count)return 52;
 puts("native LB/RB and inactive left tests passed");
 PreviewTimer q{100,0};
 if(q.step(101,true,false)!=q.Wait || q.step(900,true,false)!=q.Timeout)return 21;
 if(q.step(400,true,true)!=q.Show || q.step(2399,true,true)!=q.Show || q.step(2400,true,true)!=q.Finish)return 22;
 if(q.step(500,false,true)!=q.Finish || q.step(2500,true,false)!=q.Finish)return 23;
 q={100,0}; if(q.step(400,true,true)!=q.Show || q.step(450,true,false)!=q.Wait || q.step(510,true,true)!=q.Show)return 25;
 q.refresh(2300);
 if(q.step(3800,true,true)!=q.Show || q.step(4300,true,true)!=q.Finish)return 24;
 puts("preview timer tests passed");
 PadBus p;
 if(p.read(50)!=2||!p.put("0",1,60)||p.read(100)!=0)return 5;
 if(!p.put("1",1,200)||p.read(200)!=-1||!p.put("2.0",3,250)||p.read(270)!=1)return 6;
 if(p.read(800)!=2||p.put("260104",6,810)||p.put("-1",2,910))return 7;
 float x=0,y=0;
 if(!p.put("1022",4,900)||p.read(901)!=1||!p.axes(901,x,y)||x!=1||y!=-1||p.axes(1100,x,y))return 8;
 if(!p.put("0",1,1110)||p.axes(1110,x,y))return 9;
 SmoothLook a,b;
 if(a.update(0,0,-.19f,0,.03f,false)||!a.update(0,0,1,1,.03f,false)||!b.update(0,0,1,1,.03f,true)||a.h>=0||a.p<=0||b.p!=-a.p||a.update(0,0,1,0,.5f,false))return 10;
 float baseline=0;
 for(int hz:{25,30,60,120}){
    SmoothLook test;
    for(int i=0;i<hz;++i)if(!test.update(test.h,test.p,1,0,1.f/hz,false))return 71;
    if(std::abs(test.vx+3.71f)>.01f)return 75;
    if(!baseline)baseline=test.h;
    if(std::abs(test.h-baseline)>.025f)return 72;
    if(test.update(test.h,test.p,0,0,.02f,false)||test.tracking || test.vx!=0)return 73;
    std::printf("%d Hz target %.5f rad\n",hz,test.h);
 }
 SmoothLook mid,vertical;
 for(int i=0;i<30;++i){
    mid.update(mid.h,mid.p,.53f,0,.02f,false);
    vertical.update(vertical.h,vertical.p,0,1,.02f,false);
 }
 if(std::abs(mid.vx+.77f)>.02f || std::abs(vertical.vy-1.86f)>.02f)return 76;
 puts("measured camera targets passed");
 SmoothLook wrap;
 if(!wrap.update(3.14f,1.33f,-1,1,.04f,false)||wrap.h>=0 || wrap.p>1.34f)return 74;
 puts("camera axes tests passed");
 for(int rt=0;rt<=63;rt++)for(int lt=0;lt<=63;lt++){
    char v[32];unsigned raw=((rt+64*lt)<<18)+1022;
    int len=std::sprintf(v,"%u",raw);
    if(!p.put(v,len,2000)||p.read(2010)!=1||!p.axes(2010,x,y)||x!=1||y!=-1)return 60;
    auto pedals=p.pedals(2010);
    if(pedals.rt!=rt/63.f||pedals.lt!=lt/63.f||pedals.throttle()!=(rt?rt:-lt)/63.f||p.pedals(2121).mask())return 61;
 }
 if(!p.put("0",1,2300)||p.pedals(2300).mask()||p.put("1073741824",10,2400))return 62;
 puts("4096 independent gas/brake combinations passed");
 puts("combined trigger, camera, D-pad and stale input tests passed");
 Taps t;
 auto test=[&](unsigned ms,int k,int want,bool ok=true){return t.update(ms,k,ok)==want;};
 if(!test(0,0,0)||!test(1,1,0)||!test(135,0,1)||!test(400,-1,0)||!test(564,0,0)||!test(915,0,-1))return 1;
 if(!test(1000,-1,0)||!test(1134,0,0)||!test(1201,-1,0)||!test(1302,0,0)||!test(2000,0,0))return 2;
 if(!test(2100,-1,0)||!test(2400,0,0)||!test(2900,0,0)||!test(3000,1,0)||!test(3150,0,0,false))return 3;
 if(neighbor(0,7,-1)!=6||neighbor(6,7,1)!=0||neighbor(5,7,-1)!=4||neighbor(255,7,1)!=-1)return 4;
 puts("gesture and station tests passed");
}

















