-- Colour is a property of the unsaved emitter. A palette is evaluated once
-- at a song boundary. Movement uses the original slot numbers throughout.
local M={}
local function lamp(id) return '037c04d6-6ef8-4e97-95b9-64e05e236a'..id end
local pink,white=lamp('45'),lamp('46')
local red,amber,yellow,green,cyan,blue,violet=
    lamp('50'),lamp('51'),lamp('52'),lamp('53'),lamp('54'),lamp('55'),lamp('56')
local prism={red,amber,yellow,green,cyan,blue,violet}
M.white,M.pink=white,pink

function M.original(i) return i%2==1 and pink or white end

-- One ruby, two sapphires, a row of pearls and a gold frame.
-- Reuse enough white lights for the curtain call's existing paint budget.
function M.pearls(n) return n==18 and 4 or math.floor(n*.30) end
local function jewel(i,n)
    local k=math.floor((i+1)/2)
    if k<=2 then return red end
    if k==3 then return blue end
    if k>n/2-M.pearls(n/2) then return white end
    return yellow
end
local answers={amber,red,amber,yellow,green,cyan,blue,violet,pink,white}
local function borrowed(i,n)
    if i==1 then return amber end
    local m=n/2
    local shell=n==60 and 20 or 13
    if i<=m then
        local eye=n==60 and 22 or 12
        if i==eye or i==eye+1 then return yellow end
        if i>eye+3 then return i%2==0 and amber or red end
        return red
    elseif i==m+1 then return green
    elseif i<=m+shell then
        local joint=i-m-(n==60 and 8 or 7)
        return joint<=0 and blue or joint<=6 and violet or green
    elseif i<=m+shell+math.floor((n-m-shell)*.61) then return i%2==0 and amber or red end
    return green
end
local function colour(song,i,n)
    local k=math.floor((i+1)/2)
    local left=i%2==1
    if song==1 then return answers[i] or white
    elseif song==2 then return left and cyan or yellow
    elseif song==3 then return left and violet or white
    elseif song==4 then return left and violet or blue
    elseif song==5 then return left and amber or cyan
    elseif song==6 then return left and violet or cyan
    elseif song==16 then return borrowed(i,n)
    elseif song==7 then
        -- Six identical petals. White tips, violet shoulders, blue base.
        local j=(i-1)%6
        if j==0 or j==5 then return white end
        return (j==1 or j==4) and violet or blue
    elseif song==8 then
        if k<=3 then return white end
        if k==4 or k==5 or k==19 then return yellow end
        if k>=20 then return left and amber or cyan end
        return prism[1+math.floor((k-6)*7/13)]
    elseif song==9 then
        return left and blue or red
    elseif song==10 then
        if k==2 then return yellow end
        if k==14 or k==15 then return white end
        if k==1 or k==19 or k==13 or k==17 or k==27 or k==29 then return amber end
        return red
    elseif song==11 then
        return left and cyan or blue
    elseif song==12 then
        return k%4==0 and yellow or left and red or pink
    elseif song==13 or song==14 then
        if i<=2 then return M.original(i) end
        return left and amber or yellow
    elseif song==15 and n>=35 then
        return jewel(i,n)
    end
    return M.original(i)
end
function M.answers(i) return answers[i] end
function M.plan(song,n)
    local plan={}
    for i=1,n do plan[i]=colour(song,i,n) end
    return plan
end

-- The rank order is head, shoulders, hands, optional chest, legs, feet.
function M.limb(rank,count)
    return rank==0 or rank==3 or rank==4 or rank>=count-2
end
return M
