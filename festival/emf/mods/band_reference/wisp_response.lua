-- Festival uses only stock aerial impact effects. All ground confetti stays
-- at Mei-Yin's checked barrel. This module only runs on the server.
local M={}
local palette={
    blue='c6d8b8cc-5913-4e1e-a2fa-5b4c0a7ba724',
    violet='f0df798e-82c2-44e6-83a6-29072d1e380a',
    gold='4837f3b2-f439-4302-83cd-7ab287a9d241',
    green='b4da6c07-23a6-4edc-a27e-e2de7afec1c3',
    red='0324eec6-708b-4887-8ed2-7f49168b4e96',
}
local tones={'violet','blue','gold','green','red'}

local function fire(w,s,x,y,z,tone)
    local wx=s.stageX+s.rightX*x-s.rightZ*z
    local wz=s.stageZ+s.rightZ*x+s.rightX*z
    local wy=s.stageY+y
    local air=emf.block_at(w,wx,wy,wz)
    if not air or air.kind~='empty' then return end
    emf.spawn(w,palette[tone],wx,wy,wz,{DoNotSave={}})
end

-- Keep the native impacts but give each phrase its own palette.
local scores={
    [4]={'violet','blue','gold'},[5]={'gold'},[7]={'violet'},
    [9]={'blue','red'},[10]={'red','gold'},[11]={'blue','green'},
    [12]={'violet','gold','green'},[13]={'gold'},
}
local function answer(w,s,beat)
    local side=beat%2==0 and s.mirror or -s.mirror
    local row=scores[s.track] or tones
    local tone=row[1+(beat-1)%#row]
    if s.track==15 then
        -- Gold behind a crown of gold. Keep the centre clear for the ruby.
        local count=beat<=6 and 1 or 2
        if s.lightweight then count=1 end
        for i=1,count do
            local u=count==1 and .5 or (i-1)/(count-1)
            fire(w,s,count==1 and side*9.8 or (u-.5)*20.4,11.85,-2*(s.audienceSign or -1),'gold')
        end
    elseif s.track==16 then
        local c=({'blue','gold','violet','gold','blue'})[beat]
        fire(w,s,0,10.3,-1,c)
        if beat>=4 and not s.lightweight then
            for dir=-1,1,2 do fire(w,s,dir*(beat==4 and 4 or 8),11.6,-2,beat==4 and 'gold' or 'violet') end
        end
    elseif s.track==4 then
        -- Receive the opponent's colour, then meet halfway for the truce.
        local landing=beat==1 and -6.35 or beat==2 and 6.35 or 0
        fire(w,s,landing,beat==3 and 13 or 11.25,-.65,tone)
    elseif s.track==9 then
        fire(w,s,0,10.8,-2,tone)
    elseif s.track==10 then
        -- Keep the eye line clear and answer the two breaths out on the flanks.
        fire(w,s,(beat==2 and -1 or beat==3 and 1 or side)*9.88,11.8,-3*(s.audienceSign or -1),tone)
    elseif s.track==5 or s.track==7 then
        fire(w,s,side*9,10.9,-1,tone)
    else
        fire(w,s,side*(7+beat%3),10.7+beat%3,-2,tone)
    end
end

function M.step(w,s,time)
    local tick=w:tick()
    local hits=s.hits
    local beat=s.nextHit
    -- Advance even when muted or stalled. Never repay skipped accents.
    while hits[beat] and hits[beat]<=s.scorePhase do beat=beat+1 end
    local fresh=beat>s.nextHit and time-hits[beat-1]*s.duration<=.23
    s.nextHit=beat
    local reply=s.answerTick
    if reply and tick>=reply then s.answerTick=nil end
    if s.muted or not s.stageX or not s.points[1] or not s.points[2] then return end
    if s.track==10 and s.scorePhase>=.256 and s.scorePhase<.388 then return end
    if tick<(s.nextFire or 0) then return end
    if s.track==6 or s.track==8 or s.track==14 or s.track<4 then return end
    if s.track==13 and (s.scorePhase<.58 or s.scorePhase>.87) then return end
    if s.track==15 and (s.scorePhase<.22 or (s.scorePhase>.57 and s.scorePhase<.71)
        or s.scorePhase>=.84) then return end
    local last=beat-1==#hits
    if fresh and (not s.lightweight or beat%2==0 or last or s.track==4) then
        answer(w,s,beat-1)
    elseif reply and tick>=reply and tick-reply<14 and s.track>=8 and s.track<14 then
        fire(w,s,-7.8,12,-1,'gold')
    else
        return
    end
    -- Reserve the final downbeat for gold, including on the light setting.
    s.nextFire=tick+(s.track==15 and 42 or s.lightweight and 115 or 125)
end
return M
