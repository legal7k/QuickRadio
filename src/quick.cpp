// QuickRadio 0.6.2 native. Vehicle tuning adapted from Radio Wheel (MIT).
#include <windows.h>
#include "natives.h"

#include <tlhelp32.h>

#include <atomic>
#include <cstdarg>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <algorithm>

#include "events.h"
#include "srcblock.h"
#include "look.h"
namespace {

constexpr int kOff = 255;  // GET_PLAYER_RADIO_STATION_INDEX's answer with the radio off

constexpr uint64_t kGetIndex = 0x3F95236C1750883Bull;

std::string g_dir;  // the folder of RadioWheel.asi, with a trailing backslash
int g_method = 0;  // 0: not tried yet; 1: doesn't work; 2: the request list works
// ---- log and ini -------------------------------------------------------------------------------------------

void logf(const char* fmt, ...) {
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    std::string path = g_dir + "QuickRadio.log";
    if (FILE* f = fopen(path.c_str(), "a")) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        fprintf(f, "%02d:%02d:%02d %s\n", t.wHour, t.wMinute, t.wSecond, line);
        fclose(f);
    }
    logLine((std::string("QuickRadio: ") + line).c_str());
}

std::string iniPath() { return g_dir + "QuickRadio.ini"; }

// ---- the player vehicle's radio emitter ---------------------------------------------------------------------

// VirtualQuery measures the whole region around an address, which takes over a millisecond inside the layer's huge
// blocks of game memory: dozens of these checks made the wheel stall the game as it opened. The regions found
// readable are remembered for a second (these blocks stay for the whole session).
bool readable(const void* p, size_t n) {
    struct Known {
        const char* from = nullptr;
        const char* to = nullptr;
        ULONGLONG until = 0;
    };
    thread_local Known known[8];
    thread_local unsigned turn = 0;
    const char* at = static_cast<const char*>(p);
    const ULONGLONG now = GetTickCount64();
    for (Known& k : known) {
        if (at < k.from || at + n > k.to) continue;
        if (now < k.until) return true;
        // Its second is up. Measuring the region again cost the game a hitch of several milliseconds every second,
        // wheel open or not; reading the bytes asked for is a check too, and takes microseconds.
        static const HANDLE self = GetCurrentProcess();
        char probe[4096];
        bool ok = true;
        for (size_t i = 0; ok && i < n; i += sizeof probe) {
            SIZE_T got = 0;
            const SIZE_T want = (std::min)(n - i, sizeof probe);
            ok = ReadProcessMemory(self, at + i, probe, want, &got) && got == want;
        }
        if (!ok) {
            k = {};
            break;  // gone or changed: measured afresh below
        }
        k.until = now + 1000;
        return true;
    }
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(p, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    auto end = static_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize;
    if (at + n > end) return false;
    known[turn++ % 8] = {static_cast<const char*>(mbi.BaseAddress), end, now + 1000};
    return true;
}

struct Site {
    uint32_t rva;
    std::vector<unsigned char> code;
};
// Build 1.0.2.1's code at each place the offsets and calls below come from.
const Site kSites[] = {
    // the player's own radio on?: rax = [audio global]; ecx = [rax+0xFA0]; rdx = [rax+0xFA8]; call lookup;
    // al = [result+0x3D7]
    {0x4C083B0, {0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x05, 0x3D, 0x4A, 0xF5, 0x05, 0x8B, 0x88, 0xA0, 0x0F, 0x00,
                 0x00, 0x48, 0x8B, 0x90, 0xA8, 0x0F, 0x00, 0x00, 0xE8, 0xE3, 0xC1, 0x3C, 0x00, 0x48, 0x85, 0xC0,
                 0x74, 0x08, 0x8A, 0x80, 0xD7, 0x03, 0x00, 0x00}},
    // the emitter the player hears, the one GET_PLAYER_RADIO_STATION_INDEX reads (+0x1C0): the player's own
    // when its radio is on (+0x3D7), otherwise the one on the entity at audio global +0xF90 (the vehicle)
    {0x4FD4560, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0x8B, 0x89, 0xA0, 0x0F, 0x00, 0x00, 0x48, 0x8B,
                 0x96, 0xA8, 0x0F, 0x00, 0x00, 0xE8, 0x36, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x09, 0x80,
                 0xB8, 0xD7, 0x03, 0x00, 0x00, 0x00, 0x75, 0x11, 0x48, 0x8B, 0x8E, 0x90, 0x0F, 0x00, 0x00}},
    // the lookup of the player's own emitter
    {0x4FD45B0, {0x4C, 0x8B, 0x05, 0x81, 0x28, 0xB8, 0x05, 0xE9, 0x64, 0x00, 0x00, 0x00}},
    // station by index: count at +0x840, pointers at +0x40
    {0x5335960, {0x39, 0x91, 0x40, 0x08, 0x00, 0x00, 0x76, 0x08, 0x89, 0xD0, 0x48, 0x8B, 0x44, 0xC1, 0x40, 0xC3}},
    // emitter update: current +0x1C0 against requested +0x1D0
    {0x2432456, {0x48, 0x8B, 0x86, 0xC0, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xBE, 0xD0, 0x01, 0x00, 0x00}},
    // the station request resolver: list count +0x294, list +0x298
    {0x5259E40, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0xB9, 0x94, 0x02, 0x00, 0x00, 0x00, 0x48, 0x89, 0xD0,
                 0x74, 0x70, 0x48, 0x8B, 0x91, 0x98, 0x02, 0x00, 0x00}},
    // the on/off request resolver: list count +0x2B4, list +0x2B8 (0x14-byte records, value first)
    {0x5259D40, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0xB9, 0xB4, 0x02, 0x00, 0x00, 0x00, 0x48, 0x89, 0xD0,
                 0x74, 0x59, 0x48, 0x8B, 0x91, 0xB8, 0x02, 0x00, 0x00}},
    // emitter update: +0x200 == 1 turns the radio on, == 2 off (into +0x3D7)
    {0x24323AF, {0x8B, 0x86, 0x00, 0x02, 0x00, 0x00, 0x83, 0xF8, 0x01, 0x74, 0x09, 0x83, 0xF8, 0x02, 0x75, 0x0C,
                 0x31, 0xC0, 0xEB, 0x02, 0xB0, 0x01, 0x88, 0x86, 0xD7, 0x03, 0x00, 0x00}},
};

