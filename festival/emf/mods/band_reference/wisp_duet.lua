-- Track 05. Coordinates are lateral, vertical and depth from the band's front row.
local M={}
local sin,cos,pi=math.sin,math.cos,math.pi
local function ease(t,a,b)
    local u=math.max(0,math.min(1,(t-a)/(b-a)))
    return u*u*(3-2*u)
end
local function mix(a,b,u) return a+(b-a)*u end

-- Keep neighbouring lights on their own side when the rings dissolve.
-- Rank each colour separately, so every wing has both a lead and a partner.
function M.cast(s,ring,seconds)
    local cast={}
    for colour=1,2 do
        local order={}
        for i=colour,s.target,2 do
            local x,_,z=ring(s,i,seconds)
            order[#order+1]={i=i,leftRight=(x-s.stageX)*s.rightX+(z-s.stageZ)*s.rightZ}
        end
        table.sort(order,function(a,b)
            if a.leftRight==b.leftRight then return a.i<b.i end
            return a.leftRight<b.leftRight
        end)
        local half=math.floor(#order/2)
        for rank,point in ipairs(order) do
            local side=rank<=half and -1 or 1
            local wing=side<0 and half-rank or rank-half-1
            local phase=point.i*2.39996
            local role
            if wing==0 then
                role=((colour==1 and side<0) or (colour==2 and side>0)) and 'lead' or 'partner'
            end
            cast[point.i]={side=side,role=role,colour=colour,phase=phase,
                width=wing/math.max(1,(side<0 and half or #order-half)-1),
                along=(rank-.5+(colour==1 and -.20 or .20))/#order}
        end
    end
    return cast
end

function M.position(s,i,seconds,rx,ry,rz)
    local t=s.duetProgress
    local p=s.duetCast[i]
    if not p or t<=0 or t>=1 then return rx,ry,rz end
    local side,width=p.side,p.width
    -- Each bank has eight remaining lights per colour. Alternate their
    -- radii around a turning wheel while the two soloists trade places.
    local a=2*pi*(width+(p.colour-1)/16)+side*seconds*.30
    local radius=1.72+.75*sin(4*a+side*seconds*.6)
    local x=side*(7.07+radius*cos(a))
    local y=radius*sin(a)
    local z=(p.colour-1.5)*1.7+.58*cos(2*a)
    if p.role=='lead' then
        local late=side>0 and .018 or 0
        local peel=ease(t,.145+late,.315)
        local turn=2*pi*ease(t,.315,.515)
        x=side*mix(4.7,1.55*cos(turn),peel)
        y=side*mix(.48,1.42*sin(turn),peel)
        z=side*mix(.15,.36*sin(turn),peel)
        local handoff=ease(t,.515,.655)
        x=mix(x,side*5.08,handoff)
        y=mix(y,.35,handoff)+.48*sin(pi*handoff)
        z=mix(z,side*.24,handoff)
    elseif p.role=='partner' then
        x,y,z=side*5.48,-.42,side*.32
    end

    -- The four inner lights start a compass rose and draw in the wheels.
    local join=.65
    if p.role=='partner' then join=.675
    elseif not p.role then join=.692+.023*width end
    local open=ease(t,join,join+.118)
    local theta=2*pi*p.along+pi/2
    local r=4.61+1.68*cos(6*theta+8.5*(t-.88))
    x=mix(x,r*cos(theta),open)
    y=mix(y,1.12+.82*r*sin(theta),open)+side*.38*sin(pi*open)
    z=mix(z,(p.colour-1.5)*1.85+sin(3*theta),open)

    local wx=s.stageX+s.rightX*x-s.rightZ*z
    local wz=s.stageZ+s.rightZ*x+s.rightX*z
    local wy=s.stageY+6.7+y
    local delay=.018*width
    local weight=ease(t,delay,.13+delay)*(1-ease(t,.90+delay,1))
    return mix(rx,wx,weight),mix(ry,wy,weight),mix(rz,wz,weight)
end
return M
