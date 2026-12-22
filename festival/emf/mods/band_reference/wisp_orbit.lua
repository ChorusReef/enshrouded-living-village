-- The server owns the unsaved lights. The local client places their emitters each frame.
local M={}
local duet=require('wisp_duet')
local portal=require('wisp_portal')
local galaxy=require('wisp_galaxy')
local refrain=require('wisp_refrain')
local story=require('wisp_story')
local response=require('wisp_response')
local accents=require('wisp_accents')
local palette=require('wisp_palette')
local borrowed=require('wisp_borrowed')
local swarm=require('wisp_swarm')
local fixed=4294967296
local limit=100
local function owned(w,s,p)
    local link=w:get('DespawnLink',p.id)
    local life=w:get('LifeTime',p.id)
    return link and link.parentEntityId==s.chester and life and life.lifeTime==p.life
end
local function ring(s,i,seconds,count)
    local inner=i%2==0
    local slots=math.max(1,math.ceil(((count or s.target)-(inner and 1 or 0))/2))
    local angle=(math.floor((i-1)/2)+(inner and .5 or 0))*2*math.pi/slots + seconds*(inner and -.65 or .48)
    local radius=(inner and 3.1 or 5.35)*(1+.05*math.sin(seconds*.6))
    local spiral=s.spiral or 0
    local arm=math.floor((i-1)/2)/slots
    local pinch=1+spiral*(arm-.58)
    angle=angle+spiral*arm*2.1
    -- A pair trades sides while the rest of the arm keeps turning.
    if s.crossings then
        local beat=s.beat or 0
        local pair=math.floor(beat)%slots
        if math.floor((i-1)/2)==pair then
            -- Resolve an unfinished crossing before the new duet takes over.
            local out=math.min(1,(1-s.scorePhase)*s.duration/2)
            pinch=pinch*(1-1.85*math.sin(math.pi*(beat%1))^2*out*out*(3-2*out))
        end
    end
    local depth=math.sin(angle)*radius*pinch
    return s.cx+.83*depth, s.cy+5.35+(inner and .65 or 0)+.53*depth+spiral*(arm-.5)*2.3+(s.lift or 0),
           s.cz+math.cos(angle)*radius*pinch
end
local function position(s,i,seconds)
    if s.curtain then return story.bow(s,i) end
    if s.refrain then
        local x,y,z=refrain.position(s,i)
        if s.track~=4 or s.scorePhase<=.85 then return x,y,z end
        -- The duet assigns actual ring slots on entry.
        local t=(s.scorePhase-.85)/.15
        t=t*t*(3-2*t)
        local a,b,c=ring(s,i,seconds)
        return x+(a-x)*t,y+(b-y)*t,z+(c-z)*t
    end
    local x,y,z=ring(s,i,seconds)
    if s.duetCast then return duet.position(s,i,seconds,x,y,z) end
    if s.portalCast then
        if s.galaxy then x,y,z=galaxy.position(s,i,s.galaxyAge)
        else x,y,z=portal.position(s,i,seconds,x,y,z) end
        -- The galaxy resolves into a three-lobed knot, then a starflower.
        -- The musical clock carries this passage even if Chester is busy.
        if s.track==7 and s.portalProgress>.26 and s.portalProgress<.80 then
            local p=s.portalProgress
            local u=math.min(1,(p-.26)/.125,(.80-p)/.12)
            u=u*u*(3-2*u)
            local ax,ay,az=borrowed.figure(4,i,s.target,(p-.39)*15)
            if p>.475 then
                local v=math.min(1,(p-.475)/.13)
                v=v*v*(3-2*v)
                local bx,by,bz=borrowed.figure(0,i,s.target,(p-.60)*16)
                ax,ay,az=ax+(bx-ax)*v,ay+(by-ay)*v,az+(bz-az)*v
            end
            x=x+(s.stageX+s.rightX*ax-s.rightZ*az-x)*u
            y=y+(s.stageY+ay-y)*u
            z=z+(s.stageZ+s.rightZ*ax+s.rightX*az-z)*u
        end
        if s.track==7 and s.portalProgress>.80 then
            -- Track 08 adds twelve lights. Land the original 36 in their actual new slots.
            local u=(s.portalProgress-.80)/.20
            u=u*u*(3-2*u)
            local bx,by,bz=ring(s,i,seconds,s.lightweight and 36 or 48)
            return x+(bx-x)*u,y+(by-y)*u,z+(bz-z)*u
        end
        return x,y,z
    end
    if s.entry and s.entry[i] then
        local p=s.entry[i]
        local u=math.min(1,s.entrySeconds/3.5)
        u=u*u*(3-2*u)
        x,y,z=p[1]+(x-p[1])*u,p[2]+(y-p[2])*u,p[3]+(z-p[3])*u
    end
    return x,y,z
