-- Night Wings / Flaming Heartbeat. X follows Chester, positive depth faces
-- the audience. Every point is an existing unsaved lamp in the Festival pool.
local M={}
local sin,cos,pi=math.sin,math.cos,math.pi
local function ramp(t,a,b)
    local u=math.max(0,math.min(1,(t-a)/(b-a)))
    return u*u*(3-2*u)
end
local function mix(a,b,u) return a+(b-a)*u end

-- Paired bones in metres from the chest. In both casts 2 is the yellow
-- eye, 3 and 4 delimit the mouth and 14 and 15 are white talons.
local skull={
    [1]={1.46,2.08,-.85},[2]={.84,.42,.77},
    [3]={.57,-.15,1.91},[4]={.41,-.62,1.74},
    [19]={1.18,.98,.17},[20]={1.04,-.33,.65}
}
local wing={
    [5]={1.39,.62,.23},[6]={2.53,2.55,-.02},[7]={4.22,4.46,-.36},
    [8]={6.45,3.64,-.84},[9]={8.90,2.15,-1.57},[10]={7.54,.46,-1.27},
    [11]={7.71,-1.61,-1.09},[12]={5.69,.37,-.47},[13]={4.73,-1.71,-.4},
    [23]={3.32,.01,-.09},[24]={7.66,3.03,-1.24}
}
local trunk={
    [14]={1.62,-1.38,1.10},[15]={2.18,-1.67,.99},
    [21]={.66,.96,.58},[22]={.91,-.43,.89},
    [25]={1.41,-.68,.68},[26]={.48,-1.63,-.14}
}
-- Two alternating streams. The last pair comes from the hips or, in
-- light mode, the trailing edge. Eyes and talons stay on their joints.
local sparks={[13]=0,[16]=1,[17]=2,[18]=3,[27]=4,[28]=5,[29]=6,[30]=7}

local function pose(s,p)
    local f=s.flight or {}
    s.flight=f
    if f.phase==p then return f end
    f.phase=p
    local t=p*28.5
    -- The body holds still between 7.6 and 11.06. Turn just the skull.
    local clock=t
    if t>=11.06 then clock=7.3+(t-11.06)*ramp(t,11.06,11.94)
    elseif t>=7.60 then clock=7.3
    elseif t>7 then clock=7.3-(7.60-t)^2/1.2 end
    local rise=ramp(clock,1.48,5.98)
    local rear=ramp(clock,4.46,7.28)
    local turn=ramp(t,8.90,11.00)
    local first=ramp(t,11.06,11.86)*(1-ramp(t,13.58,15.20))
    local second=ramp(t,15.54,16.81)*(1-ramp(t,19.06,20.51))
    local blow=first+second
    local glide=ramp(t,20.45,23.88)*(1-ramp(t,24.27,28.42))
    local sweep=sin(2*pi*ramp(t,20.48,28.35))
    local beat=clock*2.20+.26*sin(clock*1.11)
    local flap=(1-.87*rear+.38*blow+.85*glide)
    local bank=.29*sweep
    local yaw=.46*sweep
    -- Project the real summoner onto the chair axes. Never apply the
    -- random choreography mirror to this song or the dragon swaps sides.
    local lateral,depth=1.1,-1.85
    if s.stageX and s.cx and s.rightX then
        local dx,dz=s.cx-s.stageX,s.cz-s.stageZ
        lateral=math.min(2.4,math.max(-2.4,dx*s.rightX+dz*s.rightZ))
        depth=math.min(.1,math.max(-2.65,(-dx*s.rightZ+dz*s.rightX)*(s.audienceSign or -1)))
    end
    f.x=lateral*(1-glide)+1.34*sweep
    f.y=7.08+.22*rise+.91*rear+.27*flap*sin(beat-.75)-1.12*glide
    f.z=depth-1.74+glide*7.16
    f.roll,f.lift=cos(bank),sin(bank)
    f.yaw,f.side=cos(yaw),sin(yaw)
    f.spread=.36+.64*rise
    f.clock,f.beat,f.flap=clock,beat,flap
    f.glide,f.rear=glide,rear
    local look=-1.20*(1-turn)+.25*second-.23*first+.22*sweep
    f.look,f.nod=cos(look),sin(look)
    f.neckX=1.04*f.nod
    f.neckY=1.07+.93*rear-.66*blow-.98*glide
    f.neckZ=.08+1.54*f.look+1.48*glide
    f.jaw=.61*blow
    f.pitch,f.dip=cos(.31*blow),sin(.31*blow)
    return f
