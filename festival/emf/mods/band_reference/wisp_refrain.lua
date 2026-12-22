-- Stage-relative movements around the central duet. The two colours share a slot
-- number and take opposite parts. Time is taken from the current song.
local M={}
local story=require('wisp_story')
local borrowed=require('wisp_borrowed')
local swarm=require('wisp_swarm')
local dragon=require('wisp_dragon')
local palette=require('wisp_palette')
local sin,cos,pi=math.sin,math.cos,math.pi
local tau=2*pi
local function ease(x)
    x=math.max(0,math.min(1,x))
    return x*x*(3-2*x)
end
local function mix(a,b,u) return a+(b-a)*u end

-- A spark, then a rising disc with a spreading corona. The two halves
-- drift apart into the two sources of the next song.
local function dawn(p,u,side)
    local rise=ease((p-.06)/.53)
    local ray=ease((p-.46)/.17)*(1-ease((p-.80)/.17))
    local a=pi*(u-.5)+side*.13*sin(p*tau)*(1-ray)
    -- The twelve lights turn into six rays. Rotate about the centre
    -- before the star divides into the two banks of the second tune.
    local tip=math.floor(6*u)%2==(side>0 and 0 or 1)
    local r=.48+4.1*rise+ray*((tip and 2.44 or -1.65)+.58*cos(p*48))
    local turn=ray*(p-.52)*3.06
    local x,y=side*r*cos(a),r*sin(a)
    return x*cos(turn)-y*sin(turn)+side*3*ease((p-.8)/.2),
        3.4+4.5*rise+.76*(x*sin(turn)+y*cos(turn)),
        side*(.45+1.6*ray)*cos(2*a)
end

-- Keep the two smoke currents, then wind their nine lights apiece into
-- interlocking triangles. The star holds before the two sides separate.
local function currents(p,u,side)
    local a=tau*(u+.46*p)
    local bloom=sin(3*pi*p)^2
    local r=side<0 and 2.25+bloom or 5.21+1.12*sin(a*3+6*p)
    local b=a+(side<0 and .48*sin(4*pi*p) or 0)
    local x,y,z=r*cos(b),7.8+.88*r*sin(b),1.55*side*cos(2*b)+1.25*sin(5*p)
    if p<=.34 then return x,y,z end
    local knot=ease((p-.34)/.16)
    local turn=ease((p-.50)/.19)
    local part=ease((p-.77)/.21)
    local j=math.floor(u*9)/3
    local theta=tau/3*math.floor(j)+side*(pi/2+tau/3*turn)
    local nextAngle=theta+tau/3
    -- Thirds coincide exactly at a six-pointed star's intersections.
    -- Shift each interior bead back towards its corner to show both tints.
    local edge=(j%1)*3
    local along=edge<.5 and 0 or edge<1.5 and .245 or .755
    local dx=6.18*mix(cos(theta),cos(nextAngle),along)
    local dy=5.63*mix(sin(theta),sin(nextAngle),along)
    return mix(x,dx*(1-.48*part)+side*4.38*part,knot),
        mix(y,8.23+dy*(1-.25*part),knot),
        mix(z,side*(.56+1.54*sin(pi*turn))*cos(theta),knot)
end

-- Scattered flights arrive in succession to make a vault overhead.
local function gathering(p,u,side,i,n)
    local close=ease((p-.14*u)/.22)
    local a=pi*.5*u
    local x=side*mix(9+1.7*sin(u*19+p*8),8.2*sin(a),close)
    local y=mix(5+3*sin(u*14+p*6),4.6+8.2*cos(a),close)
    local z=side*mix(3*cos(u*24),1.1*sin(a*4+p*7),close)
    if p<.34 then return x,y,z end
    local open=ease((p-.34)/.16)
    local ax,ay,az=borrowed.figure(1,i,2*n,(p-.50)*11.6)
    if p>.64 then
        local square=ease((p-.64)/.15)
        local bx,by,bz=borrowed.figure(3,i,2*n,(p-.79)*12.5)
        ax,ay,az=mix(ax,bx,square),mix(ay,by,square),mix(az,bz,square)
    end
    return mix(x,ax,open),mix(y,ay,open),mix(z,az,open)
