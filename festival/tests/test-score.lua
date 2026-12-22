-- Run from the project root. Exercise the actual cue reader, server and client
-- ticks, rendered gestures, temporary lifetimes and barrel wheel without a save.
local folder='festival/emf/mods/band_reference/'
package.path=folder..'?.lua;'..package.path
local accents=require('wisp_accents')
local lamps=require('wisp_palette')
for _,n in ipairs({36,60}) do
    local plan=lamps.plan(15,n)
    local colours={}
    for i,kind in ipairs(plan) do
        colours[kind]=(colours[kind] or 0)+1
        if i%2==0 then assert(plan[i-1]==kind,'unpaired jewels') end
    end
    local pearls=n==60 and 18 or 8
    local function count(suffix) return colours['037c04d6-6ef8-4e97-95b9-64e05e236a'..suffix] or 0 end
    assert(count(46)==pearls and count(50)==4 and count(55)==2,'pearl band, ruby and sapphires')
    assert(count(52)==n-pearls-6,'only gold on the frame')
    for _,song in ipairs({10,16}) do
        local p=lamps.plan(song,n)
        local eyes,claws=0,0
        for i=1,(song==16 and n/2 or n) do
            if p[i]:sub(-2)=='52' then eyes=eyes+1 end
            if p[i]==lamps.white then claws=claws+1 end
        end
        assert(eyes==2 and (song==16 or claws==4),'wrong dragon landmarks')
    end
end
-- A held silhouette, then the skull leads the body. Test from either
-- audience side. Do not let a rendering-only flourish drift during the hold.
do
    local dragon=require('wisp_dragon')
    for _,n in ipairs({18,30}) do
        for _,sign in ipairs({-1,1}) do
            local f={audienceSign=sign}
            local function sample(i,phase)
                f.scorePhase=phase
                return dragon.position(f,i,math.floor((i-1)/2),i%2==1 and -1 or 1,n)
            end
            for i=1,n*2 do
                local x,y,z=sample(i,.269)
                local a,b,c=sample(i,.311)
                assert(x==a and y==b and z==c,'dragon moved during the hold')
                local j,k,l=sample(i,.387)
                if i==5 or i==6 then
                    assert(sign*(l-z)>1.5,'nose did not turn toward audience')
                elseif i>=9 and i<=26 then
                    assert(x==j and y==k and z==l,'wing led the head')
                end
            end
            -- For each breath, follow the first red light from the throat
            -- to its furthest reach. The second addresses the opposite side.
            for wave,at in ipairs({11.26,16.32}) do
                local topX,topY,topZ=sample(5,at/28.5)
                local lowX,lowY,lowZ=sample(8,at/28.5)
                local a,b,c=sample(31,at/28.5)
                assert(math.abs(a-(topX+lowX)/2)<.12 and math.abs(b-(topY+lowY)/2)<.03
                    and math.abs(c-(topZ+lowZ)/2)<.08,'ember missed the jaw')
                local x,y,z=sample(31,(at+1.21)/28.5)
                local horizontal=math.sqrt((x-a)^2+(z-c)^2)
                local angle=math.deg(math.atan(b-y,horizontal))
                assert(y>=3.1 and y<3.6 and (z-c)*sign>2 and (x-a)*(wave==1 and -1 or 1)>2,
                    'jet missed the audience')
                assert(angle>38 and angle<52,'jet not aimed down at about 45 degrees')
                local left=sample(17,(at+1.21)/28.5)
                local right=sample(18,(at+1.21)/28.5)
                assert(right-left>16,'wings folded during fire')
            end
        end
    end
end
local colours={c6d8b8cc='blue',f0df798e='violet',['4837f3b2']='gold',
    ['0324eec6']='red',b4da6c07='green'}
local function graph()
    return {animationStateId=345030359,retriggerCount=0,animationInputs={idInputs={{hash=0,value=0}}}}
end
local function actor(npc,x,z)
    return {ActiveNpcState={npcId=npc},AnimationGraphResourceComponent2={animationGraph='037c04d6-6ef8-4e97-95b9-64e05e236a41'},
        ActiveNpcStateSaved={spawnPosition={x=x,y=0,z=z},overrideRoamingRange=true,roamingRange=0},
        ServerAnimationGraphInput=graph(),NetworkAnimationGraphInput=graph(),pos={x,0,z}}
