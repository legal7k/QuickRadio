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
        static const unsigned char a[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x4C, 0x8D, 0x35};
        static const unsigned char b[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53};
        // Another mod's hook on the inner lookup (VISE's text hook, a jmp at its start) is fine: the game's own
        // calls go through it too, and its answers (such as GTA6 Custom Radio's names) are what we want.
        const unsigned char* inner = g_base + 0x37580D0;
        const bool hooked = (inner[0] == 0xFF && inner[1] == 0x25) || inner[0] == 0xE9;
        ok = memcmp(g_base + 0xC3F5D0, a, sizeof a) == 0 && (hooked || memcmp(inner, b, sizeof b) == 0);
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
        static const unsigned char a[] = {0xE9, 0x2B, 0x00, 0x00, 0x00};
        static const unsigned char b[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC,
                                          0x28, 0x48, 0x8D, 0xB1, 0x58, 0x01, 0x00, 0x00};
        static const unsigned char c[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01,
                                          0x48, 0x89, 0xCE, 0xFF, 0x90, 0x88, 0x00, 0x00, 0x00};
        ok = memcmp(g_base + 0x5103000, a, sizeof a) == 0 && memcmp(g_base + 0x5103080, b, sizeof b) == 0 &&
             memcmp(g_base + 0x2462C30, c, sizeof c) == 0;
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
// VISE docs/ui/radio.md, GTA VI 1.0.2.1. Read only the current tile key.
static uint64_t radioPicture(unsigned station) {
    auto g=audioGlobal();
    if(!g || !station)return 0;
    struct Tile {uint32_t station,label; uint64_t key,reserved;};
    static_assert(sizeof(Tile)==24);
    __try {
        const Tile* rows=nullptr; uint16_t count=0;
        memcpy(&rows,g+8,8); memcpy(&count,g+16,2);
        if(!rows || !count || count>256 || !readable(rows,count*sizeof(Tile)))return 0;
        for(unsigned i=0;i<count;i++)
            if(rows[i].station==station)return rows[i].key;
    } __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
    return 0;
}
struct RadioPanel {
    uint64_t tile=0;
    unsigned lastSong=0;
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
        cancel(); id=key;tile=radioPicture(id);lastSong=0;
        vehicle=car;index=station;song={};
        end=GetTickCount64()+6000;next=end-5880;
    }
    void read(){
        Radio r{};
        if(!textSiteOk() || !songSiteOk() || !findRadio(index,r) || !r.station)return;
        auto number=songNumber(r.station);
        if(number==lastSong && !song.title.empty() && !song.artist.empty())return;
        lastSong=number;
        Song fresh;
        if(number>1){
            auto n=std::to_string(number);
            char buf[256];
            if(gameTextRaw(textHash(n+"S"),buf,sizeof buf,true))fresh.title=upper(buf);
            if(gameTextRaw(textHash(n+"A"),buf,sizeof buf,true))fresh.artist=upper(buf);
        }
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
                char prefix[144];
                sprintf_s(prefix,"{\"station\":\"%08X\",\"tile\":\"0x%016llX\",\"ms\":%llu,\"title\":",id,tile,end-now);
                sendHud(std::string(prefix)+qrQuoted(song.title)+",\"artist\":"+qrQuoted(song.artist)+"}");
                sent=true;
            }
        }
    }
};


