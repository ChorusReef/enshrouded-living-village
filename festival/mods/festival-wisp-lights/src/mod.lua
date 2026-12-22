if not loader.features.patch then return end
if game.version ~= '1317040|^/game38/branches/release_1.0|2026-12-02T16:26:28.209992Z' and
   game.version ~= '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z' then
    print('[Living Village] Festival Wisp Lights is inactive on game data ' .. tostring(game.version))
    return
end

-- Use one silent Willow effect for the whole palette. Frost has no colour
-- parameters. Only the new templates receive overrides, never the shared VFX.
local templates='keen::ecs::TemplateResource'
local source=assert(game.assets.get_resource('ae638eeb-66af-4b26-a6e5-93a3a3d4c281',templates)).data
local effect='a79a95b9-4134-4fb1-926a-a6dccd9520e6'
local vfx=assert(game.assets.get_resource(effect,'keen::VfxResource')).data
assert(vfx.emitterCount==8 and #vfx.sounds==0)
local prefix='037c04d6-6ef8-4e97-95b9-64e05e236a'
-- Suffix, name, red, green, blue. Colour channels are bytes, not floats.
local palette={
    {'45','Pink',  255, 35,161},
    {'46','White', 255,255,255},
    {'50','Red',   255,  0,  0},
    {'51','Amber', 255,107,  0},
    {'52','Yellow',255,239,  0},
    {'53','Green',   0,255, 54},
    {'54','Cyan',    0,245,255},
    {'55','Blue',   23, 64,255},
    {'56','Violet',166,  0,255},
}

-- Validate the complete native colour layout before creating any resource.
-- keen::VfxEffectParameterColor uses a four-byte keen::Color. Its ranges
-- are byte offsets into a zero-based block of 16 words, exposed 1-based in Lua.
local slots={[0]=1342247705,[28]=1291914848,[36]=1325470086}
local count=0
for _,p in ipairs(vfx.parameters) do
    if p.typeId.value==1392743968 then
        local range=p.dataRange
        assert(range.count==4 and slots[range.start]==p.nameHash.value)
        slots[range.start]=nil
        count=count+1
    end
end
assert(count==3)
for _,row in ipairs(palette) do
    assert(not game.assets.get_resource(prefix..row[1],templates))
end

local keep={CurrentTransform=true,RenderTransform=true,DoNotSave=true,VfxComponent=true,
    VfxComponentResource=true,VfxParametersTemplateComponent=true}
for _,row in ipairs(palette) do
    local id=prefix..row[1]
    local display=game.assets.create_resource(source,templates,id,0).data
    display.name='Festival_WispLight_'..row[2]
    local words
    for i=#display.components,1,-1 do
        local c=display.components[i]
        local name=tostring(c.type):match('([^:]+)$')
        if not keep[name] then table.remove(display.components,i)
        elseif name=='VfxComponentResource' then
            assert(tostring(c.value.vfx)==effect)
        elseif name=='VfxParametersTemplateComponent' then
            words=c.value.parameters.data
        end
    end
    assert(#display.components==6 and words and #words==16)
    assert(words[1]==0xffff0091 and words[8]==0xffff00ff and words[10]==0xfff30072)
    -- Match native Fireworks packing (opaque red is 0xff0000ff). Give
    -- every exposed channel the same hue, preserving all other parameters.
    local rgba=0xff000000+row[3]+256*row[4]+65536*row[5]
    words[1],words[8],words[10]=rgba,rgba,rgba
    table.insert(display.components,{type='keen::ecs::LocaTagComponent',value={locaTag=id}})
end

print('[Living Village] Festival Wisp Lights content ready (9 colours)')