unsigned char* g_base;
bool g_sitesOk;

bool checkSites() {
    g_base = static_cast<unsigned char*>(getGameBase());
    if (!g_base) return false;
    for (auto& s : kSites) {
        unsigned char* p = g_base + s.rva;
        if (!readable(p, s.code.size()) || memcmp(p, s.code.data(), s.code.size()) != 0) {
            logf("code at rva 0x%X isn't build 1.0.2.1's: switching is off", s.rva);
            return false;
        }
    }
    return true;
}

unsigned char* audioGlobal() {
    unsigned char* code = g_base + 0x4C083B0;
    int32_t disp;
    memcpy(&disp, code + 7, 4);
    auto slot = reinterpret_cast<unsigned char**>(code + 11 + disp);
    if (!readable(slot, 8) || !*slot || !readable(*slot, 0x1000)) return nullptr;
    return *slot;
}

using LookupFn = unsigned char*(__fastcall*)(uint32_t, void*);
using HeardFn = unsigned char*(__fastcall*)(void*);

struct Radio {
    unsigned char* personal;  // the player's own emitter: the radio on headphones
    unsigned char* emitter;  // the one the wheel reads and tunes
    unsigned char* station;  // the target station's object; nullptr for "off"
};

bool inRadioVehicle();

// Finds the emitter to use, the one the player hears or on foot always the headphones' (the one heard turns into the
// last vehicle's when the headphones' radio is off), and the station object for `target`.
bool findRadio(int target, Radio& r) {
    unsigned char* g = audioGlobal();
    if (!g) return false;
    uint32_t handle = *reinterpret_cast<uint32_t*>(g + 0xFA0);
    void* ref = *reinterpret_cast<void**>(g + 0xFA8);
    r.personal = reinterpret_cast<LookupFn>(g_base + 0x4FD45B0)(handle, ref);
    r.emitter = inRadioVehicle() ? reinterpret_cast<HeardFn>(g_base + 0x4FD4560)(g) : r.personal;
    if (!r.emitter || !readable(r.emitter, 0x400)) return false;
    r.station = nullptr;
    if (target != kOff) {
        uint32_t count = *reinterpret_cast<uint32_t*>(g + 0x840);
        if (target < 0 || static_cast<uint32_t>(target) >= count || count > 0x100) return false;
        r.station = *reinterpret_cast<unsigned char**>(g + 0x40 + 8 * static_cast<size_t>(target));
        if (!r.station || !readable(r.station, 0x400)) return false;
    }
    return true;
}

// ---- natives -----------------------------------------------------------------------------------------------

int stationIndex() { return vh::invoke<int>(kGetIndex); }

bool inRadioVehicle() {
    Entity me = PLAYER::PLAYER_PED_ID();
    if (!PED::IS_PED_IN_ANY_VEHICLE(me, FALSE, FALSE, FALSE)) return false;
    return AUDIO::DOES_PLAYER_VEH_HAVE_RADIO() != FALSE;
}