end

-- Crossfire and the last pair share the physical conductor marks in wisp_story.

-- Aurora. A night moth unfolds from a chrysalis. Trace the whole outer
-- edge before spending any extra points on the markings inside each wing.
local moth={{.21,1.49},{.94,2.59},{1.84,3.13},{.22,.23},{.17,-1.02},
    {1.23,1.36},{2.52,2.42},{4.05,3.25},{5.64,3.77},{7.02,3.72},
    {6.55,2.02},{5.64,.69},{4.12,-.15},{5.13,-1.43},{4.83,-2.68},
    {3.73,-3.67},{2.24,-3.09},{1.06,-1.98},
    {.10,-2.13},{4.75,2.08},{4.17,1.07},{3.05,1.17},{2.95,-1.73},{3.73,-2.17}}
local function aurora(p,slot,u,side)
    local a=moth[slot+1]
    local sec=p*34.6
    local wake=ease((p-.14)/.16)
    local beat=sec*1.41+.38*sin(sec*.83)
    local flap=(.47+.52*sin(beat-.083*a[1]))*ease((p-.30)/.12)
    local angle=mix(.95,flap,wake)
    local x=side*a[1]*cos(angle)
    local y=a[2]+.25*sin(beat-.18*a[1])*wake
    local z=a[1]*sin(angle)
    -- A short, face-on reveal, then climbing turns. Keep both eye spots
    -- and the scallops on the lower wings clear of the body at full span.
    local fly=ease((p-.33)/.21)
    local tilt=.39*fly*sin(14*p)
    local bank=.60*fly*sin(17*p)
    x,z=x*cos(bank)-z*sin(bank),x*sin(bank)+z*cos(bank)
    x,y=x*cos(tilt)-y*sin(tilt),x*sin(tilt)+y*cos(tilt)
    local fold=ease((p-.815)/.185)
    local circle=tau*(u+p*.55)
    local gather=ease((p-.095)/.165)
    local seed=pi*u
    return mix(side*2.21*sin(seed),mix(x+1.56*fly*sin(p*13),side*(6.2+2.25*cos(circle)),fold),gather),
        mix(7.65+3.67*cos(seed),mix(6.35+1.61*wake+.84*fly*cos(p*16)+y,7.5+3.15*sin(circle),fold),gather),
        mix(side*.81*cos(seed),mix(z-3.33+1.17*fly*sin(10*p),1.82*cos(2*circle),fold),gather)
end

-- Each musical accent brings a different pair into the open centre.
-- The follower circles a fraction later, then both rejoin their moving banks.
local function chase(s,slot,u,side)
    local t=s.scoreSeconds
    local orbit=t*.38+tau*u
    local x=side*(7.7+1.65*cos(orbit)+.65*sin(3*orbit))
    local y=7.5+3.2*sin(orbit)+.35*cos(2*orbit)
    local z=2.6*cos(orbit*2)+side*.55
    local pair=s.exchange[slot]
    if pair then
        local age=t-pair
        local peel=ease((age+2.9)/1.85)*(1-ease((age-1.02)/1.85))
        local angle=tau*ease((age+1.5-(side>0 and .12 or 0))/3)
        x=mix(x,side*(2.45*cos(angle)),peel)
        y=mix(y,7.5+side*1.8*sin(angle)+1.15*cos(angle),peel)
        z=mix(z,side*1.8*sin(angle+.6),peel)
    end
    return x,y,z
end

local function fountain(p,u,side)
    local a=tau*(u+p*2.4)
    local cross=ease((p-.18)/.32)
    local fall=ease((p-.46)/.15)
    local surge=ease((p-.61)/.19)
    local height=7.3-5.6*fall+8.5*surge
    local jet=4.6*(1-2*cross)+3.85*cos(a)+5*cross*sin(a)
    return side*jet*(1-.55*(fall-surge)),3.1+height*(.5+.5*sin(a)),side*(1.6+1.2*sin(2*a))
