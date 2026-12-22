-- Three scenes on the Musician's Chair axes. +X is Chester's side,
-- -Z is the audience. Neither the casting hands nor the visitors mirror.
local M={}
local sin,cos,pi=math.sin,math.cos,math.pi
local tau=2*pi
local function ease(t,a,b)
    local q=math.max(0,math.min(1,(t-a)/(b-a)))
    return q*q*(3-2*q)
end
local function mix(a,b,t) return a+(b-a)*t end
local function blend(t,x,y,z,a,b,c)
    return mix(x,a,t),mix(y,b,t),mix(z,c,t)
end

-- Read only stage marks. No skeleton writes or assumption that the actor
-- actually raised a particular hand. Approach from outside the silhouette.
function M.mark(s,x,y,z,side)
    local dx,dz=x-s.stageX,z-s.stageZ
    local across=dx*s.rightX+dz*s.rightZ
    local depth=dz*s.rightX-dx*s.rightZ
    local h=(y or s.stageY)-s.stageY
    if dx*dx+dz*dz>36 or math.abs(h)>.65 then return end
    return {x=across+side*.48,y=math.max(1.42,h+1.76),z=depth-.46}
end
local function hand(s,side)
    local p=side==1 and s.chesterHand or side==-1 and s.meiHand
    if p then return p.x,p.y,p.z end
    return side*1.7,2.2,1.25
end

-- Crossfire. Two spinning shields. One unspools into a comet while the
-- other catches it. The return flight is lower and twice braided.
local function shield(t,u,side,catch)
    local a=tau*u+side*t*.54
    local r=3.1+.32*sin(3*a+t*.8)+catch*1.1
    return side*(6.35+r*cos(a)),7.55+r*sin(a),1.2*sin(a*2)+side*.55
end
local function volley(s,t,u,side,cast,hit,second)
    local fire=hit-3.55
    local catch=ease(t,hit-.9,hit)*(1-ease(t,hit,hit+1.6))
    if side~=cast then return shield(t,u,side,catch) end
    local x,y,z=shield(t,u,side,0)
    local delay=u*1.95
    local gather=ease(t,fire-1.57+delay*.55,fire+delay*.55)
    local leave=ease(t,fire+delay,hit+delay)
    local back=ease(t,hit+.28+delay,hit+2.95+delay)
    local hx,hy,hz=hand(s,side)
    local a=tau*(u+(second and 2 or 1)*leave)
    local w=sin(pi*leave)
    local curl=second and 1.35 or .68
    local tx=mix(hx,-side*6.35,leave)+side*w*curl*cos(a)
    local ty=mix(hy,7.55,leave)+w*((second and 3.4 or 6.25)+curl*sin(a))
    local tz=mix(hz,-side*.55,leave)+w*1.6*cos(a)
    -- Draw a small charging coil beside the hand, never a heap of emitters.
    local coil=(1-leave)*(.22+.94*u)
    tx,ty,tz=tx+side*coil*cos(a),ty+coil*(1+sin(a)),tz+coil*sin(a)
    local weight=gather*(1-back)
    return mix(x,tx,weight),mix(y,ty,weight)+back*(1-back)*10,mix(z,tz,weight)
end
function M.duel(s,u,side)
    -- Violet belongs to Chester. Frost belongs to Mei-Yin.
    side=-side
    local t=s.scoreSeconds
    local h=s.hits
    local a,b,c=h[1]*s.duration,h[2]*s.duration,h[3]*s.duration
    if t<a+5 then return volley(s,t,u,side,1,a,false) end
    if t<b+5 then return volley(s,t,u,side,-1,b,true) end
    -- Final challenge. Both shields turn edge on, cross once, then blossom
    -- together at the gold downbeat before handing off to the duet.
    local x,y,z=shield(t,u,side,0)
    local bar=ease(t,c-4.4,c-1.65)
    local cross=ease(t,c-1.72,c+1.72)
    local k=2*u-1
    local tip=1-2*cross
    local bloom=ease(t,c+.12,c+2.75)
    local angle=tau*u+t*.34
    local radius=5.4+side*1.65+.84*sin(5*angle)
    local bx=mix(side*(5.5*tip+4.4*k),radius*cos(angle),bloom)
    local by=mix(7.5+k*4.85,7.65+radius*.71*sin(angle),bloom)
    return blend(bar,x,y,z,bx,by,side*(1.85+.65*cos(2*angle)))
end

-- The last pair follows a smooth path with shared tangents at the knots.
-- The first pass runs along the deck above head height, then the partners
-- exchange lanes at different heights on the way back to the conductors.
local route={
    {0, 2.8,9.5,0}, {4, 3,9,2}, {7.8, 1.6,7,-.5},
    {10.7, 5.3,5.5,-2.6}, {13.5, 4.2,3.55,-4.5},
    {16.5, 0,3.3,-6.45}, {18.8,-4.45,3.3,-4.5},
    {20.4,-3.4,4.25,-2.4}, {21.8,0,4.1,-.7},
}
local function curve(a,b,c,d,t)
    return b+.5*t*((c-a)+t*(2*a-5*b+4*c-d+t*(3*b-a-3*c+d)))
