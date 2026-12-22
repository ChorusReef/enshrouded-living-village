-- The staff controller owns the Festival and the residents' temporary marks.
-- The show borrows two conductor poses and owns only unsaved effects.
local parameter = 1563163402
local conductorGraph = '037c04d6-6ef8-4e97-95b9-64e05e236a41'
local names = {[1640210983]='Chester', [2797365275]='Mei-Yin'}
local waveCue={'Wave',3320083552,200}
local acts={}
local orbit=require('wisp_orbit')
local victory={'Victory',171397808,190}
local portal={'Altar summon',1015561533,360}
local chargeDance={'Dance',3410863410,4*145}
local tending={'Inspect',1078976409,430}
local rotations={mei={tending,tending,tending,victory},chester={portal,chargeDance}}
local lightTemplates={'037c04d6-6ef8-4e97-95b9-64e05e236a42','037c04d6-6ef8-4e97-95b9-64e05e236a43'}
local barrelTemplate='037c04d6-6ef8-4e97-95b9-64e05e236a44'
local confetti={'7ed17d56-012f-43d9-a3fb-e2b2954e8b98','08e632cc-60cc-42d3-8c4d-c06f66300f77'}
local station
local loops={[210448717]=1821787560,[3865858997]=46040911,[1551167056]=457303476,[3159593666]=1292116090}
local function bandPlaying(w,s)
    for id,part in pairs(s.band) do
        local res=w:template('ActiveNpcState',id)
        local input=w:get('ClientAnimationGraphInput',id)
        if res and loops[res.npcId]==part and input and input.animationStateId==part then return true end
    end
    return false
end
local function stationOwned(w,s)
    local link=w:get('DespawnLink',s.barrel)
    local life=w:get('LifeTime',s.barrel)
    return link and link.parentEntityId==s.mei and life and life.lifeTime==s.lifetime
end
-- EMF API v25 drops the offer on destroy. An explicit removal in the
-- same tick queues three component edits against a retired entity.
local function closeStation(w,s)
    if s.orbit then orbit.stop(w,s.orbit) end
    for _,a in pairs(acts) do if a.station==s then a.stop=true end end
    if stationOwned(w,s) then emf.destroy(w,s.barrel) end
    emf.log(('Confetti station released, pulses=%d max attendant drift=%.2fm'):format(s.count,s.drift))
    station=nil
end
local function stationPulse(w,s)
    if not stationOwned(w,s) then return end
    s.next=w:tick()+1800
    if s.fireworkOwner and (s.track==14 or (s.track==15 and (s.bow or w:tick()-s.actStart<360))) then return end
    -- The barrel mark is on the floor. The stock confetti template includes a visible base.
    local floor=emf.block_at(w,s.x,s.y-.25,s.z)
    local above=emf.block_at(w,s.x,s.y+.15,s.z)
    if not floor or floor.kind~='building' or not above or above.kind~='empty' then return end
    local id=emf.spawn(w,confetti[1+s.count%2],s.x,s.y,s.z,{DoNotSave={}})
    if id and id~=0 then
        s.count=s.count+1
    end
end
local function removeLights(w,a)
    for _,fx in ipairs(a.lights or {}) do
        local link=w:get('DespawnLink',fx.id)
        local life=w:get('LifeTime',fx.id)
        if link and link.parentEntityId==a.id and life and life.lifeTime==fx.lifetime then
            emf.destroy(w,fx.id)
        end
    end
    a.lights=nil
end
-- Only the two temporary altar effects belong to this gesture.
local function dimAltar(w,a)
    local s=a.station
    if not s or not s.fireworkOwner or not s.actStart then return false end
    local phase=(w:tick()-s.actStart)/s.actDuration
    return (s.track==14 and phase>=.42) or (s.track==15 and (phase<.136 or s.bow))
end
local function startLights(w,a)
    if dimAltar(w,a) then return true end
    a.lights={}
    for _,tag in ipairs(lightTemplates) do
        local lifetime=20000000000+w:tick()*2%1000000+#a.lights
        local id=emf.spawn(w,tag,a.x,a.y,a.z,{DespawnLink={parentEntityId=a.id,despawnOnDeath=true},LifeTime={lifeTime=lifetime},DoNotSave={}})
        if not id or id==0 then return false end
        table.insert(a.lights,{id=id,lifetime=lifetime})
    end
    return true
