-- Unwind Chester's raised spiral into three inclined orbits above Valory.
local M={}
local pi,sin,cos=math.pi,math.sin,math.cos
local function ease(t,a,b)
    local u=math.min(1,math.max(0,(t-a)/(b-a)))
    return u*u*(3-2*u)
end
local function mix(a,b,u) return a+(b-a)*u end
local function arc(a,b) return (b-a+pi)%(2*pi)-pi end
local radius={3.55,6.35,8.95}
local speed={.29,.193,.126}
local slope={.18,.26,.34}

function M.open(s,position,seconds)
    local cast,others={},{}
    local core,rim
    for i,p in ipairs(s.portalCast) do
        local x,y,z=position(s,i,seconds)
        local dx,dz=x-s.cx,z-s.cz
        local lateral=dx*s.rightX+dz*s.rightZ
        local depth=-dx*s.rightZ+dz*s.rightX
        local entry={i=i,height=y-s.cy,angle=(math.atan2 or math.atan)(depth,lateral),
            radius=math.sqrt(lateral*lateral+depth*depth)}
        cast[i]=entry
        if not p.lead then others[#others+1]=entry
        elseif p.side<0 then core=entry else rim=entry end
    end
    -- Keep the two shoulder lights. Lower turns open first and become the inner disk.
    table.sort(others,function(a,b) return a.height<b.height or (a.height==b.height and a.i<b.i) end)
    local groups={{},{},{}}
    for n,p in ipairs(others) do
        local lane=n<=7 and 1 or n<=19 and 2 or 3
        table.insert(groups[lane],p)
    end
    table.insert(groups[1],core);table.insert(groups[3],rim)
    for lane,group in ipairs(groups) do
        table.sort(group,function(a,b) return a.angle<b.angle or (a.angle==b.angle and a.i<b.i) end)
        local anchor=1
        for j,p in ipairs(group) do if p==core or p==rim then anchor=j end end
        -- At the exchange, the two marked slots approach the audience on the same flank.
        local angle=lane==2 and -.7 or (lane==1 and .12 or .52)-speed[lane]*9
        for j,p in ipairs(group) do
            p.lane,p.phase=lane,angle+(j-anchor)*2*pi/#group
        end
    end
    core.partner,rim.partner=rim,core
    return cast
end

local function orbit(p,t)
    local k=p.lane
    local a=p.phase+speed[k]*t
    -- Unequal radii and inclinations keep the centre open in the audience view.
    local r=radius[k]*(1+.055*sin(2*a+.8*k))
    return a,r,7.35+r*(slope[k]*sin(a)+(.08+.045*k)*cos(a))+.14*cos(2*a+k)
end
function M.position(s,i,t)
    local p=s.galaxy[i]
    local angle,r,h=orbit(p,t)
    if p.partner then
        local swap=ease(t,9,14.6)
        local a2,r2,h2=orbit(p.partner,t)
        local bow=sin(pi*swap)*(p.lane==1 and 1 or -1)
        -- Take the short arc measured at departure, even if the slots lap each other later.
        local initial=arc(p.phase+speed[p.lane]*9,p.partner.phase+speed[p.partner.lane]*9)
        angle=angle+(initial+(speed[p.partner.lane]-speed[p.lane])*(t-9))*swap
        r=mix(r,r2,swap)
        h=mix(h,h2,swap)+2.25*bow
    end
    local delay=.21*(p.lane-1)+.08*(1+sin(p.angle))
    local spread=ease(t,delay,5.65+delay)
    local initial=arc(p.angle,p.phase)
    local theta=p.angle+(initial+(angle-p.phase))*spread
    local distance=mix(p.radius,r,spread)
    local x=cos(theta)*distance
    local z=sin(theta)*distance
    local cx=mix(s.cx,s.stageX,spread)
    local cz=mix(s.cz,s.stageZ,spread)
    return cx+s.rightX*x-s.rightZ*z,mix(s.cy+p.height,s.stageY+h,spread),
        cz+s.rightZ*x+s.rightX*z
end
return M
