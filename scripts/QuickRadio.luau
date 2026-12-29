local phone=vise.gameui and vise.gameui.phone
local phoneUp=false
local phoneWait=0
local panelWait=0
-- QuickRadio 0.9.2: VISE controller bridge. Preserve all original pad events.
local last, elapsed, broken = -1,0,false
local function tick(dt)
    local left=vise.input.pad_is_down("DPAD_LEFT")
    local right=vise.input.pad_is_down("DPAD_RIGHT")
    local value=(left and 1 or 0)+(right and 2 or 0)
    if not left and not right and not vise.input.pad_connected() then value=3 end
    if vise.input.pad_is_down("START") or vise.input.pad_is_down("BACK") or vise.input.pad_is_down("TOUCHPAD") or vise.input.pad_is_down("Y") then value=3 end
    phoneWait=phoneWait-dt
    if phone and phone.is_open and (phoneWait<=0 or value~=0 or phoneUp) then
        local ok,open=pcall(phone.is_open)
        phoneUp=ok and open==true
        phoneWait=.05
    end
    if phoneUp or vise.input.pad_is_down("DPAD_UP") or (vise.input.pad_is_down("LS") and vise.input.pad_is_down("RS")) then value=3 end
    if vise.input.pad_is_down("DPAD_DOWN") then
        panelWait=0.35
    else
        panelWait=math.max(0,panelWait-dt)
    end
    if panelWait>0 then value=3 end
    local buttons=value
    elapsed=elapsed+dt
    if value~=last or elapsed>=(value>=4 and 0.025 or 0.15) then
        local n=vise.events.emit("quickradio.pad.v4",value)

        last=value
        elapsed=0
    end
end
vise.on_tick(function(dt)
    if broken then return end
    local ok,err=pcall(tick,dt)
    if not ok then broken=true;vise.log("[QuickRadio] bridge error "..tostring(err)) end
end)
vise.log("[QuickRadio 0.9.2] Luau bridge loaded")



local stations={
    [0xF3992334]="AfroBank FM",
    [0xF2082835]="Back Country Radio",
    [0x5869FB39]="The Chamber 106.6",
    [0xE3D4F136]="Circoloco Records Radio",
    [0xA9A65866]="Cocoteo FM",
    [0xCBC02B72]="Dirty South Classics",
    [0x6C585BEC]="Emotion 98.3",
    [0x89290E4E]="Flash FM",
    [0xBD3EE99F]="Gloriana Blues Radio",
    [0xBD4F1E73]="Honey FM",
    [0xEF31C3E4]="Kaleidoscope FM",
    [0x0D1D1DEF]="Leonida Jazz Radio",
    [0x1E46DD6F]="Radio La Ola",
    [0x2D31AB60]="Radio On-U",
    [0xCBECB4F9]="Stockyard FM",
    [0x52D5C2C4]="Symphony FM",
    [0xCBCA9AA8]="The Wipe",
    [0xFD094486]="Thrillbilly Mud Club Radio",
    [0x914C61B6]="The Vault Radio",
    [0xA7E557A1]="VCRR",
    [0xF7AA5DA0]="Vice City FM",
    [0xC93A6878]="V-Rock",
    [0x8AA15692]="WKTT",
    [0xACBC6409]="Worldwide FM",
}
local useLogos, useCustomFont = false, false
local ui=vise.ui
local current=nil
local remaining=0
local function clear()
    current=nil
    remaining=0
end
vise.events.on("quickradio.hud.v8",function(msg)
    clear()
    if not msg or msg.ms<=0 or last==3 or phoneUp or broken then return end
    local id=tonumber(msg.station,16)
    local path=nil
    if useLogos and stations[id] then path="QuickRadioUI/"..string.format("%08X",id)..".png" end
    current={name=string.upper(stations[id] or "RADIO"),song=msg.title or "",artist=msg.artist or "",image=path}
    remaining=math.min(6,msg.ms/1000)
end)
vise.on_tick(function(dt)
    if not current then return end
    remaining=remaining-dt
    if remaining<=0 or phoneUp or last==3 or broken then clear() end
end)
local function round(n) return math.floor(n+.5) end
local fonts={}
local function font(size)
    if not useCustomFont then return 0 end
    size=math.min(128,math.max(6,round(size)))
    if not fonts[size] and ui.load_font then
        fonts[size]=ui.load_font("QuickRadioUI/Bold.ttf",size)
    end
    return fonts[size]
end
local offsets={}
for i=0,11 do
    local a=i*math.pi/6
    offsets[i+1]={math.cos(a),math.sin(a)}
end
local function line(text,cx,cy,px,stroke,limit,alpha)
    if text=="" then return end
    local face=font(px)
    local w,h=ui.measure_text(text,face or 0)
    if w>limit then
        face=font(px*limit/w)
        w,h=ui.measure_text(text,face or 0)
    end
    if w<=0 or h<=0 then return end
    local x,y=round(cx-w*.5),round(cy-h*.5)
    for _,off in ipairs(offsets) do
        ui.draw_text(x+round(off[1]*stroke),y+round(off[2]*stroke),text,0,0,0,alpha,face or 0)
    end
    ui.draw_text(x,y,text,1,1,1,alpha,face or 0)
end
local lastSize=""
local function draw()
    local item=current
    if not item or remaining<=0 or last==3 then return end
    local w,h=ui.viewport_size()
    if not w or not h or w<64 or h<64 then return end
    local s=math.min(h/1080,w/1440)
    local cx=round(w/2)
    local alpha=math.min(1,remaining/.14)
    local edge=math.max(1,round(4*s))
    local size=2*round(54*s)
    local x,y=cx-size/2,round(36*s)
    local drawn=false
    if item.image then
        drawn=ui.draw_image(item.image,x,y,size,size,1,1,1,alpha)
        if drawn then
            ui.draw_rect(x-edge,y-edge,size+2*edge,edge,1,1,1,alpha,0)
            ui.draw_rect(x-edge,y+size,size+2*edge,edge,1,1,1,alpha,0)
            ui.draw_rect(x-edge,y,edge,size,1,1,1,alpha,0)
            ui.draw_rect(x+size,y,edge,size,1,1,1,alpha,0)
        end
    end
    local offset=drawn and 0 or 115*s
    local limit=math.min(w*.9,920*s)
    line(item.name,cx,219*s-offset,31*s,math.max(1,2*s),limit,alpha)
    line(item.song,cx,254*s-offset,26*s,math.max(1,1.6*s),limit,alpha)
    line(item.artist,cx,(item.song=="" and 254 or 282)*s-offset,26*s,math.max(1,1.6*s),limit,alpha)
    local key=tostring(w).."x"..tostring(h).."/"..tostring(drawn).."/"..tostring(font(31*s))
    if key~=lastSize then lastSize=key;vise.log("[QuickRadio 0.9.2] viewport/image/font "..key) end
end
local reported=false
ui.on_hud(function()
    if not current then return end
    local ok,err=pcall(draw)
    if not ok and not reported then reported=true;vise.log("[QuickRadio] HUD error "..tostring(err)) end
end)