// The game's radio list writes the first record of two request lists on the emitter the player hears, which
// its resolvers (rva 0x5259E40, 0x5259D40) take on the next update:
//   station: list +0x298 (count +0x294), 0x18-byte records {station object, u32 sequence, ..., int priority}
//   on/off:  list +0x2B8 (count +0x2B4), 0x14-byte records {int 1 on / 2 off, u32 sequence, ...}
// The sequence rises ~100 a second in the game's writes; the wheel bumps it by one. The radio's on flag is
// +0x3D7 (GET_PLAYER_RADIO_STATION_INDEX keeps the last station while it's off).

struct Entry {
    unsigned char* rec;  // nullptr if the list is empty or unreadable
};

Entry firstEntry(unsigned char* e, size_t countOff, size_t listOff, size_t size) {
    uint32_t n = *reinterpret_cast<uint32_t*>(e + countOff);
    auto list = *reinterpret_cast<unsigned char**>(e + listOff);
    if (!n || n > 64 || !list || !readable(list, size)) return {nullptr};
    return {list};
}

bool radioOn(const Radio& r) { return r.emitter[0x3D7] != 0; }
int heardStation() {
    Radio r;
    if (g_sitesOk && findRadio(0, r)) {
    }
    return stationIndex();
}
struct Asked {
    unsigned char **station, *oldStation, *newStation;
    uint32_t *stSeq, *onSeq, oldStSeq, oldOnSeq;
    int32_t *onValue, oldOn;
    int from;
    bool touchOn, touchSt;
};

// Asks the game for a station, or for the radio off, and returns at once. False: it couldn't be asked.
bool ask(int target, Asked& a) {
    a = {};
    if (g_method == 1) {
        logf("Radio Wheel: switching didn't work on this game (see QuickRadio.log)");
        return false;
    }
    if (!g_sitesOk) {
        logf("Radio Wheel: this game build's radio code isn't the one it knows");
        return false;
    }
    Radio r;
    if (!findRadio(target, r)) {
        logf("tune to %d: the radio or that station wasn't found", target);
        return false;
    }
    Entry st = firstEntry(r.emitter, 0x294, 0x298, 0x18);
    Entry on = firstEntry(r.emitter, 0x2B4, 0x2B8, 0x14);
    if (!st.rec || !on.rec) {
        logf("tune to %d: a request list is empty (station %p, on/off %p)", target, static_cast<void*>(st.rec),
             static_cast<void*>(on.rec));
        return false;
    }
    a.station = reinterpret_cast<unsigned char**>(st.rec);
    a.stSeq = reinterpret_cast<uint32_t*>(st.rec + 8);
    a.onValue = reinterpret_cast<int32_t*>(on.rec);
    a.onSeq = reinterpret_cast<uint32_t*>(on.rec + 4);
    a.oldStation = *a.station;
    a.newStation = r.station;
    a.oldStSeq = *a.stSeq;
    a.oldOnSeq = *a.onSeq;
    a.oldOn = *a.onValue;
    a.from = heardStation();

    if (a.from == kOff || a.oldOn != 1 || r.emitter == r.personal) return false;
    {
        *a.stSeq = a.oldStSeq + 1;
        *a.station = r.station;
        a.touchSt = true;
    }
    return true;
}