end
function M.stop(w,s)
    if not s or s.session~=emf.session() or s.stopped then return end
    s.stopped=true
    for _,p in pairs(s.points) do if owned(w,s,p) then emf.destroy(w,p.id) end end
    s.points={}
end
function M.start(w,chester)
    local x,y,z=w:position(chester)
    if not x then return end
    local variant=math.floor(w:tick()/60)%24
    return {chester=chester,cx=x,cy=y,cz=z,start=w:tick(),points={},target=12,session=emf.session(),
        variant=variant,mirror=variant%2==0 and 1 or -1}
end
function M.stage(s,x,y,z,meiX,meiZ,meiY,orientation)
    if not s or not x then return end
    -- The line from the conductor row to the chair points toward the audience.
    local dx,dz=x-(s.cx+meiX)/2,z-(s.cz+meiZ)/2
    -- The chair also anchors the two spectator arcs. Conductors may
    -- have landed on opposite rows when a mark was obstructed.
    if orientation then
        local q=orientation
        local fx,fz=2*(q.w*q.y-q.x*q.z),1-2*(q.y*q.y+q.z*q.z)
        if fx*fx+fz*fz>.25 then dx,dz=fx,fz end
    end
    local d=math.sqrt(dx*dx+dz*dz)
    if d<.05 then return end
    local rightX,rightZ=-dz/d,dx/d
    if rightX*(s.cx-meiX)+rightZ*(s.cz-meiZ)<0 then rightX,rightZ=-rightX,-rightZ end
    s.stageX,s.stageY,s.stageZ,s.rightX,s.rightZ=x,y,z,rightX,rightZ
    -- The lateral axis follows Chester, who may be on either side. A flight
    -- toward the audience must still follow the chair's forward vector.
    s.audienceSign=(-rightZ*dx+rightX*dz)<0 and -1 or 1
    s.chesterHand=story.mark(s,s.cx,s.cy,s.cz,1)
    s.meiHand=story.mark(s,meiX,meiY,meiZ,-1)
end
function M.count(w,s,n)
    if not s or s.stopped or s.curtain or s.session~=emf.session() or not n or n%1~=0 or n<0 or n>limit then return false end
    for i,p in pairs(s.points) do
        if i>n then
            if owned(w,s,p) then emf.destroy(w,p.id) end
            s.points[i]=nil
        end
    end
    s.target,s.reported=n,nil
    return true
end
function M.summon(s,chester)
    if not s or s.stopped or s.session~=emf.session() or s.chester~=chester then return end
    if s.refrain then s.callTick=s.scoreTick end
    if not s.portalCast or s.galaxy then return end
    if (s.track==7 and s.portalProgress>=.30) or (s.portalCue and s.portalElapsed-s.portalCue<10.3) then return end
    s.portalCue=s.portalElapsed
end
function M.victory(s,mei)
    if not s or s.stopped or s.session~=emf.session() or s.mei~=mei or not s.refrain then return end
    if s.replyTick and s.scoreTick-s.replyTick<180 then return end
    s.replyTick=s.scoreTick
    if s.fireworkOwner and not s.muted then s.answerTick=s.scoreTick+32 end
end
function M.curtain(w,s)
    if not s or s.session~=emf.session() or s.stopped or s.curtain or
        s.track~=15 or not s.refrain or not s.fireworkOwner or s.target<35 then return false end
    s.curtain=story.curtain(s,position,(w:tick()-s.start)/60)
    s.curtainAge=0
    s.nextSweep=0
    for i,p in ipairs(s.curtain) do
        s.plan[i]=palette.limb(p.rank,p.count) and palette.white or palette.pink
    end
    s.paint=1
    s.answerTick=nil
    return true
