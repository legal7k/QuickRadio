static bool qrFocus(){
    DWORD pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    return pid==GetCurrentProcessId();
}
static Hash actionName(const char* name){
        unsigned h=0;
        while(*name){h+=static_cast<unsigned char>(*name++);h+=h<<10;h^=h>>6;}
        h+=h<<3;h^=h>>11;return h+(h<<15);
    }
    // ---- the game's own text ----------------------------------------------------------------------------------------
// The radio list's text objects carry a table id (+0x20, the same for every label seen) and a text hash (+0x28,
// for a station the hash GET_RADIO_STATION_NAME returns). rva 0xC3F5D0(&copy, hash, &table) finds the text
// source under the text lock; its vtable[1](source, 0, &result) puts the string at result+0x18.
constexpr uint64_t kTextTable = 0x000003C4DB982272ull;
constexpr uint64_t kNoTable = 0xFFFFFFFF00000000ull;  // the lookup then searches all loaded tables
constexpr uint32_t kTurnOffText = 0x9D0E24FD;  // "Turn Off" in the radio list
using TextSourceFn = void* (*)(uint64_t*, uint32_t, uint64_t*);
using TextGetFn = bool (*)(void*, uint8_t, void*);

bool textSiteOk() {
    static int ok = -1;
    if (ok < 0) {
        static const Fingerprint a = {12, {218,237,95,176,10,236,119,201,67,14,200,160,102,3,68,182,220,57,118,125,76,142,22,139,153,181,209,90,168,34,88,166}};
        static const Fingerprint b = {12, {117,214,181,81,208,247,109,232,24,4,96,166,35,185,102,191,183,112,118,97,54,97,95,122,248,125,39,129,242,195,246,9}};
        // Another mod's hook on the inner lookup (VISE's text hook, a jmp at its start) is fine: the game's own
        // calls go through it too, and its answers (such as GTA6 Custom Radio's names) are what we want.
        unsigned char* inner = g_base + 0x37580D0;
        const bool hooked = (inner[0] == 0xFF && inner[1] == 0x25) || inner[0] == 0xE9;
        ok = matchesBuild(g_base + 0xC3F5D0,a) && (hooked || matchesBuild(inner,b));
        if (ok && hooked) logf("text lookup is hooked by another mod (VISE?); going through its hook");
        if (!ok) logf("text lookup code isn't the expected one; using plain station labels");
    }
    return ok == 1;
}