end
-- A held performer can still turn toward a passerby. These are the stock
-- town graph's Idle, Walk and four Turn states. Other native actions win.
local locomotion={[345030359]=true,[445496251]=true,[114169667]=true,[2941037378]=true,
    [3357310259]=true,[277031353]=true}
local function identity(w,id,npc)
    npc = npc or w:template('ActiveNpcState',id)
    if not npc or not names[npc.npcId] then return end
    local graph = w:template('AnimationGraphResourceComponent2',id)
    return npc and graph and graph.animationGraph == conductorGraph and names[npc.npcId]
end
local function musicianChair(w,id)
    local tag=w:template('LocaTagComponent',id)
    local placed=w:get('UsedItem',id)
    return (placed and placed.itemId==0x9474e24d) or
        (tag and tag.locaTag=='037c04d6-6ef8-4e97-95b9-64e05e236a04')
end
-- The cue may outlive a removed chair, a recycled actor ID or a new placement.
-- Revalidate just the three principals on each settings poll, never the crowd.
local function stagePresent(w,s)
    if not musicianChair(w,s.festivalChair) or identity(w,s.mei)~='Mei-Yin'
        or identity(w,s.chester)~='Chester' then return false end
    local x,y,z=w:position(s.festivalChair)
    return x and (x-s.lead.x)^2+(y-s.lead.y)^2+(z-s.lead.z)^2<=1
end
local function clearMark(w,p)
    local floor=emf.block_at(w,p.x,p.y-.25,p.z)
    if not floor or floor.kind~='building' then return false end
    for _,h in ipairs({.45,1.6}) do
        local b=emf.block_at(w,p.x,p.y+h,p.z)
        if not b or b.kind~='empty' then return false end
    end
    return true
end
local function newBarrel(w,s,p)
    return emf.spawn(w,barrelTemplate,p.x,p.y,p.z,{DoNotSave={},LifeTime={lifeTime=s.lifetime},
        DespawnLink={parentEntityId=s.mei,despawnOnDeath=true}})
end
local function spacing(w,mode)
    local s=station
    if not s or s.session~=emf.session() or s.bow or not stationOwned(w,s) then return false end
    if not stagePresent(w,s) then return false end
    for _,id in ipairs({s.chester,s.mei}) do
        local x,y,z=w:position(id)
        if not x or (x-s.lead.x)^2+(y-s.lead.y)^2+(z-s.lead.z)^2>36 or emf.villager_moving(w,id) then return false end
    end
    if mode~='original' and mode~='compact' then return false end
    if mode==s.mode then return true end
    -- Match the controller's audience axis, even on a fallback row in
    -- front of the chair. EMF measures yaw from +Z towards +X.
    local ct=w:get('CurrentTransform',s.festivalChair)
    local q=ct and ct.transform and ct.transform.orientation
    if not q then return false end
    local fx,fz=2*(q.w*q.y-q.x*q.z),1-2*(q.y*q.y+q.z*q.z)
    if not (fx*fx+fz*fz>.25) then return false end
    local facing={yaw=math.deg(math.atan(fx,fz))}
    local positions={}
    for key,mark in pairs(s.original) do
        -- Contract the rear row toward Valory. Barrel and attendant stay together.
        local ratio=mode=='compact' and .58 or 1
        positions[key]={x=s.lead.x+(mark.x-s.lead.x)*ratio,y=mark.y,z=s.lead.z+(mark.z-s.lead.z)*ratio}
    end
    local mei,chester=positions.mei,positions.chester
    local barrel={x=mei.x+s.offset.x,y=mei.y,z=mei.z+s.offset.z}
    if not (clearMark(w,mei) and clearMark(w,chester) and clearMark(w,barrel)) then
        emf.log('Conductor spacing needs clear flooring.'); return false
    end
    local replacement=newBarrel(w,s,barrel)
    if not replacement or replacement==0 then return false end
    if not emf.teleport(w,s.chester,chester.x,chester.y,chester.z,facing) then emf.destroy(w,replacement); return false end
    if not emf.teleport(w,s.mei,mei.x,mei.y,mei.z,facing) then
        emf.teleport(w,s.chester,s.chesterMark.x,s.chesterMark.y,s.chesterMark.z,facing)
        emf.destroy(w,replacement); return false
    end
    emf.destroy(w,s.barrel)
    s.barrel,s.x,s.y,s.z=replacement,barrel.x,barrel.y,barrel.z
    s.mode,s.offered,s.chesterMark,s.drift=mode,false,chester,0
    if s.orbit then
        s.orbit.cx,s.orbit.cy,s.orbit.cz=chester.x,chester.y,chester.z
        orbit.stage(s.orbit,s.lead.x,s.lead.y,s.lead.z,mei.x,mei.z,mei.y,q)
    end
    emf.log(('Conductor spacing %s, barrel=%d'):format(mode,replacement))
    return true