end
function M.score(w,s,act,progress,elapsed,track,duration)
    if not s or s.stopped or s.curtain or s.session~=emf.session() or not accents[track] then return end
    progress=math.max(0,math.min(1,progress))
    local count=12+6*(track-1)
    if act==2 then count=track<8 and 36 or track<13 and 48 or 60
    elseif act==3 then count=s.climax or 60 end
    -- Borrow the finale budget for the wing tips, talons and tail curl.
    if track==10 then count=60 end
    if s.lightweight then count=math.min(count,36) end
    local tick=w:tick()
    if s.track~=track then
        local previous
        if track==16 then
            -- Keep the last lantern aloft and blend it into the solo.
            if s.track and s.points[1] then previous={{position(s,1,(tick-s.start)/60)}} end
            M.count(w,s,1)
            borrowed.borrow(s)
        elseif s.track and (track>=8 or count~=s.target) then
            previous={}
            for i=1,math.min(count,s.target) do
                previous[i]={position(s,i,(tick-s.start)/60)}
            end
        end
        s.duetCast,s.refrain,s.entry=nil,nil,previous
        s.entryDelay=elapsed
        s.answerTick,s.callTick,s.replyTick=nil,nil,nil
        s.nextHit,s.hits,s.duration=1,accents[track].hits,duration or accents[track].ms/1000
        if s.track==6 and track==7 and s.portalCast then
            -- A cue can arrive several ticks after playback began. The old
            -- spiral ran during that interval, so only advance it once.
            s.portalOffset=s.portalElapsed+(tick-s.portalTick)/60-elapsed
        else
            s.portalCast,s.portalCue,s.galaxy,s.portalOffset=nil,nil,nil,-elapsed
        end
        s.inherit=track==15 and s.track==14 and s.target==1
        s.afterStars=track==14 and s.track==16
        s.track=track
        s.plan=palette.plan(track,count)
        if s.inherit then s.plan[1]=palette.pink end
        if track==16 then
            s.returnPalette=nil
            for i=1,10 do s.plan[i]=palette.answers(i) end
        elseif s.afterStars and previous and previous[1] then
            for i=2,count do previous[i]=previous[1] end
        end
        s.paint=1
        -- Renew the two soloists during the lanterns, before their close-up.
        if track==13 then
            for i=1,2 do
                local p=s.points[i]
                if p and p.renew<tick+60*100 then p.renew=math.min(p.renew,tick+60*(4+2*i)) end
            end
        end
        if s.stageX and (track<=4 or track>=8) then
            s.refrain=true
            refrain.begin(s,count,previous,s.hits,s.duration)
        end
    end
    s.scoreTick,s.scorePhase,s.scoreSeconds=tick,progress,elapsed
    -- Start the crossfade at the *observed* pose. A delayed server message
    -- must not instantly skip the first half second of a long flight.
    s.entrySeconds=math.max(0,elapsed-s.entryDelay)
    if s.entrySeconds>=3.85 then s.entry=nil end
    local lag=s.entryDelay*math.max(0,1-s.entrySeconds/3.85)^2
    local movement=math.max(0,progress-lag/s.duration)
    s.callAge=s.callTick and (tick-s.callTick)/60
    s.replyAge=s.replyTick and (tick-s.replyTick)/60
    if s.refrain and track==1 then
        count=swarm.count(elapsed)
    elseif s.refrain and track==16 then
        count=borrowed.count(s,elapsed)
        if elapsed>=31 and not s.returnPalette then
            -- Only one light survives the blackout. The new shapes can
            -- choose fresh colours for free when their emitters are born.
            s.plan=palette.plan(track,s.capacity)
            s.returnPalette=true
        end
        if elapsed>=48 and s.returnPalette==true then
            for i=1,10 do s.plan[i]=palette.answers(i) end
            s.paint=1
            s.returnPalette='home'
        end
    elseif s.refrain and track>=14 then
        count=refrain.population(track,progress,count)
        if s.afterStars then count=math.min(count,1+math.floor(elapsed*18)) end
        if track==15 then
            if s.inherit and count>1 and s.plan[1]==palette.pink then
                -- Let the last visitor change to ruby only as the rays open.
                s.plan[1]=s.plan[2]
                s.paint=1
            end
            for i=s.target+1,count do s.birth[i]=elapsed end
        end
    end
    if s.target~=count then M.count(w,s,count) end
    local handoff=act==2 and track==5 and s.stageX~=nil
    local uprising=act==2 and (track==6 or track==7) and s.stageX~=nil
    s.crossings=act>=2 and not handoff and not uprising
    s.beat=(elapsed-lag)/6
    s.lift=act==3 and 3*(math.max(0,progress-.90)/.10)^2 or 0
    if act==1 then s.spiral=0
    elseif act==2 then s.spiral=(track%2==0 and 1 or -1)*math.sin(movement*math.pi)
    else s.spiral=math.cos(progress*math.pi) end
    if handoff then
        s.duetProgress=movement
        if not s.duetCast then s.duetCast=duet.cast(s,ring,(w:tick()-s.start)/60) end
    elseif uprising then
        s.portalElapsed,s.portalProgress,s.portalTick=s.portalOffset+elapsed,progress,w:tick()
        local seconds=(w:tick()-s.start)/60
        if not s.portalCast then s.portalCast=portal.cast(s,ring,seconds) end
        local age=s.portalCue and s.portalElapsed-s.portalCue
        if not s.galaxy and age and age>=5.25 and age<6.25 and
            ((track==6 and progress>=.5) or (track==7 and progress<.50)) then
            s.galaxy=galaxy.open(s,position,seconds)
            s.galaxyStart=s.portalElapsed
            s.galaxyRate=1
            if track==7 and progress>0 then
                local remaining=elapsed*(.80/progress-1)
                s.galaxyRate=math.max(1,15.5/remaining)
            end
        end
        if s.galaxy then s.galaxyAge=(s.portalElapsed-s.galaxyStart)*s.galaxyRate end
    end
    if s.fireworkOwner then response.step(w,s,elapsed) end