// anyTable: search every loaded text table (song texts are in their own one) instead of the main one.
bool gameTextRaw(uint32_t hash, char* out, size_t n, bool anyTable = false) {
    __try {
        uint64_t table = kTextTable, copy = anyTable ? kNoTable : kTextTable;
        void* src = reinterpret_cast<TextSourceFn>(g_base + 0xC3F5D0)(&copy, hash, anyTable ? nullptr : &table);
        if (!src) return false;
        alignas(16) unsigned char result[0x20] = {};
        auto get = reinterpret_cast<TextGetFn>((*reinterpret_cast<void***>(src))[1]);
        if (!get(src, 0, result)) return false;
        const char* t = *reinterpret_cast<const char**>(result + 0x18);
        if (!t) return false;
        size_t i = 0;
        for (; i + 1 < n && t[i]; ++i) out[i] = t[i];
        out[i] = 0;
        return i > 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// ---- the song a station is playing ------------------------------------------------------------------------------
// As the game's radio list does it (rva 0x4C0BBD0 title, 0x4C0BD00 artist): rva 0x5103000(station) is the track
// now playing, rva 0x2462C30(track) its text number at the current play position (0 or 1: none), and the texts
// are the hashes of "<number>S" (title) and "<number>A" (artist). Talk shows have only one of the two.
struct Song {
    std::string title, artist;
};

bool songSiteOk() {
    static int ok = -1;
    if (ok < 0) {
        static const Fingerprint a = {5, {90,141,221,67,39,21,57,1,112,218,133,191,74,113,123,117,146,33,139,12,117,206,50,64,177,7,212,172,120,160,166,63}};
        static const Fingerprint b = {20, {40,8,181,74,100,101,56,129,73,90,211,67,253,14,200,23,173,63,195,139,193,114,109,64,19,171,99,205,184,31,253,39}};
        static const Fingerprint c = {17, {249,165,218,30,205,202,174,189,102,34,154,156,21,253,33,218,46,75,126,214,113,148,19,75,70,50,62,139,236,210,222,107}};
        ok = matchesBuild(g_base + 0x5103000,a) && matchesBuild(g_base + 0x5103080,b) &&
             matchesBuild(g_base + 0x2462C30,c);
        if (!ok) logf("current song code isn't the expected one; no track info");
    }
    return ok == 1;
}

uint32_t songNumber(void* station) {
    __try {
        void* track = reinterpret_cast<void* (*)(void*)>(g_base + 0x5103000)(station);
        return track ? reinterpret_cast<uint32_t (*)(void*)>(g_base + 0x2462C30)(track) : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
uint32_t textHash(const std::string& s) {
    uint32_t h = 0;
    for (char ch : s) {
        h += static_cast<unsigned char>(ch >= 'A' && ch <= 'Z' ? ch + 32 : ch);
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

// Capitals, accented letters included, as the game's radio list shows song texts.
std::string upper(const char* utf8) {
    wchar_t w[256];
    char out[768];
    if (!MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, 256)) return utf8;
    CharUpperW(w);
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, sizeof out, nullptr, nullptr)) return utf8;
    return out;
}

static std::string qrQuoted(const std::string& s){
    std::string out(1,'"');
    for(unsigned char ch:s){
        if(ch=='"' || ch=='\\')out+='\\';
        out+=ch<32?' ':char(ch);
    }
    return out+'"';
}
static void sendHud(const std::string& json){
    constexpr char name[]="quickradio.hud.v8";
    auto host=hostUI.load();
    if(!host || !host->emit_event || host->emit_event(host->ctx,{name,sizeof(name)-1},
        {json.data(),static_cast<uint32_t>(json.size())},VISE_EVENT_EMIT_DEFERRED)!=VISE_OK)
        logf("native HUD event failed");
}
struct RadioPanel {
    int index=-1;
    unsigned id=0;
    Entity vehicle{};
    ULONGLONG end=0,next=0;
    Song song;
    bool sent=false;
    void cancel(){
        if(sent)sendHud("false");
        sent=false;index=-1;
    }
    void start(Entity car,int station,unsigned key){
        cancel(); id=key;
        vehicle=car;index=station;song={};
        end=GetTickCount64()+6000;next=end-5880;
    }
    void read(){
        Radio r{};
        if(!textSiteOk() || !songSiteOk() || !findRadio(index,r) || !r.station)return;
        auto number=songNumber(r.station);
        Song fresh;
        if(number>1){
            auto n=std::to_string(number);
            char buf[256];
            if(gameTextRaw(textHash(n+"S"),buf,sizeof buf,true))fresh.title=upper(buf);
            if(gameTextRaw(textHash(n+"A"),buf,sizeof buf,true))fresh.artist=upper(buf);
        }
        if(song.title!=fresh.title || song.artist!=fresh.artist || next==end-5880)
            logf("track %u %s / %s",number,fresh.title.c_str(),fresh.artist.c_str());
        song=fresh;
    }
    void frame(){
        if(index<0)return;
        auto now=GetTickCount64();
        HWND win=GetForegroundWindow();DWORD pid=0;GetWindowThreadProcessId(win,&pid);
        RECT rc{};
        if(now>=end || pid!=GetCurrentProcessId() || !GetClientRect(win,&rc) || rc.right<=0 || rc.bottom<=0 ||
           ((GetAsyncKeyState(VK_ESCAPE)|GetAsyncKeyState(VK_TAB)|GetAsyncKeyState('M'))&0x8000) ||
           !allowHUD(vehicle,true) || stationIndex()!=index){cancel();return;}
        if(now>=next){
            Song old=song;
            read();next=now+300;
            if(!sent || old.title!=song.title || old.artist!=song.artist){
                char prefix[96];
                sprintf_s(prefix,"{\"station\":\"%08X\",\"ms\":%llu,\"title\":",id,end-now);
                sendHud(std::string(prefix)+qrQuoted(song.title)+",\"artist\":"+qrQuoted(song.artist)+"}");
                sent=true;
            }
        }
    }
};


