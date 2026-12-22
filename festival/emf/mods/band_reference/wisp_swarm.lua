-- The overture. One light scouts the chair's two spectator arcs. Nine
-- colours answer it from approximate shoulder height, without an NPC order.
local M={}
local sin,cos,pi=math.sin,math.cos,math.pi
local function ease(t,a,b)
    local v=math.max(0,math.min(1,(t-a)/(b-a)))
    return v*v*(3-2*v)
end
function M.count(t)
    if t<6.2 then return 1 end
    if t<11 then return math.min(10,2+math.floor((t-6.2)/.29)) end
    return 12
end
function M.open(s,i,x,y,z)
    local t=s.scoreSeconds
    if t>=15 then return x,y,z end
    local sign=s.audienceSign or -1
    local h=s.chesterHand or {x=1.4,y=1.76,z=1.3}
    local a,b,c=h.x,h.y,h.z
    if i==1 then
        local lead=ease(t,.05,1.68)
        local u=math.max(0,t-1.24)
        local phase=2*pi*u/5.74
        a=a*(1-lead)+6.48*sin(phase)*lead
        b=b+(2+.49*sin(phase*2))*lead
        c=c*(1-lead)+sign*(3.28-3.92*cos(phase))*lead
    elseif i<11 then
        local k=i-6
        local v=ease(t,6.2+(i-2)*.29,9.9+(i-2)*.26)
        a,b,c=k*(1.63-.55*v),2.1+v*(4.6+.75*cos(k*.9)),sign*(5.75-.132*k*k-3.14*v)
    else
        a,b,c=i==11 and -1 or 1,7.1,.4
    end
    local q=ease(t,i==1 and 6.9 or 10.5,14.9)
    return a+(x-a)*q,b+(y-b)*q,c+(z-c)*q
end
return M