end
local function pose() return {transform={position={}}} end
local function find(fn,name)
    for i=1,100 do
        local k,v=debug.getupvalue(fn,i)
        if k==name then return v end
    end
end
assert(#accents==16 and accents[16].ms==60000)
local repetitions=tonumber(os.getenv('FESTIVAL_RUNS')) or 9
assert(repetitions%1==0 and repetitions>=1)
local function perform(pass)
    local reduced=pass%3==2
    local muted=pass%3==0
    local settings={festival_fireworks=not muted,festival_lightweight=reduced,festival_cue='1 1 1 31315 1 2'}
    local parts={[1]={UsedItem={itemId=0x9474e24d},pos={0,0,0}},[2]=actor(1640210983,1.04,1.85),
        [3]=actor(2797365275,-1.04,1.85),[4]=actor(218342694,0,0),[5]=actor(210448717,1.6,0)}
    parts[3].ActiveNpcStateSaved.roamingRange=5
    parts[5].NetworkAnimationGraphInput.animationStateId=1821787560
    local tick,server,callback,nextId=pass*6000+(pass-1)*61,true,nil,10
    local angle=(pass-1)*.395
    local co,si=math.cos(angle),math.sin(angle)
    -- Exercise the actual C chair axis and fallback conductor marks, not
    -- just opposite ends of a perfectly symmetric stage.
    local busy=pass%9==0
    if pass>1 then
        local half=(math.pi-angle)/2
        parts[1].CurrentTransform={transform={orientation={x=0,y=math.sin(half),z=0,w=math.cos(half)}}}
        parts[2].pos={1.25,0,pass%4==0 and -1.85 or 2.2}
        parts[3].pos={-1.55,0,pass%7==0 and -1.85 or 2.2}
    end
    if busy then
        for _,id in ipairs({2,3}) do
            parts[id].NetworkAnimationGraphInput.animationStateId=918273
            parts[id].ServerAnimationGraphInput.animationStateId=918273
        end
    end
    for _,id in ipairs({2,3}) do
        local pos=parts[id].pos
        local home=parts[id].ActiveNpcStateSaved.spawnPosition
        pos[1],pos[3]=pos[1]*co-pos[3]*si,pos[3]*co+pos[1]*si
        home.x,home.z=pos[1],pos[3]
    end
    local rendered,shots,confetti,completions=0,0,0,0
    local offers,active={}, {}
    local lastColour,finalGold
    local w={}
    local scans=0
    function w:is_server() return server end
    function w:is_client() return not server end
    function w:entities() scans=scans+1;return {1,2,3,4,5} end
    function w:tick() return tick end
    function w:position(id) return table.unpack(parts[id].pos) end
    function w:get(key,id)
        if key=='ClientAnimationGraphInput' then key='NetworkAnimationGraphInput' end
        return parts[id] and parts[id][key]
    end
    function w:template(key,id) return self:get(key,id) end
    local perFrame,peak,perBeat=0,0,0
    local blocked,offered=false,nil
    local lost,lossTick,healed
    local simulatedSession=1
    local function spawn(_,kind,x,y,z,init)
        assert(server and init.DoNotSave)
        nextId=nextId+1
        local colour=colours[kind:sub(1,8)]
        if colour then
            assert(not blocked and settings.festival_fireworks and y>=10)
            shots=shots+1
            lastColour=colour
            finalGold=colour=='gold' and (finalGold or 0)+1 or 0
            perFrame=perFrame+1
            perBeat=math.max(perBeat,perFrame)
        elseif not init.DespawnLink then
            assert(kind:sub(1,8)=='7ed17d56' or kind:sub(1,8)=='08e632cc')
            assert(math.abs(y)<.01)
            confetti=confetti+1
        else
            init.LocaTagComponent={locaTag=kind}
            init.CurrentTransform,init.RenderTransform=pose(),pose()
            parts[nextId]=init
            active[nextId]=tick
        end
        return nextId
    end
    local function destroy(_,id)
        assert(server and active[id] and parts[id],'destroyed an unowned entity')
        offers[id]=nil -- native offer lifetime follows its entity (EMF v25)
        local lifetime=parts[id].LifeTime.lifeTime
        assert((tick-active[id])/60<lifetime/1e9,'renewal missed native expiry')
        active[id],parts[id]=nil,nil
    end
    emf={session=function() return simulatedSession end,local_player=function() return 99 end,
        on_tick=function(f) callback=f end,
        setting=function(k) return settings[k] end,set_setting=function(k,v) settings[k]=v end,
        villager_moving=function() end,
        block_at=function(_,_,y) return {kind=(y<0 or (blocked and y>=10)) and 'building' or 'empty'} end,
        spawn=spawn,destroy=destroy,offer=function(_,id,_,fn) offers[id]=fn;offered=id;return true end,
        offer_remove=function(_,id) offers[id]=nil end,
        wheel=function(_,buttons,_,fn) assert(buttons[3]); fn(w,3) end,
        log=function(msg)
            assert(not msg:find('Gesture render'),'gesture logging active during show')
            if msg:find('station released') then completions=completions+1 end
        end}
    package.loaded.gesture=nil
    dofile(folder..'main.lua')
    local timings={}
    local lastPositions={}
    local maxSpeed,maxSpan,firstPeak,highCount=0,0,0,0
    local lastPose={0,0}
    local function step()
        perFrame=0
        local start=os.clock()
        server=true;callback(w)
        server=false;callback(w)
        timings[#timings+1]=(os.clock()-start)*1000
        for i=1,2 do
            local poseId=parts[1+i].NetworkAnimationGraphInput.animationStateId
            if lastPose[i]~=poseId and poseId~=345030359 then rendered=rendered+1 end
            lastPose[i]=poseId
        end
        tick=tick+1
    end
    step()
    assert(not find(callback,'station'),'stale cue replayed')
    settings.festival_cue=''
    for _=1,15 do step() end
    if pass>1 then
        for _,bad in ipairs({'2 1 1 31315 1 2','1 1 1 31315 1 2 1','1 1 1 31315 1 2 99999999','1 1 1 31315 1 3','1 1 1 31315 1','1 1 1 31315 15 2','1 0 1 31315 1 2'}) do
            settings.festival_cue=bad
            for _=1,15 do step() end
            assert(not find(callback,'station'),'accepted stale or invalid start')
        end
    end
    local route={1,2,3,4,5,6,7,8,9,10,11,12,13}
    if pass%5~=0 then route[#route+1]=16 end
    route[#route+1]=14
    route[#route+1]=15
    for _,number in ipairs(route) do
        local track=accents[number]
        local act=number<4 and 1 or number==15 and 3 or 2
        local frames=math.floor(track.ms*.06+.5)
        local delivery=pass<=4 and 0 or (pass*7+number*3)%16
        local before,ground=shots,confetti
        local lastCount
        local crossed,visited,handed,rose=false,false,false,false
        local coldStart=tick
        local bows=number==15 and pass%5~=0
        local waves={0,0}
        local curtainShots,curtainConfetti
        local leader
        local duelShots=0
        for frame=0,frames-1+(bows and 336 or 0) do
            if frame==frames then
                settings.festival_cue=('1 1 0 5600 15 2 %d'):format(tick)
                parts[5].NetworkAnimationGraphInput.animationStateId=345030359
                curtainShots,curtainConfetti=shots,confetti
            end
            if frame==delivery then
                settings.festival_cue=('1 1 %d %d %d 2 %d'):format(act,track.ms,number,coldStart)
            end
            blocked=number==11 and pass==2
            if pass==2 and number==12 and (frame==240 or frame==1140) then
                assert(offers[offered])
                offers[offered](w,99,offered)
                assert(settings.festival_fireworks==(frame==1140))
            end
            step()
            if busy then
                for _,id in ipairs({2,3}) do
                    assert(parts[id].NetworkAnimationGraphInput.animationStateId==918273)
                    assert(parts[id].ServerAnimationGraphInput.animationStateId==918273)
                end
            end
            if number==4 and perFrame>0 then
                duelShots=duelShots+1
                assert(lastColour==({'violet','blue','gold'})[duelShots])
                assert(math.abs(frame-frames*track.hits[duelShots])<2)
            end
            local station=find(callback,'station')
            local s=station and station.orbit
            if frame>delivery+15 then
                assert(station.track==number and station.actStart==coldStart,'lost song clock')
            end
            if pass==4 and number==9 then
                if frame==525 then
                    lost=s.points[3].id
                    lossTick=tick
                    active[lost]=nil
                    -- Simulate native teardown and ID reuse with a foreign owner.
                    parts[lost]={DespawnLink={parentEntityId=999},LifeTime={lifeTime=1}}
                elseif lost and not healed and s.points[3] and s.points[3].id~=lost then
                    assert(tick-lossTick<=126 and parts[lost].LifeTime.lifeTime==1)
                    healed=true
                end
            end
            local count=0
            local left,right=100,-100
            if s then
                if number==1 and frame==340 then assert(s.target==1) end
                if number==15 and frame==132 and pass%5~=0 then
                    assert(s.points[1].kind==lamps.pink,'lost inherited solo')
                end
                if number==1 and frame==580 then
                    local palette={}
                    for i=2,10 do
                        assert(not palette[s.points[i].kind],'duplicate answer colour')
                        palette[s.points[i].kind]=true
                    end
                end
                if number==15 and frame==1640 then
                    local band=0
                    for i,row in ipairs(s.points) do
                        local pos=parts[row.id].RenderTransform.transform.position
                        if row.kind==lamps.white then
                            assert(math.abs(pos.y/2^32-6.45)<.001,'pearl off level')
                            band=band+1
                        end
                    end
                    assert(band==2*lamps.pearls(s.target/2),'missing pearls')
                end
                if number==16 and frame==1920 then assert(s.target==1,'lost silence') end
                if number==16 and frame==2560 then assert(s.target==(reduced and 36 or 60)) end
                if number==16 and frame==3050 then
                    for i=1,10 do assert(s.points[i].kind==lamps.answers(i),'late colour on return') end
                end
                if number==16 and frame==3540 then assert(s.target==1) end
                if number==14 and pass%6==4 then s.climax=100 end -- simulator stress only
                if number==14 and frame>840 then
                    leader=leader or s.points[1].id
                    assert(s.points[1].id==leader,'visible solo renewal')
                end
                if number==15 and frame>=frames then
                    if frame>=frames+16 then assert(s.curtain and station.bow) end
                    assert(shots==curtainShots and confetti==curtainConfetti)
                    for role=1,2 do
                        if parts[role+1].NetworkAnimationGraphInput.animationStateId==3320083552 then
                            waves[role]=waves[role]+1
                        end
                    end
                end
                for i=s.target+1,100 do lastPositions[i]=nil end
                for i=1,s.target do
                    local point=s.points[i]
                    if point and point.id~=lost then
                        local pos=parts[point.id].RenderTransform.transform.position
                        local x,y,z=pos.x/2^32,pos.y/2^32,pos.z/2^32
                        assert(y>1.0 and y<16 and math.abs(x)<14 and math.abs(z)<14,
                            ('outside stage track %d, %d: %.2f %.2f %.2f'):format(number,i,x,y,z))
                        local last=lastPositions[i]
                        if last then
                            local velocity=60*math.sqrt((x-last.x)^2+(y-last.y)^2+(z-last.z)^2)
                            if velocity>maxSpeed then maxSpeed,firstPeak=velocity,number end
                            if velocity>18 then
                                if highCount==0 then print('First excessive speed',number,frame,i,velocity,x,y,z) end
                                highCount=highCount+1
                            end
                        end
                        last=last or {}
                        last.x,last.y,last.z=x,y,z
                        lastPositions[i]=last
                        local lateral=x*co+z*si
                        if s.track==number and (number==4 or number>=14) then
                            local depth=z*co-x*si
                            if number==4 and frame==1595 and math.abs(lateral)<.45 and y>6.7 and y<8.3 then crossed=true end
                            if number==14 and i==1 and frame==990 then
                                assert(math.abs(lateral)<.15 and depth< -5.75 and y>2.2)
                                visited=true
                            end
                            if number==14 and frame==1440 and i<=2 then
                                local x0,y0,z0=table.unpack(parts[i+1].pos)
                                local dist=math.sqrt((x-x0)^2+(z-z0)^2)
                                assert(dist<1 and dist>.31 and math.abs(y-y0-1.76)<.15,'visitor missed conductor')
                                handed=i==2
                            end
                            if number==15 and frame==239 and i==1 then
                                assert(y>10.7 and math.abs(lateral)<.15 and math.abs(depth)<.15)
                                rose=true
                            end
                        end
                        left,right=math.min(left,lateral),math.max(right,lateral)
                        count=count+1
                    else lastPositions[i]=nil end
                end
                if s.curtain then
                    if s.curtainAge>5.34 then assert(count==5) end
                    if s.curtainAge<4.8 then assert(count==s.target) end
                    if s.curtainAge>1.76 and s.curtainAge<4.8 and s.target<=60 then
                        local white=0
                        for i,row in ipairs(s.curtain) do
                            local limb=row.rank==0 or row.rank==3 or row.rank==4 or row.rank>=row.count-2
                            assert(s.points[i].kind==(limb and lamps.white or lamps.pink),'wrong bow colour')
                            if limb then white=white+1 end
                        end
                        assert(white==25)
                    end
                elseif tick-coldStart>500 and (not lost or healed) then
                    -- A change of population can wait one six-tick server sweep.
                    local lag=(number==15 and frame<frames*.84 or number==1 and frame<668) and 2 or number==16 and 3 or 0
                    assert(s.target-count<=lag,('incomplete cast track=%d frame=%d count=%d target=%d'):format(number,frame,count,s.target))
                end
                if s.track==number and (number==14 or number==15) then
                    local p=frame/frames
                    if number==14 then
                        assert(not lastCount or count<=lastCount or s.afterStars and p<.14)
                        if p>.66 and p<.87 then assert(count==2) end
                        if p>.89 then assert(count==1) end
                    elseif s.curtain then
                        assert(count>=5 and (not lastCount or count<=lastCount))
                    else
                        assert(not lastCount or count>=lastCount)
                        if p<.10 then assert(count==1) end
                        if p<.22 then assert(shots==before) end
                        if p>.85 then assert(count==(reduced and 36 or s.climax or 60)) end
                    end
                    if (number==14 and p>.52) or (number==15 and p<.1) then
                        for id in pairs(active) do
                            local tag=parts[id].LocaTagComponent.locaTag
                            assert(tag:sub(-2)~='42' and tag:sub(-2)~='43','altar still lit')
                        end
                    end
                    lastCount=count
                end
            elseif frame>45 then error('missing orbit on track '..number) end
            maxSpan,peak=math.max(maxSpan,right-left),math.max(peak,count)
        end
        if number==4 then assert(crossed and duelShots==(muted and 0 or 3)) end
        if number==14 then assert(visited and handed) end
        if number==15 then assert(rose) end
        if bows then
            local held=busy and 0 or 200
            assert(waves[1]==held and waves[2]==held,('wave duration %d %d'):format(waves[1],waves[2]))
        end
        if number==6 or number==8 or number==14 or blocked or muted then assert(shots==before) end
        if number==14 then assert(confetti==ground) end
        if number==15 and not muted then
            assert(shots>before and lastColour=='gold' and finalGold>=(reduced and 1 or 4))
        end
    end
    settings.festival_cue='1 1 0 0 0'
    for _=1,45 do step() end
    if pass==4 then assert(healed and parts[lost].LifeTime.lifeTime==1) end
    assert(not next(active) and not next(offers) and completions==1 and parts[3].ActiveNpcStateSaved.roamingRange==5)
    assert(scans==1,'expected one cast lookup per show')
    assert(peak==(reduced and 36 or pass%6==4 and 100 or 60) and perBeat<=(reduced and 1 or 4))
    assert(busy and rendered==2 or not busy and rendered>50)
    assert(confetti>=10)
    table.sort(timings)
    print(('Pass %02d: peak %d lights, %d bursts (max %d/tick), %d confetti, %d poses, %.2f m span, %.2f m/s peak on %02d (%d over 18). Mock p50/p99 %.3f / %.3f ms, cleaned.'):format(
        pass,peak,shots,perBeat,confetti,rendered,maxSpan,maxSpeed,firstPeak,highCount,
        timings[math.floor(#timings*.50)],timings[math.floor(#timings*.99)]))
    assert(maxSpeed<18,'choreography snap')
    if pass==1 then
        -- Replay late joins with the same chair and conductor IDs. The bow
        -- has a bounded lifetime even when the last normal stop never arrives.
        local function ticks(n) for _=1,n do step() end end
        for k,mode in ipairs({'cancel','late','expired','lost stop','wrong chair','preempt'}) do
            parts[5].NetworkAnimationGraphInput.animationStateId=1821787560
            settings.festival_cue=('1 1 3 29235 15 2 %d'):format(tick-420)
            ticks(1335)
            assert(find(callback,'station').orbit.target==60)
            local ended=tick
            if mode=='wrong chair' then
                settings.festival_cue=('1 91 0 5600 15 2 %d'):format(ended)
                ticks(16)
                assert(not find(callback,'station').bow)
            elseif mode=='late' then ticks(28)
            elseif mode=='expired' then ticks(60) end
            parts[5].NetworkAnimationGraphInput.animationStateId=345030359
            settings.festival_cue=('1 1 0 5600 15 2 %d'):format(ended)
            ticks(16)
            if mode=='expired' then
                assert(not find(callback,'station'))
            else
                assert(find(callback,'station').bow==ended)
                ticks(92)
                assert(parts[2].NetworkAnimationGraphInput.animationStateId==3320083552)
                if mode=='preempt' then
                    local external=parts[2].NetworkAnimationGraphInput
                    external.animationStateId=777
                    external.animationInputs.idInputs[1]={hash=123,value=456}
                    ticks(3)
                    assert(external.animationStateId==777 and external.animationInputs.idInputs[1].value==456)
                    parts[2].NetworkAnimationGraphInput=graph()
                end
                if mode=='cancel' then
                    settings.festival_cue='1 1 0 0 0'
                    ticks(16)
                else
                    ticks(ended+337-tick)
                end
            end
            assert(not find(callback,'station') and not next(active) and not next(offers) and completions==k+1)
            for _,id in ipairs({2,3}) do
                for _,key in ipairs({'ServerAnimationGraphInput','NetworkAnimationGraphInput'}) do
                    local g=parts[id][key]
                    assert(g.animationStateId==345030359 and g.animationInputs.idInputs[1].hash==0)
                end
            end
        end
        print('Curtain call: cancellation, late/expired cues, lost stop, chair identity, preemption and reuse passed.')
        -- End abandoned stages promptly, even with a stuck instrument loop.
        parts[5].NetworkAnimationGraphInput.animationStateId=1821787560
        for _,mode in ipairs({'clear','chair','move','replacement','timeout'}) do
            settings.festival_cue=('1 1 1 31315 1 2 %d'):format(tick)
            ticks(119)
            assert(find(callback,'station') and next(active) and next(offers))
            local old=parts[2]
            if mode=='clear' then settings.festival_cue=''
            elseif mode=='chair' then parts[1].UsedItem=nil
            elseif mode=='move' then parts[1].pos[1]=8
            elseif mode=='replacement' then parts[2]=actor(123,1,0)
            else ticks(2200) end
            ticks(16)
            assert(not find(callback,'station') and not next(active) and not next(offers),mode)
            if mode=='replacement' then
                assert(parts[2].NetworkAnimationGraphInput.animationStateId==345030359)
                parts[2]=actor(1640210983,old.pos[1],old.pos[3])
            end
            parts[1].UsedItem={itemId=0x9474e24d}
            parts[1].pos[1]=0
        end
        print('Single cast lookup, missing and moved chairs, cleared cue, actor replacement and missing stop passed.')
        -- Exercise both spacing buttons and a refused second move. The
        -- first mark may be in front of the chair, so looking at its centre
        -- would face the wrong way. Check the projected axis across ±180°.
        for _,degrees in ipairs({0,90,180,-90,-137}) do
            local angle=math.rad(degrees)
            local fx,fz=math.sin(angle),math.cos(angle)
            local q={x=0,y=math.sin(angle/2),z=0,w=math.cos(angle/2)}
            parts[1].CurrentTransform={transform={orientation=q}}
            parts[2].pos={-1.25*fz+1.85*fx,0,1.25*fx+1.85*fz}
            parts[3].pos={1.25*fz-2.2*fx,0,-1.25*fx-2.2*fz}
            settings.festival_cue=('1 1 1 31315 1 2 %d'):format(tick)
            ticks(16)
            local s=assert(find(callback,'station'))
            local choice,refuse,moves=1,true,0
            emf.wheel=function(_,buttons,_,fn) assert(buttons[choice]);fn(w,choice) end
            emf.teleport=function(_,id,x,y,z,opts)
                assert(server and (id==2 or id==3))
                local yaw=math.rad(opts.yaw)
                assert(math.sin(yaw)*fx+math.cos(yaw)*fz>.99999,'spacing lost audience heading')
                moves=moves+1
                if refuse and id==3 then return false end
                parts[id].pos={x,y,z}
                return true
            end
            local function selectSpacing(button,mode,expected)
                choice,server=button,true
                offers[offered](w,99,offered)
                assert(s.mode==mode and moves==expected)
                for id,role in ipairs({'chester','mei'}) do
                    local p,mark=parts[id+1].pos,s.original[role]
                    local factor=mode=='compact' and .58 or 1
                    assert(math.abs(p[1]-mark.x*factor)+math.abs(p[3]-mark.z*factor)<1e-6)
                end
                step()
            end
            selectSpacing(1,'original',3) -- restore Chester after Mei-Yin declines
            refuse=false
            selectSpacing(1,'compact',5)
            selectSpacing(2,'original',7)
            settings.festival_cue=''
            ticks(16)
            assert(not find(callback,'station') and not next(active) and not next(offers))
        end
        print('Conductor spacing: both turns and rollback faced the audience on five chair headings.')
    end
end
for pass=1,repetitions do perform(pass) end

-- An observed pose sends a wave from the correct end of the stage. A
-- missed beat or muted reply must never form a queue of overdue explosions.
local function signals()
    local orbit=require('wisp_orbit')
    local response=require('wisp_response')
    local movement=require('wisp_refrain')
    local tick,session,shots=600,1,{}
    local w={tick=function() return tick end}
    emf={session=function() return session end,block_at=function() return {kind='empty'} end,
        spawn=function(_,kind,x,y,z,init)
            assert(init.DoNotSave)
            shots[#shots+1]={kind=kind,x=x}
        end}
    local s={chester=2,mei=3,session=session,refrain=true,fireworkOwner=true,scoreTick=tick,
        stageX=0,stageY=0,stageZ=0,rightX=1,rightZ=0,mirror=1,variant=0,track=9,exchange={},
        scorePhase=.1,scoreSeconds=1,duration=10,target=48,points={1,2},hits={},nextHit=1}
    orbit.summon(s,3);orbit.victory(s,2)
    assert(not s.callTick and not s.replyTick)
    orbit.summon(s,2);orbit.victory(s,3)
    assert(s.callTick==tick and s.replyTick==tick and s.answerTick==632)
    local function heights()
        return select(2,movement.position(s,1)),select(2,movement.position(s,48))
    end
    local left,right=heights()
    s.callAge=1.3
    local l,r=heights()
    assert(r>right+1 and l==left)
    s.callAge,s.replyAge=nil,.73
    l,r=heights()
    assert(l>left+.7 and r==right)
    s.track=10
    tick=631;response.step(w,s,1);assert(#shots==0)
    tick=632;response.step(w,s,1);assert(#shots==1 and shots[1].x<0 and colours[shots[1].kind:sub(1,8)]=='gold')
    s.hits={.2,.4,.5,.7,.8}
    tick=890;s.scorePhase=.59;response.step(w,s,5.9)
    assert(#shots==1 and s.nextHit==4,'replayed after a stall')
    tick=960;s.muted=true;s.scorePhase=.7;response.step(w,s,7)
    tick=961;s.muted=false;response.step(w,s,7.01)
    assert(#shots==1 and s.nextHit==5,'replayed after mute')
    tick=1020;s.scorePhase=.8;response.step(w,s,8)
    assert(#shots==2)
    session=2;s.scoreTick=tick;orbit.summon(s,2);orbit.victory(s,3)
    assert(s.callTick==600 and s.replyTick==600 and not s.answerTick)
    print('Conductor sides, gesture identity, gold response, stall, mute and stale session passed.')
end
signals()
