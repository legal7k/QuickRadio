local phone=vise.gameui and vise.gameui.phone
local phoneUp=false
local phoneWait=0
local panelWait=0
-- QuickRadio 0.9.9: VISE controller bridge. Preserve all original pad events.
local last, elapsed, broken = -1,0,false
local function tick(dt)
    local left=vise.input.pad_is_down("DPAD_LEFT")
    local right=vise.input.pad_is_down("DPAD_RIGHT")
    local value=(left and 1 or 0)+(right and 2 or 0)

    if vise.input.pad_is_down("START") or vise.input.pad_is_down("BACK") or vise.input.pad_is_down("TOUCHPAD") or vise.input.pad_is_down("Y") then value=3 end
    phoneWait=phoneWait-dt
    if phone and phone.is_open and (phoneWait<=0 or (value~=last and value~=0)) then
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

    elapsed=elapsed+dt
    if value~=last or elapsed>=(value>=4 and 0.025 or 0.15) then
        vise.events.emit("quickradio.pad.v4",value)
        last=value
        elapsed=0
    end
end
vise.on_tick(function(dt)
    if broken then return end
    local ok,err=pcall(tick,dt)
    if not ok then broken=true;vise.log("[QuickRadio] bridge error "..tostring(err)) end
end)
vise.log("[QuickRadio 0.9.9] Luau bridge loaded")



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
local ui=vise.ui


local current,remaining,heldKey=nil,0,nil
local api=vise.gameui
local native=vise.native
local signature="u64,u64,f32,f32,f32,f32,f32,i32,i32,i32,i32,f32,f32,f32,f32->"
local function release()
    if heldKey then pcall(api.texture_set_release,heldKey);heldKey=nil end
end
local function clear()
    release();current=nil;remaining=0
end
local cachedW,cachedH,cachedY
vise.events.on("quickradio.hud.v8",function(msg)
    if type(msg)~="table" or not msg.ms or msg.ms<=0 or last==3 or phoneUp or broken then clear();return end
    local key=msg.tile
    if type(key)~="string" or not key:match("^0x%x+$") or key:match("^0x0+$") or #key~=18 then key=nil end
    if key~=heldKey then release() end
    current={name=string.upper(stations[tonumber(msg.station,16)] or "RADIO"),song=msg.title or "",artist=msg.artist or "",key=key,wait=0,tries=0,age=0,w=cachedW,h=cachedH,cy=cachedY}
    remaining=math.min(6,msg.ms/1000)
end)
local function picture(item,dt)
    if not item.key or not api or not api.texture_set or not api.texture_set_release or not native or not native.call then item.key=nil;return end
    if not item.drawn then
        item.age=item.age+dt
        if item.age>.30 and item.tries>0 and not item.loaded then release();item.key=nil;return end
    end
    if not item.loaded then
        item.wait=item.wait-dt
        if item.wait>0 then return end
        item.wait=.025;item.tries=item.tries+1
        local ok,ready=pcall(api.texture_set,item.key)
        if ok and ready~=nil then heldKey=item.key end
        if not ok or ready==nil or item.tries>15 then release();item.key=nil;return end
        if not ready then return end
        item.loaded=true
    end
    if not item.w then return end
    local ok,_,err=pcall(native.call,"GRAPHICS::_DRAW_SPRITE_WITH_UV",signature,item.key,item.key,
        .5,item.cy,item.w,item.h,0,255,255,255,math.floor(255*math.min(1,remaining/.14)),0,0,1,1)
    if not ok or err then release();item.key=nil;item.loaded=false;return end
    item.drawn=true
end
vise.on_tick(function(dt)
    if not current then return end
    remaining=remaining-dt
    if remaining<=0 or phoneUp or last==3 or broken then clear();return end
    picture(current,dt)
end)
local atlasFont,delay,attempts=nil,1,0
local function prepare()
    local atlas=api.game_atlas()
    if not atlas or not atlas.fonts or #atlas.fonts==0 then return end
    local best,score=nil,-1
    for _,f in ipairs(atlas.fonts) do
        local rank=(f.face=="condensed" and 3 or f.face=="bold" and 2 or 1)*1000-math.abs(f.size-48)
        if rank>score then best,score=f,rank end
    end
    local g,map=best.glyphs,{}
    for i=1,#g,7 do
        local x,y,w,h=g[i+1],g[i+2],g[i+3],g[i+4]
        map[g[i]]={w,h,g[i+5],g[i+6],x/atlas.width,y/atlas.height,(x+w)/atlas.width,(y+h)/atlas.height}
    end
    if not map[65] then return end
    atlasFont={map=map,cap=best.cap or best.size*.7,top=best.cap_top or best.pad or 0}
    local sample="THE CHAMBER 106.6"
    local advance=0
    for i=1,#sample do
        local glyph=map[sample:byte(i)]
        if not glyph then advance=0;break end
        advance=advance+glyph[4]
    end
    if advance>0 then atlasFont.aspect=215*atlasFont.cap/(23*advance) end
    if current then current.width=nil end
    vise.log("[QuickRadio] Local game font ready: "..tostring(best.face))
end
if api and api.game_atlas and ui.draw_game_atlas then
    vise.on_tick(function(dt)
        if atlasFont or attempts>=30 then return end
        delay=delay-dt
        if delay>0 then return end
        delay=2;attempts=attempts+1
        local ok,err=pcall(prepare)
        if not ok then attempts=30;vise.log("[QuickRadio] Font fallback "..tostring(err)) end
    end)