end

-- Start only when the director has already placed both conductors. No station
-- writes to saved range, home, resident tasks or world data are needed here.
local function startStation(w,mei,chester,chair,home,x,y,z,band)
    if station or emf.villager_moving(w,mei) then return end
    if not clearMark(w,home) or not clearMark(w,{x=x,y=y,z=z}) then return end
    local lx,ly,lz=w:position(chair)
    local cx,cy,cz=w:position(chester)
    if not lx or not cx then return end
    local s={session=emf.session(),festivalChair=chair,mei=mei,chester=chester,
        x=x,y=y,z=z,lifetime=330000000000+w:tick()%1000000,
        band=band,lastMusic=w:tick(),drift=0,count=0,next=w:tick()+60,renew=w:tick()+17400,
        phase={mei=1,chester=1},ready={mei=0,chester=0},offset={x=x-home.x,z=z-home.z},
        lead={x=lx,y=ly,z=lz},mode='original',original={mei=home,chester={x=cx,y=cy,z=cz}}}
    s.chesterMark=s.original.chester
    s.barrel=newBarrel(w,s,s)
    if not s.barrel or s.barrel==0 then return end
    station=s
end
-- Only consume changes observed in this run. A cue saved in the previous
-- session must never restart a festival when the world opens.
local lastCue=emf.setting('festival_cue')
local nextCueCheck=0
local function setBandFrame(w,s)
    if not s.orbit then return end
    local x,y,z=w:position(s.festivalChair)
    local mx,my,mz=w:position(s.mei)
    local cx,cy,cz=w:position(s.chester)
    if x and mx and cx and identity(w,s.chester)=='Chester' and identity(w,s.mei)=='Mei-Yin' then
        local ct=w:get('CurrentTransform',s.festivalChair)
        s.orbit.cx,s.orbit.cy,s.orbit.cz=cx,cy,cz
        orbit.stage(s.orbit,x,y,z,mx,mz,my,ct and ct.transform.orientation)
    end
    s.orbit.mei=s.mei
    s.orbit.fireworkOwner=s.fireworkOwner
    s.orbit.muted=emf.setting('festival_fireworks')==false
    if s.orbit.lightweight==nil then s.orbit.lightweight=emf.setting('festival_lightweight')==true end