end
-- Replace an emitter at its current point only when its colour changes.
-- Keep the old one on failure. Never touch a recycled ID or write to a
-- shared effect. Check the owner, lifetime and session before retiring it.
local function emit(w,s,i,tick,p,kind)
    if p and not owned(w,s,p) then return end
    local x,y,z=position(s,i,(tick-s.start)/60)
    local life=120000000000+tick%1000000*16+i
    local id=emf.spawn(w,kind,x,y,z,{DoNotSave={},LifeTime={lifeTime=life,enforceDestroy=true},
        DespawnLink={parentEntityId=s.chester,despawnOnDeath=true}})
    if not id or id==0 then
        if kind~=palette.white and kind~=palette.pink and not s.classic then
            s.classic=true
            emf.log('Festival colour unavailable. Check the Festival Wisp Lights content patch.')
        end
        return
    end
    if p and p.id~=id then emf.destroy(w,p.id) end
    s.points[i]={id=id,kind=kind,life=life,renew=tick+6300+i*6}
end
local function desired(s,i)
    return not s.classic and s.plan and s.plan[i] or palette.original(i)
end
local function paint(w,s,tick,budget)
    while budget>0 and s.paint and s.paint<=s.target do
        local i=s.paint
        local p=s.points[i]
        local kind=desired(s,i)
        if p and p.kind~=kind then
            budget=budget-1
            emit(w,s,i,tick,p,kind)
        end
        s.paint=i+1
    end
end
function M.step(w,s)
    if not s or s.stopped or s.session~=emf.session() then return end
    if w:is_server() then
        local tick=w:tick()
        local ticks=tick-s.start
        -- Finish the colour change on the way into the pose. From the
        -- first nod onward the figures can only lose lights.
        if s.curtain then
            if s.curtainAge<1.76 and tick>=s.nextSweep then
                -- Up to 42 changes, including the ruby. Leave time for
                -- late cue delivery without increasing the two-light cap.
                s.nextSweep=tick+(s.target==60 and 4 or 5)
                paint(w,s,tick,2)
            end
            if s.curtainAge>=4.8 then
                for i,p in pairs(s.points) do
                    local member=s.curtain[i]
                    if member.rank>0 and s.curtainAge>=4.80+.14*math.abs(member.lane)+.23*member.rank/member.count then
                        if owned(w,s,p) then emf.destroy(w,p.id) end
                        s.points[i]=nil
                    end
                end
            end
            return
        end
        if tick<(s.nextSweep or 0) then return end
        s.nextSweep=tick+6
        s.audit=((s.audit or -1)+1)%20
        local count=math.min(s.target,2+2*math.floor(ticks/35))
        local added=0
        for i=1,count do
            local p=s.points[i]
            -- Stagger renewals. A finite native lifetime also covers a hot reload.
            if p and (tick>=p.renew or s.audit==i%20 and not owned(w,s,p)) then
                if owned(w,s,p) then emf.destroy(w,p.id) end
                p=nil; s.points[i]=nil
            end
            if not p and added<2 then
                emit(w,s,i,tick,nil,desired(s,i))
                added=added+1
            end
        end
        paint(w,s,tick,2-added)
    else
        s.clientStart=s.clientStart or w:tick()
        local seconds=(w:tick()-s.clientStart)/60
        local visible=0
        for i,p in pairs(s.points) do
            local tag=w:template('LocaTagComponent',p.id)
            if tag and tag.locaTag==p.kind then
                local current=w:get('CurrentTransform',p.id)
                local render=w:get('RenderTransform',p.id)
                if current and render then
                    local x,y,z=position(s,i,seconds)
                    x,y,z=math.floor(x*fixed),math.floor(y*fixed),math.floor(z*fixed)
                    local pos=current.transform.position
                    pos.x,pos.y,pos.z=x,y,z
                    pos=render.transform.position
                    pos.x,pos.y,pos.z=x,y,z
                    visible=visible+1
                end
            end
        end
        if visible==s.target and not s.reported then
            s.reported=true
            if not s.refrain or s.track<14 or visible==1 or visible==s.capacity then
                emf.log(('Wisp orbit: %d tagged lights on client'):format(visible))
            end
        end
    end
end
return M