end

local function head(f,x,y,z)
    y,z=y*f.pitch-z*f.dip,y*f.dip+z*f.pitch
    return f.neckX+x*f.look+z*f.nod,f.neckY+y,
           f.neckZ+z*f.look-x*f.nod
end
local function place(f,x,y,z)
    x,y=x*f.roll-y*f.lift,x*f.lift+y*f.roll
    return f.x+x*f.yaw+z*f.side,f.y+y,f.z+z*f.yaw-x*f.side
end

local function bone(f,k,side,n)
    local a=skull[k]
    if a then return head(f,side*a[1],a[2]-(k==4 and f.jaw or 0),a[3]) end
    a=wing[k]
    if a then
        -- The wrist leads the outer sail. The spars stay extended during
        -- the inhale and the fire so that the silhouette stays legible.
        local d=a[1]
        local bend=f.flap*sin(f.beat-.13*d)
        local outer=math.max(0,d-3.36)
        local sweep=(1-f.spread)*.71+.23*bend
        local curl=sweep-.15*f.flap*cos(f.beat-.12*d)
        return side*f.spread*((d-outer)*cos(sweep)+outer*cos(curl)),
            a[2]*f.spread+(d-outer)*sin(sweep)+outer*sin(curl),
            a[3]-.47*(1-f.spread)*d-.18*d*f.glide
    end
    a=trunk[k]
    if a then
        local reach=k==14 or k==15
        return side*(a[1]+(reach and .17*sin(f.beat+.37*side) or 0)),
            a[2]+(reach and .32*f.glide or 0),a[3]+(reach and .32*f.rear or 0)
    end
    -- A single continuous curl, sampled densely or sparsely, in the same
    -- order in which its scales will travel up through the throat.
    local u=((sparks[k]-1)*2+(side==1 and 1 or 0))/(n>18 and 13 or 5)
    local wink=sin(1.44*f.clock-3.64*u)
    return 3.46*u*u+1.11*u*wink-.52*sin(pi*u),
        -1.65-2.88*sin(2.41*u)-.31*u*wink+.48*f.glide,
        -.20-2.8*u+.61*sin(5.25*u)-1.45*f.glide*u
end

local function fire(f,t,k,side,n,x,y,z)
    local rank=(k==26 and 14 or k==13 and 6 or 2*(sparks[k]-1))+(side==1 and 1 or 0)
    local u=rank/(n>18 and 15 or 7)
    -- Each ember makes two flights. The second sweeps the other side of
    -- the deck. Leave enough time for the last ember to return to its bone.
    local second=t>=15.29+1.59*u
    local start=second and 16.32 or 11.26
    local age=t-start-1.59*u
    if age<=-1.03 or age>=3.98 then return x,y,z end
    local a,b,c=place(f,head(f,0,-.385-.5*f.jaw,1.825))
    if age<0 then
        local feed=ramp(age,-1.03,0)
        return mix(x,a,feed),mix(y,b,feed),mix(z,c,feed)
    end
    -- Angle measured from the horizontal. The leading edge is always
    -- above head height. A lateral sweep keeps the flame visible head-on.
    local dir=(second and 1 or -1)*(.92-.65*u)
    local jet=ramp(age,0,1.21)
    local length=(b-3.29)*jet
    local twist=side*jet*(.17+.15*u)*sin(7.82*age+u*5)
    local ax=a+length*sin(dir)+twist
    local ay=b-length+.16*side*jet
    local az=c+length*cos(dir)-twist
    -- Peel off to the flanks and curl back under the wings.
    local back=ramp(age,1.31,3.98)
    local arc=sin(pi*back)
    return mix(ax,x,back)+(second and 1 or -1)*1.87*arc,
           mix(ay,y,back)+1.69*arc,mix(az,z,back)
end
function M.position(s,i,slot,side,n)
    local p=s.scorePhase
    local f=pose(s,p)
    local k=slot+1
    local x,y,z=place(f,bone(f,k,side,n))
    if (k==13 and n==18) or k==26 or (sparks[k] and k~=13) then
        x,y,z=fire(f,28.5*p,k,side,n,x,y,z)
    end
    return x,y,z*(s.audienceSign or -1)
end
return M