end
local function conductFestival(w,msg)
    local session,chair,act,duration,track,suffix=msg:match('^(%d+) (%d+) (%d+) (%d+) (%d+)(.*)$')
    session,chair,act,duration=tonumber(session),tonumber(chair),tonumber(act),tonumber(duration)
    track=tonumber(track)
    if session~=emf.session() or not chair or chair<=0 or chair>=4294967295 or not act or act>3 then return end
    local started=tonumber(suffix:match('^ 2 (%d+)$'))
    if suffix~='' and suffix~=' 2' and not started then return end
    if act==0 then
        local s=station
        if not s or s.session~=session or s.festivalChair~=chair then return end
        -- The only delayed stop is a fresh, explicit natural-end message.
        -- A second plain stop still cancels it immediately.
        local now=w:tick()
        if duration==5600 and track==15 and started and started<=now and now-started<=45
            and s.track==15 and not s.bow and s.fireworkOwner and stationOwned(w,s)
            and orbit.curtain(w,s.orbit) then
            s.bow=started
            s.bowReceived=now
            s.bowWaves={}
            for _,a in pairs(acts) do if a.station==s then a.stop=true end end
            return
        end
        closeStation(w,s)
        return
    end
    if suffix=='' or not track or track<1 or track>16 or duration<1000 or duration>60000 or (station and station.bow) then return end
    if track==16 and duration~=60000 then return end
    -- Version 2 can report the server tick when the band actually started.
    -- Consume only a current cue. In particular, never replay an expired song.
    local now=w:tick()
    if started and (started>now or now-started>=duration*.06) then return end
    -- Reject impossible act/track pairs before calculating a flight path.
    if act~=(track<4 and 1 or track==15 and 3 or 2) then return end
    if not musicianChair(w,chair) then
        emf.log('Conductor cue missed its Musician’s Chair.'); return
    end
    if not station then
        local mei,chester
        local band={}
        for _,id in ipairs(w:entities()) do
            local npc=w:template('ActiveNpcState',id)
            if npc and loops[npc.npcId] then band[id]=loops[npc.npcId]
            elseif npc and names[npc.npcId] then
                local name=identity(w,id,npc)
                if name=='Chester' then chester=id elseif name=='Mei-Yin' then mei=id end
            end
        end
        if not mei or not chester then emf.log('Festival conductor missing from loaded cast.');return end
        local saved=w:get('ActiveNpcStateSaved',mei)
        local cx,cy,cz=w:position(chester)
        local lx,ly,lz=w:position(chair)
        if not saved or not cx or not lx then return end
        -- The controller owns both temporary marks. Never pull Mei-Yin
        -- back to a saved home on a different floor when the score starts.
        local mx,my,mz=w:position(mei)
        if not mx or (mx-lx)^2+(my-ly)^2+(mz-lz)^2>36 or (cx-lx)^2+(cy-ly)^2+(cz-lz)^2>36 then
            emf.log('Festival waiting for conductors at the stage.');return
        end
        local m={x=mx,y=my,z=mz}
        local dx,dz=m.x-cx,m.z-cz
        local d=math.sqrt(dx*dx+dz*dz)
        if d<.1 or d>12 or (cx-lx)^2+(cy-ly)^2+(cz-lz)^2>144 then return end
        local ox,oz=-dz/d*.88,dx/d*.88
        if ox*(lx-m.x)+oz*(lz-m.z)<0 then ox,oz=-ox,-oz end
        if not clearMark(w,{x=m.x+ox,y=m.y,z=m.z+oz}) then ox,oz=-ox,-oz end
        startStation(w,mei,chester,chair,m,m.x+ox,m.y,m.z+oz,band)
    end
    if station and station.festivalChair==chair then
        station.fireworkOwner=suffix~=''
        -- A busy pose slot must not hold the whole orchestra hostage.
        if station.fireworkOwner and not station.orbit and station.chester
            and identity(w,station.chester)=='Chester' then
            station.orbit=orbit.start(w,station.chester)
        end
        setBandFrame(w,station)
        station.phrase={}
        station.act,station.actStart,station.actDuration,station.track=act,started or now,duration*.06,track
        emf.log(('Festival track %d at musician chair %d'):format(track,chair))
    end
    if not station then emf.log('Festival conductors could not take their marks near this chair.') end
end
local components={'ServerAnimationGraphInput','NetworkAnimationGraphInput'}
local function capture(data)
    local empty
    for i=1,#data.animationInputs.idInputs do
        local slot=data.animationInputs.idInputs[i]
        if slot.hash==parameter then empty=i; break end
        if slot.hash==0 and not empty then empty=i end
    end
    if not empty then return end
    local slot=data.animationInputs.idInputs[empty]
    return {index=empty,key=slot.hash,value=slot.value,state=data.animationStateId}
end
local function release(data,old,wave)
    local slot=data.animationInputs.idInputs[old.index]
    if slot and slot.hash==parameter and slot.value==wave then slot.hash,slot.value=old.key,old.value end
    if data.animationStateId==wave then
        data.animationStateId=old.state
        data.retriggerCount=(data.retriggerCount+1)%4294967296
    end