end
local function path(t,side)
    local k=2
    while k<#route and t>route[k][1] do k=k+1 end
    local a,b,c,d=route[math.max(1,k-2)],route[k-1],route[k],route[math.min(#route,k+1)]
    local q=math.min(1,(t-b[1])/(c[1]-b[1]))
    local function at(i) return curve(a[i],b[i],c[i],d[i],q) end
    local offset=side*ease(t,4,11)
    return side*at(2),at(3)+offset*.75*cos((t-16.5)*1.22),at(4)+offset*.55*sin(t*1.42)
end
function M.visit(s,side)
    local t=28.428*s.scorePhase
    side=-side
    local x,y,z=path(t,side)
    local hx,hy,hz=hand(s,side)
    local settle=ease(t,20.65,23.65)
    local breathe=ease(t,22,23.8)*(1-ease(t,26,28))
    local off=side<0 and ease(t,24,25.02) or 0
    return blend(settle,x,y,z,hx+.14*breathe*cos(t*3.2)+side*.35*off,
        hy+.12*breathe*sin(t*3.2)+.78*off,hz+.14*breathe*sin(t*3.2))
end

-- The first recorded accent (3.98 s) turns the single ascending light
-- into the source of every new ray. Descendants are born at that source.
function M.ascend(s,x,y,z,i)
    local t=s.scoreSeconds
    local hx,hy,hz=hand(s,1)
    local lift=ease(t,.6,2.55)
    local launch=ease(t,2.45,3.98)
    local arc=sin(launch*pi)
    local ax=(hx-.44*lift)*(1-launch)+.48*arc*sin(tau*launch)
    local ay=hy+.75*lift+(10.8-hy-.75)*launch-2.8*ease(t,4,7.8)
    local az=hz*(1-launch)+.48*arc*cos(tau*launch)
    local start=s.birth[i] or 3.98
    local spread=ease(t,start,start+2.65)
    return blend(spread,ax,ay,az,x,y,z)
end

-- Capture where each light actually was, even if the audio clock ended
-- early. Sort once to keep the flight paths short and free of tangles.
local palette=require('wisp_palette')
function M.curtain(s,position,seconds)
    local rows={}
    for i=1,s.target do
        local x,y,z=position(s,i,seconds)
        local dx,dz=x-s.stageX,z-s.stageZ
        rows[i]={i=i,x=dx*s.rightX+dz*s.rightZ,y=y-s.stageY,z=dz*s.rightX-dx*s.rightZ}
    end
    table.sort(rows,function(a,b) return a.x<b.x or (a.x==b.x and a.i<b.i) end)
    local cast,stars,silk={},{},{}
    for _,p in ipairs(rows) do
        local pool=s.plan and s.plan[p.i]==palette.white and stars or silk
        pool[#pool+1]=p
    end
    local a,b=0,0
    for j,source in ipairs(rows) do
        local group=math.floor((j-1)*5/#rows)
        local first=math.ceil(group*#rows/5)
        local count=math.ceil((group+1)*#rows/5)-first
        local rank=j-1-first
        local p=source
        if #stars<=25 then
            if palette.limb(rank,count) and a<#stars then a=a+1;p=stars[a]
            else b=b+1;p=silk[b] end
        end
        p.lane,p.rank,p.count=group-2,rank,count
        cast[p.i]=p
    end
    return cast
end

-- Five luminous players take a bow. Head, shoulders, hands and torso pivot
-- around the same waist, then fold into five notes above the instrument marks.
function M.bow(s,i)
    local p=s.curtain[i]
    local lane=p.lane
    local t=s.curtainAge-.14*math.abs(lane)
    local gather=ease(t,.04,1.62)
    local nod=ease(t,1.81,2.85)*(1-ease(t,3.09,4.04))
    local fold=ease(t,4.02,5.05)
    local angle=nod*1.10
    local x,y,z=0,3.36,0
    if p.rank>0 then
        local side=p.rank%2==1 and -1 or 1
        if p.rank<=2 then x,y=side*.52,2.56
        elseif p.rank<=4 then x,y,z=side*(1.32-.53*nod),2.18-.98*nod,-.22
        else
            -- Reserve a central chest point on a full cast, paired feet
            -- even in the reduced cast, and fill the legs symmetrically.
            local n=p.count-5
            if n%2==1 and p.rank==5 then
                y=1.88
            else
                local tier=math.floor((p.rank-5-n%2)/2)
                local along=(tier+1)/math.floor(n/2)
                x,y,z=side*(.16+.46*along),1.92-2.4*along,-.13*along
            end
        end
    end
    local hinge=math.max(0,y-1.08)
    y=y-hinge*(1-cos(angle))
    -- Turn the outside players slightly inwards so a front-row viewer
    -- can still read the lean when the audience sees it head on.
    local reach=hinge*sin(angle)
    x=x-reach*sin(lane*.27)
    z=z-reach*cos(lane*.27)
    local px=mix(lane*3.48+x,lane*(math.abs(lane)==2 and 1.4 or 1.6),fold)
    local py=mix(4.4+y-.36*nod,2.65,fold)
    local pz=mix(z,math.abs(lane)==2 and -1.8 or 0,fold)
    x,y,z=blend(gather,p.x,p.y,p.z,px,py,pz)
    return s.stageX+s.rightX*x-s.rightZ*z,s.stageY+y,s.stageZ+s.rightZ*x+s.rightX*z
end
return M
