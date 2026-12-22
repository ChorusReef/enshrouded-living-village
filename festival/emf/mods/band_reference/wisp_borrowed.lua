-- The Borrowed Stars. One stage-space path per logical light, in metres.
-- +X points along the chair row, +Y up, +Z towards the listeners. Nothing
-- in this module writes to an actor, a save, a weather setting or an AI.
local M={}
local sin,cos,min,max,pi=math.sin,math.cos,math.min,math.max,math.pi
local tau=2*pi
local function ease(t,a,b)
    local u=max(0,min(1,(t-a)/(b-a)))
    return u*u*(3-2*u)
end
local function mix(a,b,u) return a+(b-a)*u end
local function turn(x,y,a) return x*cos(a)-y*sin(a),y*cos(a)+x*sin(a) end
-- Nine evenly spaced answers across the audience arcs. No resident scan,
-- clothing, combat state or saved position enters the choreography.
function M.borrow(s)
    local p=s.chesterHand or {x=1.4,y=1.8,z=1.4}
    local h={{x=p.x,y=p.y,z=p.z*(s.audienceSign or -1)}}
    for i=-4,4 do h[#h+1]={x=1.63*i,y=2.1,z=5.75-.132*i*i} end
    s.homes=h
end
local function lift(i)
    if i==1 then return 0 end
    return 1.1+(i-2)*.115
end
local function arrive(i)
    if i==1 then return 58.16 end
    return 56.9-(i-2)*.106
end
-- One pair, then three pairs, then nine. Only the path splits. Satellite
-- lights wait in the outer ring, using the same two-emitter allocation limit.
local function wake(i,n)
    if i<=2 then return i==1 and 32.83 or 33.16 end
    local wing=n/2
    local shell=n==60 and 50 or 31
    if i<=wing then return 33.29+(i-3)*.077 end
    if i<=shell then return 38.0+(i-wing-1)*.074 end
    return 39.53+(i-shell-1)*.064
end
local function rise(i,h)
    if i<=h then return lift(i) end
    if i<=6 then return 7+.065*(i-3) end
    if i<=18 then return 10+.068*(i-7) end
    return 10.86+.05*(i-19)
end
function M.count(s,t)
    local n,h=s.capacity,#s.homes
    if t<14 then
        local k=1
        while k<n and rise(k+1,h)<=t do k=k+1 end
        return k
    elseif t<29.25 then return n
    elseif t<31 then return 1+math.ceil((n-1)*max(0,(30.95-t)/1.7))
    elseif t<41 then
        local k=1
        while k<n and wake(k+1,n)<=t do k=k+1 end
        return k
    elseif t<50 then return n
    elseif t<53.9 then return h+math.ceil((n-h)*max(0,(53.8-t)/3.8)) end
    while h>1 and t>=arrive(h)+.25 do h=h-1 end
    return h
end
local function crossing(j,t)
    -- Pairs curve in from different latitudes, crossing at 7, 10 and 13 s.
    local wave=t<7 and 0 or t<10 and 1 or 2
    local age=t-(4+3*wave)
    local rank=math.floor((j-1)/2)
    local span=wave==0 and 1 or wave==1 and 3 or 9
    if rank>=span then
        local a=t*.47+rank*2.4
        local r=4.6+1.1*sin(rank)
        local f=ease(t,3.7,5.2)*(1-ease(t,6,7))
        if wave>0 then f=sin(pi*max(0,age)/3) end
        return r*f*cos(a),9+r*f*sin(a)*.82,2*f*cos(3*a)
    end
    local u=min(1,max(0,age/3))
    local side=j%2==1 and 1 or -1
    local a=.25+rank*pi/span+.82*wave+1.6*sin(pi*u)-.35*u
    local r=side*(5.7+.62*cos(3*rank))*sin(pi*u)
    return r*cos(a),9+.81*r*sin(a),side*2.2*sin(tau*u+rank)*sin(pi*u)
end
-- Re-sample the silhouettes rather than dropping every tenth original
-- particle. Twelve points per ring erase the source's 13-fold rosette.
local function shape(k,j,n,t)
    local age=t-13-3*k
    local band=j%2
    local a=tau*(j+.5)/n
    local x,y,z
    if k==0 then
        local petals=n==60 and 8 or 6
        local r=4.42+1.68*cos(a*petals)
        a=a+.20*age
        x,y,z=r*cos(a),r*sin(a),.95*sin(a*petals+age)
    elseif k==1 then
        local loop=j%3
        local v=tau*math.floor(j/3)/(n/3)+age*.59
        x,y=turn(6*cos(v),2.43*sin(v),loop*pi/3+.27*age)
        z=3.64*sin(v)
    elseif k==2 then
        local v=a+.28*age
        local h=n==60 and 7 or 5
        x,y,z=3.65*cos(v)+2.26*cos(h*v),3.65*sin(v)+2.26*sin(h*v),1.46*sin((h-1)*v)
    elseif k==3 then
        local v=tau*math.floor(j/2)/(n/2)
        -- With three samples per edge, start on a corner. Half-edge
        -- starts miss all eight corners and read as two circles instead.
        if n==24 then v=v+pi/4 end
        local r=(band==0 and 4.53 or 3.28)/max(math.abs(cos(v)),math.abs(sin(v)))
        x,y=turn(r*cos(v),r*sin(v),pi/4*band+age*(.32-.64*band))
        z=(band*2-1)*1.4+.45*sin(2*v)
    elseif k==4 then
        local v=2*a+.26*age
        local r=4.21+1.76*cos(3*a+.6*age)
        x,y,z=r*cos(v),r*sin(v),2.45*sin(3*a+.6*age)
    else
        local r=band==0 and 4.47 or 5.94+.43*sin(6*a+1.4*age)
        a=a+.32*age
        x,y,z=r*cos(a),.94*r*sin(a),.88*cos(a*3+age)
    end
    return x,9+.91*y,z
end
-- Earlier movements quote individual figures at a slower tempo. Sample
-- them with the current cast size so even the eight-point orbits close.
function M.figure(k,i,n,age)
    local x,y,z=shape(k,i-1,n,13+3*k+age)
    return x,8.05+(y-9)*.92,z
end
local function flowers(i,n,t)
    local j=i-1
    local k=min(5,math.floor((t-13)/3))
    local x,y,z=shape(k,j,n,t)
    if k<5 then
        local u=ease(t,14.23+3*k,16+3*k)
        if u>0 then
            local a,b,c=shape(k+1,j,n,t)
            x,y,z=mix(x,a,u),mix(y,b,u),mix(z,c,u)
        end
    end
    local grow=ease(t,13+max(0,i-40)*.047,14.6+max(0,i-40)*.029)
    local finish=30.95-1.7*(i-1)/(n-1)
    local fold=ease(t,finish-1.51,finish)
    local r=grow*(1-fold)
    x,y=turn(x,y-9,1.54*fold)
    return x*r,9+y*r,z*r
end
-- A flame wyrm banks to face a six-legged, armoured eye. Its second
-- chorus uses indigo armour, violet joints and a green beam. The lamps
-- recover their opening colours when the audience lights return.
local sail={{7.8,2.9},{6.2,3.35},{4.52,3.5},{2.73,2.15},{1.12,.52},
    {2.1,-.96},{3.14,.20},{4.25,-.71},{5.35,.7},{6.34,.24}}
local function duel(i,n,t)
    local face=ease(t,37.18,40.14)
    local beat=2.42*t
    local m=n/2
    local count=n==60 and 20 or 13
    local dt=t-40.24
    local left=.61*sin(beat)-4.95*face
    local bob=.37*cos(beat)
    local mouth=left+2.58*face
    local high=9.08+bob+.24*face
    local eye=5.31+.31*sin(t*2.51)
    local eyeH=9.13+.46*cos(t*2.1)
    if i<=m then
        local x,y,z=0,0,.32
        local span=n==60 and 10 or 5
        if i==1 then return mouth,high,1.14 end
        if i<=1+2*span then
            local j=math.floor((i-2)/2)+1
            local side=i%2==0 and -1 or 1
            local p=sail[j]
            local dx=p[1]
            local bend=sin(beat-.15*dx)
            x=side*dx*(.99+.04*cos(beat))*(1-.62*face)-face*.26*dx
            y=p[2]+.16*dx*bend+.48
            z=.28*dx*cos(beat)+.49*side
        elseif i<=5+2*span then
            local j=i-1-2*span
            local side=j%2==0 and 1 or -1
            x=side*(j<3 and .74 or 1.39)+face*1.23
            y=j<3 and .88 or 2.14
            z=1
        else
            local u=(i-5-2*span)/(m-5-2*span)
            x=u*(2.36*sin(5*u-t*1.9)-1.8*face)
            y=-4.9*u+.59*sin(5*u-2*t)
            z=-1.72*u
        end
        return left+x,high+y*(1-.19*face),z
    end
    if i<=m+count then
        local j=i-m
        if j==1 then return eye,eyeH,1 end
        local edge=count==20 and 8 or 7
        if j<=edge then
            local a=.5*pi+tau*(j-2)/(edge-1)
            return eye+1.57*cos(a),eyeH+1.94*sin(a),.25
        end
        local leg=(j-edge-1)%6
        local side=leg%2==0 and -1 or 1
        local tier=math.floor(leg/2)
        local kick=sin(t*5.3+pi*tier+.6*side)
        local foot=j>edge+6
        local x=foot and 3.03+.19*tier or 2.23+.1*tier
        local y=1.72-1.66*tier+(foot and -1.12 or .3)+.36*kick
        return eye+side*x,eyeH+y,-.42+.31*kick
    end
    local j=i-m-count
    local total=n-m-count
    local q=math.floor(total*.61)
    local reverse=j>q
    local u=reverse and (j-q)/(total-q) or j/q
    local start=reverse and eye or mouth
    local y=reverse and eyeH or high
    local advance=ease(dt-(reverse and .36 or 0),0,.82)
    local r=u*advance
    local aim=.53*sin(dt*3.2)
    local spiral=sin(pi*r)
    return mix(start,aim,r),mix(y,9.43+.46*sin(4*dt),r)+spiral*(reverse and -.38 or .72*sin(7*dt+r*6)),
        1+.52*spiral*cos(7*dt+r*6)
end
function M.point(s,i,t)
    local n,h=s.capacity,s.homes[i]
    local a=tau*(i-1)/n
    if t<13 then
        local x,y,z=crossing(i,t)
        if h then
            local u=ease(t,lift(i),max(4.75,lift(i)+2.9))
            local arc=sin(pi*u)
            return mix(h.x,x,u)+.96*arc*sin(a+5*u),mix(h.y,y,u)+1.77*arc,mix(h.z,z,u)
        end
        local f=ease(t,rise(i,#s.homes),rise(i,#s.homes)+1.21)
        return x*f,9+(y-9)*f,z*f
    elseif t<31 then return flowers(i,n,t)
    elseif t<33 then return 0,9+.13*sin((t-31)*pi*2),0 end
    local x,y,z=duel(i,n,t)
    local u=ease(t,wake(i,n),wake(i,n)+1.26)
    x,y,z=mix(0,x,u),mix(9,y,u),mix(0,z,u)
    if t<45 then return x,y,z end
    local explode=ease(t,45,46.89)
    local burst=7.4+1.72*sin(5*a+2.5*(t-45))
    local r=burst*(1-.32*ease(t,47,49.78))
    local b=a+.61*(t-45)
    local height=9+sin(b)*.65*r
    x,y,z=mix(x,r*cos(b),explode),mix(y,height,explode),mix(z,1.93*sin(3*b),explode)
    if t<48.68 then return x,y,z end
    if h then
        local v=ease(t,i==1 and 51.44 or 50,arrive(i))
        local reach=sin(pi*v)
        return mix(x,h.x,v)+(i==1 and 2.86 or .83)*reach*sin(tau*v+a),
            mix(y,h.y,v)+reach*(i==1 and 3.5 or 1.52),mix(z,h.z,v)+.61*reach*cos(a+v*4)
    end
    local endAt=53.8-3.8*(i-1-#s.homes)/(n-#s.homes)
    local fade=ease(t,endAt-1.27,endAt)
    return mix(x,0,fade),mix(y,9,fade),mix(z,0,fade)
end
return M