end

local function rose(p,u,side)
    local a=tau*u+(side>0 and pi/5 or 0)
    local b=side*p*4
    local lobes=mix(cos(3*a+b),cos(5*a+b),ease((p-.17)/.22))
    lobes=mix(lobes,cos(8*a+b),ease((p-.56)/.21))
    local petals=.5+.5*lobes
    local radius=3.2+4.35*petals
    a=a+p*2.2
    return radius*cos(a),7.9+radius*.68*sin(a),side*(.65+1.8*petals)+sin(a)
end

local function lantern(p,u,side)
    local latitude=(u-.5)*pi
    local a=3*tau*u+p*9+side*pi/2
    local globe=ease((p-.11)/.33)
    local lift=ease((p-.61-.23*(1-u))/.16)
    local radius=mix(2.5+u*3,6.35*cos(latitude),globe)
    local height=mix(2.9+7*u,7.8+4.25*sin(latitude)+.55*sin(10*p),globe)
    return cos(a)*radius+side*2.4*lift,mix(height,11.6+1.95*u,lift),radius*sin(a)+.38*side
end

-- Retire the outer slots first. Changing the live count never reindexes
-- the survivors. The last pair visits the two conductors separately.
function M.population(track,p,limit)
    if track==14 then
        if p<.28 then return math.floor(mix(limit,20,ease((p-.06)/.22))+.5) end
        if p<.42 then return math.floor(mix(20,5,ease((p-.28)/.14))+.5) end
        if p<.51 then return math.floor(mix(5,2,ease((p-.42)/.09))+.5) end
        return p<.88 and 2 or 1
    end
    if track==15 then
        -- The first burst blooms from the solo on the first musical accent.
        local flowers=math.floor((limit-1)*.23)
        return 1+math.floor(flowers*ease((p-.136)/.094)
            +(limit-1-flowers)*ease((p-.225)/.595)+.5)
    end
    return limit
end

local function hush(s,p,slot,u,side)
    if slot==0 then return story.visit(s,side) end
    local wave=p*5.8+u*tau
    return side*(3.4+6.5*u),3.65+4*u*u+.56*sin(wave),2.1*cos(wave)+1.6*sin(3*wave)
end

-- All five peaks have a lamp exactly at the tip. Allocate the other gold
-- beads by edge length, leaving room around the ruby and two sapphires.
local rim={{0,12.91},{2.22,8.30},{4.30,11.46},{5.96,8.30},{8.63,10.66},{7.22,4.83},{0,4.83}}
local edgeEnds={.235,.352,.47,.585,.77,1}
local function rail(k,count)
    local previous=0
    for j=1,6 do
        local stop=math.floor(count*edgeEnds[j]+.5)
        if k<=stop then
            local u=(k-previous)/(stop-previous)
            if j==1 then u=(k-1)/(stop-1) end
            if j==6 then u=(k-previous)/(stop-previous+.5) end
            return mix(rim[j][1],rim[j+1][1],u),mix(rim[j][2],rim[j+1][2],u)
        end
        previous=stop
    end
end
local function crown(p,slot,side,n)
    local ray=slot%6
    local u=(math.floor(slot/6)+.5)/math.ceil(n/6)
    local pull=ease((p-.52)/.155)
    local open=ease((p-.67)/.14)
    local lift=ease((p-.90)/.10)
    local r=(2.3+6.7*u)*(1-.59*pull+.7*open)
    local a=tau*ray/6+p*3.5+side*(.14+u*.57)*(1-open)+side*.16*open
    local grow=ease((p-.105)/.30)
    local x,y,z=grow*r*cos(a),8+grow*(-.65+r*.60*sin(a)+lift*2.3),
        grow*(side*(1.25+1.65*u)+.75*cos(a*3))
    if p<=.69 then return x,y,z end
    local k=slot+1
    local pearls=palette.pearls(n)
    local dx,dy
    if k==1 then dx,dy=0,8.82+side*.68
    elseif k==2 then dx,dy=.57,8.82
    elseif k==3 then dx,dy=4.28,8.61
    elseif k>n-pearls then
        dx=6.85*(k-(n-pearls)-.5)/pearls
        dy=6.45
    else
        dx,dy=rail(k-3,n-pearls-3)
    end
    local shape=ease((p-.69)/.151)
    return mix(x,side*dx,shape),mix(y,dy,shape),mix(z,.25,shape)