#include "taps.h"
#include "menus.h"
bool ready(Entity& car){
    DWORD pid=0; GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    if(pid!=GetCurrentProcessId()){logf("not foreground");return false;} if(auto screen=menus::screen(g_base)){logf("screen: %s",screen);return false;} if(!CAM::IS_SCREEN_FADED_IN()){logf("screen faded");return false;}
    if(!inRadioVehicle()){return false;} if(AUDIO::IS_RADIO_RETUNING()){return false;}
    auto ped=PLAYER::PLAYER_PED_ID();
    car=PED::GET_VEHICLE_PED_IS_USING(ped,FALSE);
    return car.valid() && PED::IS_PED_SITTING_IN_VEHICLE(ped,car)
        && vh::invoke<BOOL>(0x2D6C7D8A73506B74ull,car,FALSE)
        && vh::invoke<Hash>(0x383462BD52AD0E50ull,car)==vh::invoke<Hash>(0x0329D4DB2FC4C2D5ull);
}
bool allowHUD(Entity car,bool simulated=false){
    int pad=padEvents.read(GetTickCount64());
    if((pad!=0 && !(simulated && pad!=2)) || menus::screen(g_base) || !CAM::IS_SCREEN_FADED_IN())return false;
    auto ped=PLAYER::PLAYER_PED_ID();
    if(!car.valid() || !inRadioVehicle() || PED::GET_VEHICLE_PED_IS_USING(ped,FALSE)!=car)return false;
    if(!PED::IS_PED_SITTING_IN_VEHICLE(ped,car))return false;
    return vh::invoke<BOOL>(0x2D6C7D8A73506B74ull,car,FALSE)!=FALSE;
}
#include "nativepreview.h"
#include "menugate.h"
static MenuGate gate;
static bool menuBusy(bool preview){
    using OwnerFn=int(*)(char*,int);
    static auto owner=reinterpret_cast<OwnerFn>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"),"inputOwnerTop"));
    auto host=hostUI.load();
    int32_t menu=0;
    if(host && host->is_menu_open)host->is_menu_open(host->ctx,&menu);
    bool focus=qrFocus();
    CURSORINFO cursor{sizeof(CURSORINFO)};
    bool pointer=focus && GetCursorInfo(&cursor) && (cursor.flags&CURSOR_SHOWING);
    bool f=focus && (GetAsyncKeyState(VK_F10)&0x8000);
    bool esc=focus && (GetAsyncKeyState(VK_ESCAPE)&0x8000);
    bool other=!focus || (GetAsyncKeyState('H')&0x8000) || menu || (owner && owner(nullptr,0)>0) || menus::screen(g_base);
    if(!other && CAM::IS_SCREEN_FADED_IN()){
        auto ped=PLAYER::PLAYER_PED_ID();
        other=!ped.valid() || vh::invoke<BOOL>(0x7030AF245D52AA90ull,ped);
        if(!other && !preview)other=menus::shown(g_base,0x2C790E9Cu)==1;
    }else other=true;
    static bool prior=false;
    bool busy=gate.check(GetTickCount64(),f,esc,pointer,other);
    if(busy!=prior){
        logf("QR92 menu guard %d F10=%d VISE=%d other=%d",int(busy),int(gate.tequila),int(menu),int(other));
        prior=busy;
    }
    return busy;
}
static void indicators(){
    static const Hash left=actionName("input_veh_indicator_left");
    static const Hash right=actionName("input_veh_indicator_right");
    if(!inRadioVehicle())return;
    auto car=PED::GET_VEHICLE_PED_IS_USING(PLAYER::PLAYER_PED_ID(),FALSE);
    if(!car.valid()|| !vh::invoke<BOOL>(0x2D6C7D8A73506B74ull,car,FALSE))return;
    PAD::DISABLE_CONTROL_ACTION(0,left,TRUE);
    PAD::DISABLE_CONTROL_ACTION(0,right,TRUE);
}
static void handleActiveLeft(ActiveLeft& pair,Entity car,int key,ULONGLONG now,ULONGLONG gap){
    if(!pair.sample(now,key,gap))return;
    if(!car.valid() || !inRadioVehicle() || PED::GET_VEHICLE_PED_IS_USING(PLAYER::PLAYER_PED_ID(),FALSE)!=car)return;
    if(!vh::invoke<BOOL>(0x2D6C7D8A73506B74ull,car,FALSE)){
        pair.until=0;
        vh::invoke<void>(0x31B01D2DA84EFE7Bull,car,FALSE);
        logf("QR92 active left pair: requested vehicle radio on");
    }
}
struct RadioKeyboard {
    int last=3;
    int sample(bool enabled){
        auto down=[](int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;};
        int held=(down('Q')?1:0)|(down('E')?2:0);
        int edge=held & ~last;
        last=held;
        if(!enabled || held==3 || down(VK_CONTROL) || down(VK_MENU) ||
           down(VK_LWIN) || down(VK_RWIN) || down(VK_TAB) || down('K'))return 0;
        return edge==1?-1:edge==2?1:0;
    }
};
void scriptMain(){
    RadioKeyboard keyboard;
    RadioPanel preview;
    logf("QuickRadio 0.9.4 Q/E start");
    g_sitesOk=checkSites();
    static const bool screens = g_sitesOk && memcmp(g_base + 0x1D6990, "\x88\x51\x41\x8B\x41\x1C", 6) == 0;
    if(!screens){logf("unsupported build, no tuning");for(;;) WAIT(1000);}
    Taps taps; ActiveLeft pair;
    auto cfg=iniPath();
    taps.hold=std::clamp(GetPrivateProfileIntA("QuickRadio","HoldMs",250,cfg.c_str()),150u,1000u);
    taps.gap=std::clamp(GetPrivateProfileIntA("QuickRadio","DoubleMs",350,cfg.c_str()),150u,700u);
    logf("ready, tap<%llu double<=%llu",taps.hold,taps.gap);
    Entity original{};
    int from=-1, queued=0;
    for(;;){
        WAIT(0);
        bool wasPreview=preview.index>=0;
        if(menuBusy(false) || padEvents.read(GetTickCount64())==2){
            keyboard.sample(false); pair.reset(); queued=0; if(wasPreview)preview.cancel();
            taps.clear();continue;
        }
        indicators();
        if(wasPreview)handleActiveLeft(pair,preview.vehicle,padEvents.read(GetTickCount64()),GetTickCount64(),taps.gap);
        else pair.reset();
        preview.frame();
        int k=padEvents.read(GetTickCount64());
        int kb=keyboard.sample(k==0); bool active=preview.index>=0; taps.active=active;
        static bool received=false, warned=false;
        static const auto began=GetTickCount64();
        if(!received && padEvents.stamp.load()){logf("VISE input online");received=true;}
        if(!received && !warned && GetTickCount64()-began>5000){logf("no VISE events; check Luau bridge");warned=true;}
        int d=0;
        if(active){

            int step=taps.update(GetTickCount64(),k,true);
            queued=std::clamp(queued+step+kb,-12,12);
            if(!queued || AUDIO::IS_RADIO_RETUNING())continue;
            Entity car{};
            if(pair.until==0 && pair.released && !vh::invoke<BOOL>(0x2D6C7D8A73506B74ull,preview.vehicle,FALSE) && GetTickCount64()-pair.released<300)continue;
            if(!ready(car) || car!=preview.vehicle || heardStation()!=preview.index){
                queued=0;continue;
            }
            original=car;from=preview.index;
            d=queued>0?1:-1;queued-=d;
        }else{
            queued=0;
            if(wasPreview){taps.clear();continue;}
            if(!kb && !k && !taps.key && !taps.pending){taps.update(GetTickCount64(),0,true);continue;}
            Entity car{};
            if(!ready(car)){taps.clear();continue;}
            if(kb)taps.clear(); if(!taps.key && !taps.pending){original=car;from=heardStation();}
            if(original!=car){taps.clear();continue;}
            d=kb?kb:taps.update(GetTickCount64(),k,true);
            if(!d || from!=heardStation())continue;
        }
        int target=neighbor(from,AUDIO::GET_NUM_UNLOCKED_RADIO_STATIONS(),d);
        if(target<0 || g_method==1)continue;
        
        Asked request{};
        if(!ask(target,request)){
            logf("request refused; leaving radio unchanged");
            taps.clear();
            continue;
        }
        // Only verify by fresh native reads. Never hold the vehicle's radio across frames.
        bool success=false,permit=true; taps.active=true; preview.cancel();
        const auto requestedAt=GetTickCount64();
        for(int j=0;j<180 && GetTickCount64()-requestedAt<3000;++j){
            WAIT(0);
            if(menuBusy(false))permit=false;
            else if(permit && padEvents.read(GetTickCount64())!=2){indicators();}
            auto tick=GetTickCount64();
            int key=padEvents.read(tick);
            if(tick-requestedAt>1000 || key==2 || !allowHUD(original,true))permit=false;
            if(permit)handleActiveLeft(pair,original,key,tick,taps.gap);
            int extra=keyboard.sample(permit && key==0); if(permit)queued=std::clamp(queued+extra+taps.update(tick,key,true),-12,12); else {queued=0;taps.clear();}
            if(!inRadioVehicle() || PED::GET_VEHICLE_PED_IS_USING(PLAYER::PLAYER_PED_ID(),FALSE)!=original) break;
            if(stationIndex()==target){success=true;break;}
        }
        if(!success){
            logf("switch unconfirmed; disabling further requests until restart");
            g_method=1;
        } else {
            g_method=2;
            
            if(permit && allowHUD(original,true) && padEvents.read(GetTickCount64())!=2){
                preview.start(original,target,vh::invoke<Hash>(0x383462BD52AD0E50ull,original));
            }
        }
        
        if(!success || !permit){queued=0;taps.clear();}
    }
}
}
BOOL APIENTRY DllMain(HMODULE module,DWORD reason,LPVOID reserved){
    if(reason==DLL_PROCESS_ATTACH){
        char path[MAX_PATH]={};GetModuleFileNameA(module,path,MAX_PATH);
        g_dir=path;g_dir.resize(g_dir.find_last_of("/\\")+1);
        
        scriptRegister(module,scriptMain);
    } else if(reason==DLL_PROCESS_DETACH){
        scriptUnregister(module);
    }
    return TRUE;
}
