end
local function step(w,a)
    local wave,hold=a.cue[2],a.cue[3]
    if a.session~=emf.session() then return false end
    if w:is_client() then
        if a.inputs and not a.observed then
            local data=w:get('ClientAnimationGraphInput',a.id)
            if data and data.animationStateId==wave then
                a.observed=true
                if a.cue==portal and a.station and a.station==station and not a.stop then
                    orbit.summon(station.orbit,a.id)
                elseif a.cue==victory and a.station and a.station==station and not a.stop then
                    orbit.victory(station.orbit,a.id)
                end
            end
        end
        return true
    end
    if identity(w,a.id)~=a.name then return false end
    local t=w:tick()
    if t<a.ready then return not a.stop end
    local inputs={w:get(components[1],a.id),w:get(components[2],a.id)}
    if not inputs[1] or not inputs[2] then return false end
    if not a.inputs then
        if a.stop or not locomotion[inputs[2].animationStateId] then return false end
        a.inputs={capture(inputs[1]),capture(inputs[2])}
        if not a.inputs[1] or not a.inputs[2] then return false end
        a.start=t
        a.x,a.y,a.z=w:position(a.id)
        if a.cue==portal and not startLights(w,a) then return false end
        if a.cue==portal and a.station and not a.station.orbit then
            a.station.orbit=orbit.start(w,a.id)
            setBandFrame(w,a.station)
        end
    end
    local elapsed=t-a.start
    if a.lights and dimAltar(w,a) then removeLights(w,a) end
    if a.cue==portal and elapsed>0 and elapsed<hold and not a.stop and elapsed>=(a.nextLights or 132) then
        removeLights(w,a)
        if not startLights(w,a) then a.stop=true end
        a.nextLights=elapsed+132
    end
    for i,data in ipairs(inputs) do
        local old=a.inputs[i]
        local slot=data.animationInputs.idInputs[old.index]
        if not slot or (slot.hash~=old.key and slot.hash~=parameter) then a.stop=true end
        if data.animationStateId~=wave and data.animationStateId~=old.state
            and not locomotion[data.animationStateId] then a.stop=true end
    end
    if elapsed<hold and not a.stop then
        for i,data in ipairs(inputs) do
            local old=a.inputs[i]
            local slot=data.animationInputs.idInputs[old.index]
            if slot.value~=wave then old.key,old.value=slot.hash,slot.value end
            if data.animationStateId~=wave then old.state=data.animationStateId end
            slot.hash,slot.value=parameter,wave
            data.animationStateId=wave
            if elapsed==0 then data.retriggerCount=(data.retriggerCount+1)%4294967296 end
        end
        return true
    end
    for i,data in ipairs(inputs) do release(data,a.inputs[i],wave) end
    if a.station==station and station and not a.stop and elapsed>=hold then
        local role=a.role
        station.phase[role]=station.phase[role]%#rotations[role]+1
        station.ready[role]=t+(role=='mei' and 64 or 24)
    end
    return false
end
-- Use only the established conductor graph and release path. Each cue
-- gets one short opportunity. The flight paths continue on a missed gesture.
local phrases={
    [4]={
        chester={{1.75,portal},{10,chargeDance},{21.6,portal}},
        mei={{1,tending},{12.7,victory},{17,tending},{24.7,victory}},
    },
    [14]={
        chester={{.7,portal},{8.4,chargeDance},{25.6,portal}},
        mei={{.7,tending},{9.6,tending},{21.45,victory}},
    },
    [16]={
        chester={{.2,portal},{12.4,chargeDance},{32.9,portal},{49.8,portal}},
        mei={{5.8,tending},{17.2,victory},{37.6,tending},{44.6,victory}},
    },
}
local function phrase(w,s,role)
    local now=w:tick()
    if s.bow then
        local age=now-s.bow
        local start=role=='chester' and 32 or 78
        if s.bowWaves[role] or age<start or age>start+36 then return end
        s.bowWaves[role]=true
        return waveCue
    end
    local seq=s.fireworkOwner and phrases[s.track]
    if seq then
        local age=(now-s.actStart)/60
        for j,item in ipairs(seq[role]) do
            if age<item[1] then return end
            if age<=item[1]+1 and (s.phrase[role] or 0)<j then
                s.phrase[role]=j
                return item[2]
            end
        end
        return
    end
    local cue=rotations[role][s.phase[role]]
    if s.fireworkOwner then
        local elapsed=now-s.actStart
        -- Leave room for the next timed phrase without cutting a pose short.
        if (s.track==3 or s.track==13 or s.track==15) and elapsed+cue[3]+66>s.actDuration then return end
        if s.track==15 and elapsed<245 then return end
    end
    return cue
end
local function nextAct(w,s,role)
    local id=s[role]
    if not id or acts[id] or (not s.bow and w:tick()<s.ready[role]) then return end
    local cue=phrase(w,s,role)
    if not cue then
        if not s.bow then s.ready[role]=w:tick()+6 end
        return
    end
    s.ready[role]=w:tick()+60
    local name=role=='mei' and 'Mei-Yin' or 'Chester'
    if identity(w,id)~=name or emf.villager_moving(w,id) then return end
    local saved=w:get('ActiveNpcStateSaved',id)
    if not saved then return end
    local x,y,z=w:position(id)
    if not x or (x-s.x)^2+(y-s.y)^2+(z-s.z)^2>36 then return end
    local input=w:get('NetworkAnimationGraphInput',id)
    if input and locomotion[input.animationStateId] then
        acts[id]={id=id,name=name,session=s.session,ready=w:tick(),station=s,role=role,cue=cue}
    end