end
local function shapes(text,cx,cy,height,limit,stretch)
    local f=atlasFont
    if not f or #text>256 then return end
    local seq,width={},0
    local i=1
    while i<=#text do
        local code=text:byte(i)
        i=i+1
        if code>=128 then
            if code<194 or code>244 then return end
            local n=code<224 and 1 or code<240 and 2 or 3
            code=code%(2^(6-n))
            for j=1,n do
                local b=text:byte(i)
                if not b or b<128 or b>191 then return end
                code=code*64+b-128
                i=i+1
            end
        end
        local g=f.map[code]
        if not g then return end
        seq[#seq+1]=g
        width=width+g[4]
    end
    if width<=0 then return end
    local aspect=(f.aspect or 1)*(stretch or 1)
    local scale=math.min(height/f.cap,limit/(width*aspect))
    local sx=scale*aspect
    local x,y=cx-width*sx/2,cy-(f.top+f.cap/2)*scale
    local out={}
    for _,g in ipairs(seq) do
        if g~=f.map[32] and g~=f.map[160] then
            out[#out+1]={x+g[3]*sx,y,g[1]*sx,g[2]*scale,g[5],g[6],g[7],g[8]}
        end
        x=x+g[4]*sx
    end
    return out
end
local function paint(run,dx,dy,c,a)
    for _,p in ipairs(run) do
        if not ui.draw_game_atlas(p[1]+dx,p[2]+dy,p[3],p[4],p[5],p[6],p[7],p[8],c,c,c,a) then return false end
    end
    return true
end
local function layout(item,w,h)
    local s=math.min(h/1080,w/1440)
    local size=2*math.floor(54*s+.5)
    item.w=size/w;item.h=size/h;item.cy=90*s/h
    item.width=w;item.height=h;item.logo=item.drawn;item.lines={}
    local limit=math.min(w*.9,920*s)
    local function add(text,y,px)
        if text=="" then return end
        local cy=(y-(item.drawn and 0 or 114))*s
        local ok,run=pcall(shapes,string.upper(text),w/2,cy,px*s,limit,px==18 and 19/18 or 1)
        local size=math.max(10,math.floor(px*s*1.4+.5))
        local tw,th=0,0
        if ui.measure_text_px and ui.draw_text_px then
            tw,th=ui.measure_text_px(text,size,2)
            if tw>limit then
                size=math.max(8,math.floor(size*limit/tw))
                tw,th=ui.measure_text_px(text,size,2)
            end
        end
        if tw<=0 or th<=0 then
            size=nil
            tw,th=ui.measure_text(text,0)
        end
        table.insert(item.lines,{text,math.floor((w-tw)/2+.5),math.floor(cy-th/2+.5),size,ok and run or nil})
    end
    add(item.name,219,23);add(item.song,254,18);add(item.artist,item.song=="" and 254 or 282,18)
    item.stroke=math.max(1,math.floor(1.6*s+.5))
end
local logged={}
local function note(mode)
    if logged[mode] then return end
    logged[mode]=true
    vise.log("[QuickRadio] Text rendering: "..mode)
end
local function label(x,y,text,c,a,size)
    if size and ui.draw_text_px(x,y,text,size,c,c,c,a,2,0) then return end
    ui.draw_text(x,y,text,c,c,c,a,0)
end
local function draw()
    local item=current
    if not item or remaining<=0 or last==3 then return end
    local w,h=ui.viewport_size()
    if not w or not h or w<64 or h<64 then return end
    if item.width~=w or item.height~=h or item.logo~=item.drawn then layout(item,w,h) end
    cachedW,cachedH,cachedY=item.w,item.h,item.cy
    -- Wait for the native sprite submission before exposing any text.
    if item.key and not item.drawn then return end
    local a=math.min(1,remaining/.14)
    if item.drawn and ui.draw_rect_outline then
        local edge=math.max(1,math.floor(4*h/1080+.5))
        local size=item.w*w
        ui.draw_rect_outline((w-size-edge)/2,item.cy*h-(size+edge)/2,size+edge,size+edge,1,1,1,a,0,edge)
    end
    local d=item.stroke
    for _,line in ipairs(item.lines) do
        local run=line[5]
        if run and paint(run,-d,0,0,a) then
            note("game atlas")
            paint(run,d,0,0,a)
            paint(run,0,d,0,a)
            paint(run,0,-d,0,a)
            -- Cover diagonal corners of the two-pixel outline before the fill.
            local q=d*.7071
            paint(run,-q,-q,0,a)
            paint(run,q,-q,0,a)
            paint(run,-q,q,0,a)
            paint(run,q,q,0,a)
            paint(run,0,0,1,a)
        else
            note(run and "atlas unavailable" or "waiting for font or missing glyph")
            local text,x,y,f=line[1],line[2],line[3],line[4]
            label(x-d,y,text,0,a,f)
            label(x+d,y,text,0,a,f)
            label(x,y-d,text,0,a,f)
            label(x,y+d,text,0,a,f)
            label(x,y,text,1,a,f)
        end
    end
end
local reported=false
ui.on_hud(function()
    if not current then return end
    local ok,err=pcall(draw)
    if not ok and not reported then reported=true;vise.log("[QuickRadio] HUD error "..tostring(err)) end
end)