end

function M.begin(s,count,previous,accents,duration)
    -- The new pairs peel off existing lights instead of popping into place
    -- on the far side of the next formation.
    s.capacity=count
    s.birth={}
    if previous and #previous>0 and #previous%2==0 and #previous<count then
        local old=#previous/2
        local pairs=(count-#previous)/2
        for k=0,pairs-1 do
            local source=2*math.floor((k+.5)*old/pairs)
            previous[2*old+2*k+1]=previous[source+1]
            previous[2*old+2*k+2]=previous[source+2]
        end
    end
    s.entry=previous
    s.exchange={}
    if s.track==9 then
        -- Rotate the solos between performances without creating more bodies.
        for beat,at in ipairs(accents) do
            local slot=(s.variant+7*beat)%(count/2)
            s.exchange[slot]=at*duration
        end
    end
end

function M.position(s,i)
    local slot=math.floor((i-1)/2)
    local side=i%2==1 and -1 or 1
    local n=(s.capacity or s.target)/2
    local u=(slot+.5)/n
    local track,phase=s.track,s.scorePhase
    local x,y,z
    if track==1 then x,y,z=dawn(phase,u,side)
    elseif track==2 then x,y,z=currents(phase,u,side)
    elseif track==3 then x,y,z=gathering(phase,u,side,i,n)
    elseif track==4 then x,y,z=story.duel(s,u,side)
    elseif track==8 then x,y,z=aurora(phase,slot,u,side)
    elseif track==9 then x,y,z=chase(s,slot,u,side)
    elseif track==10 then x,y,z=dragon.position(s,i,slot,side,n)
    elseif track==11 then x,y,z=fountain(phase,u,side)
    elseif track==12 then x,y,z=rose(phase,u,side)
    elseif track==13 then x,y,z=lantern(phase,u,side)
    elseif track==14 then x,y,z=hush(s,phase,slot,u,side)
    elseif track==16 then
        x,y,z=borrowed.point(s,i,s.scoreSeconds)
        z=z*(s.audienceSign or -1)
    else x,y,z=crown(phase,slot,side,n) end
    if track~=4 and track~=10 and track~=14 and track~=16 then x=x*s.mirror end
    -- Ripples start on the side of the performer whose pose was observed.
    -- Keep the silhouette intact during the flyover.
    local quiet=track==14 or track==10 or track==16 or track==15
    local strength=1
    if track==8 then strength=1-.8*ease((phase-.1)/.16) end
    if s.callAge and not quiet then
        local t=(s.callAge-.105*(10-x))/2.6
        if t>0 and t<1 then y=y+strength*1.42*sin(pi*t)^2 end
    end
    if s.replyAge and not quiet then
        local t=(s.replyAge-.075*(x+10))/1.45
        if t>0 and t<1 then y=y+strength*.85*sin(pi*t)^2 end
    end
    if track==1 then x,y,z=swarm.open(s,i,x,y,z) end
    if track==15 then x,y,z=story.ascend(s,x,y,z,i) end
    local wx=s.stageX+s.rightX*x-s.rightZ*z
    local wz=s.stageZ+s.rightZ*x+s.rightX*z
    local entry=s.entry and s.entry[i]
    if not entry then return wx,s.stageY+y,wz end
    local blend=ease(s.entrySeconds/(s.inherit and 1.15 or 3.85))
    local arc=(track==15 or track==16) and 0 or .6*sin(pi*blend)
    return mix(entry[1],wx,blend),mix(entry[2],s.stageY+y,blend)+arc,
        mix(entry[3],wz,blend)
end
return M