end
emf.on_tick(function(w)
    if station and station.session~=emf.session() then
        station=nil
        acts={}
    end
    if w:is_server() and (w:tick()>=nextCueCheck or w:tick()+30<nextCueCheck) then
        nextCueCheck=w:tick()+15
        if station and not stagePresent(w,station) then closeStation(w,station) end
        local cue=emf.setting('festival_cue')
        if cue~=lastCue then
            lastCue=cue
            if cue=='' and station then closeStation(w,station)
            elseif type(cue)=='string' then conductFestival(w,cue) end
        end
        if station and station.orbit then
            station.orbit.muted=emf.setting('festival_fireworks')==false
            if station.orbit.muted then station.orbit.answerTick=nil end
        end
    end
    if station and station.orbit then
        if w:is_server() and station.bow then
            local age=w:tick()-station.bow
            if age<0 or age>=336 then closeStation(w,station)
            else
                local elapsed=(w:tick()-station.bowReceived)/60
                -- Catch up gradually after a late settings poll.
                station.orbit.curtainAge=age/60-(age/60-elapsed)*math.max(0,1-elapsed/2)^2
            end
        elseif w:is_server() and station.act then
            local ticks=w:tick()-station.actStart
            orbit.score(w,station.orbit,station.act,ticks/station.actDuration,ticks/60,station.track,station.actDuration/60)
        end
        if station then orbit.step(w,station.orbit) end
    end
    if station and w:is_client() and w:tick()>= (station.sampleMusic or 0) then
        station.sampleMusic=w:tick()+30
        if bandPlaying(w,station) then station.heardMusic=true end
    end
    if station and w:is_server() then
        if station.original and not station.offered and stationOwned(w,station) then
            local s=station
            s.offered=emf.offer(w,s.barrel,{verb='Inspect',range=4},function(_,player,entity)
                if player~=emf.local_player() or station~=s or entity~=s.barrel then return end
                local buttons={'Compact spacing','Original spacing'}
                local enabled=emf.setting('festival_fireworks')~=false
                if s.fireworkOwner then buttons[3]=enabled and 'Turn off fireworks' or 'Turn on fireworks' end
                emf.wheel('Festival',buttons,'',function(world,choice)
                    if station~=s or not choice or s.session~=emf.session() or entity~=s.barrel or not stationOwned(world,s) then return end
                    if choice==3 and s.fireworkOwner then
                        emf.set_setting('festival_fireworks',not enabled)
                        if s.orbit then s.orbit.muted=enabled; s.orbit.answerTick=nil end
                    elseif choice==1 or choice==2 then
                        spacing(world,choice==1 and 'compact' or 'original')
                    end
                end)
            end)
        end
        if w:tick()%60==0 then
            local x,y,z=w:position(station.mei)
            if x then station.drift=math.max(station.drift,math.sqrt((x-station.x+station.offset.x)^2+(y-station.y)^2+(z-station.z+station.offset.z)^2)) end
            if station.heardMusic then station.lastMusic=w:tick(); station.heardMusic=false; station.musicConfirmed=true end
        end
        local grace=not station.musicConfirmed and 1500 or 300
        if (not station.bow and (w:tick()-station.lastMusic>grace
              or w:tick()-station.actStart>station.actDuration+300))
            or not stationOwned(w,station) then
            closeStation(w,station)
        else
            if w:tick()>=station.renew then
                local replacement=newBarrel(w,station,station)
                if not replacement or replacement==0 then closeStation(w,station); return end
                emf.destroy(w,station.barrel)
                station.barrel,station.offered,station.renew=replacement,false,w:tick()+17400
            end
            if not station.bow and w:tick()>=station.next then stationPulse(w,station) end
            nextAct(w,station,'mei')
            nextAct(w,station,'chester')
        end
    end
    for id,a in pairs(acts) do
        if not step(w,a) then
            if a.lights and a.session==emf.session() and w:is_server() then removeLights(w,a) end
            acts[id]=nil
        end
    end
end)
