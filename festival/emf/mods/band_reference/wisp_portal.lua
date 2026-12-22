-- Track 06. The two shoulder lights wait until Chester enters his altar pose.
local M={}
local sin,cos,pi=math.sin,math.cos,math.pi
local function ease(t,a,b)
    local u=math.max(0,math.min(1,(t-a)/(b-a)))
    return u*u*(3-2*u)
end
local function mix(a,b,u) return a+(b-a)*u end

function M.cast(s,ring,seconds)
    local slots={}
    for colour=1,2 do
        local row={}
        local nearest,best=nil,math.huge
        local side=colour==1 and -1 or 1
        for i=colour,s.target,2 do
            local x,y,z=ring(s,i,seconds)
            local dx,dz=x-s.cx,z-s.cz
            local lateral=dx*s.rightX+dz*s.rightZ
            local d=(dx-side*.72*s.rightX)^2+(dz-side*.72*s.rightZ)^2+(y-s.cy-1.72)^2
            if d<best then nearest,best=i,d end
            row[#row+1]={i=i,x=lateral}
        end
        table.sort(row,function(a,b) return a.x<b.x or (a.x==b.x and a.i<b.i) end)
        local rank=0
        for _,p in ipairs(row) do
            local lead=p.i==nearest
            slots[p.i]={lead=lead,side=side,u=(rank+.5)/(#row-1)}
            if not lead then rank=rank+1 end
        end
    end
    return slots
end

function M.position(s,i,seconds,rx,ry,rz)
    local p=s.portalCast[i]
    local blend=ease(s.portalElapsed,0,2.8)
    if not p or blend==0 then return rx,ry,rz end
    local age=s.portalCue and (s.portalElapsed-s.portalCue) or -1
    local x,y,z
    if p.lead then
        -- Violet answers first. Frost follows the same rising current a moment later.
        local delay=p.side<0 and .10 or .58
        local up=ease(age,delay,delay+4.65)
        local back=ease(age,5.75+delay,9.05+delay)
        local angle=2*pi*(1.14*up+.58*back)
        local radius=.72+1.45*up*(1-back)+1.8*sin(pi*back)^2
        x=p.side*mix(radius*cos(angle),.72,back)
        y=1.72+8.65*up*(1-back)
        z=p.side*radius*sin(angle)*(1-back)
    else
        -- A pointed doorway curls upward into a standing spiral. If the
        -- summoning gesture is busy, the doorway still opens and closes.
        local u=p.u
        local lag=.98+1.42*u
        local rise=ease(age,lag,lag+2.65)
        local settle=ease(age,6.30+.6*u,9.65+.6*u)
        local tilt=rise*(1-settle)
        local arch=pi*u
        local theta=3.8*arch+(p.side>0 and pi or 0)+seconds*.43
        local gate=4.6+.8*cos(6*arch-seconds*1.25)
        x=mix(p.side*gate*sin(arch)*(1+.32*cos(arch)),-2.12*sin(theta),tilt)
        y=mix(7.1-4.83*cos(arch),2.24+8.41*u,tilt)+.68*sin(pi*tilt)
        z=mix(p.side*.87*cos(4*arch+seconds),1.89*cos(theta),tilt)
    end
    local wx=s.cx+s.rightX*x-s.rightZ*z
    local wz=s.cz+s.rightZ*x+s.rightX*z
    return mix(rx,wx,blend),mix(ry,s.cy+y,blend),mix(rz,wz,blend)
end
return M
