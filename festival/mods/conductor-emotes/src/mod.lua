if not loader.features.patch then return end
if game.version ~= '1317040|^/game38/branches/release_1.0|2026-12-02T16:26:28.209992Z' and
   game.version ~= '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z' then
    print('[Living Village] Festival Conductors is inactive on game data ' .. tostring(game.version))
    return
end

local graphs = 'keen::anim_graph::runtime_graph::AnimationGraphResource2_0'
local templates = 'keen::ecs::TemplateResource'
local stock = '402df515-5965-4b01-a17b-17d482a91af4'
local custom = '037c04d6-6ef8-4e97-95b9-64e05e236a41'
local source = assert(game.assets.get_resource('21319e83-5087-4fff-8795-22997843649e', graphs)).data
local resident = assert(game.assets.get_resource(stock, graphs)).data
assert(source.hierarchy == resident.hierarchy and not game.assets.get_resource(custom, graphs))
local graph = game.assets.create_resource(resident, graphs, custom, 0).data
local function nodes(g)
    local result = {}
    for _, definition in ipairs(g.nodeDefinitions) do result[definition.value.id.value] = definition end
    return result
end
local player_nodes, resident_nodes = nodes(source), nodes(graph)
local from = assert(player_nodes[1812096055]).value
local main = assert(resident_nodes[518392361]).value
assert(from.debugName == 'SM_Emotes_FB' and main.debugName == 'Main')
local wanted = {Emote_Victory={171397808,false}, Emote_Dance={3410863410,true}}
local count = 0
for i = 1, from.numGlobalTransitions do
    local tr = from.globalTransitions[i]
    local state = player_nodes[tr.toState.value]
    local spec = wanted[state.value.debugName]
    if spec then
        local gate = assert(player_nodes[tr.conditionNode.value])
        local pose = assert(player_nodes[state.value.poseResult.value])
        local clip = assert(player_nodes[pose.value.input.value])
        assert(gate.value.type == 'IdParameterEqualsConstant' and gate.value.parameterHash.value == 1563163402)
        assert(gate.value.value.value == spec[1] and pose.value.type == 'PoseResult')
        assert(clip.value.type == 'SampleAnimationClip' and clip.value.loop == spec[2])
        assert(clip.value.progressionPin.value == 0 and not clip.value.speedController.useInputId)
        assert(not clip.value.speedController.rawValueController.exposeAsPin)
        for _, def in ipairs({gate,state,pose,clip}) do
            assert(not resident_nodes[def.value.id.value], 'Conductor node ID collision')
            table.insert(graph.nodeDefinitions, def)
            resident_nodes[def.value.id.value] = graph.nodeDefinitions[#graph.nodeDefinitions]
        end
        resident_nodes[state.value.id.value].value.parentStateMachineId.value = main.id.value
        table.insert(main.states,{value=state.value.id.value})
        assert(main.numGlobalTransitions < #main.globalTransitions)
        main.numGlobalTransitions = main.numGlobalTransitions + 1
        main.globalTransitions[main.numGlobalTransitions] = tr
        table.insert(graph.usedInputIds.parameterIds,{value=spec[1]})
        wanted[state.value.debugName] = nil
        count = count + 1
    end
end
assert(count == 2)
-- Sample the grounded departure pose partway through its wind-up. Particles
-- have their own clock. The pose never executes the travel actor sequence.
local travel = assert(player_nodes[2062130681]).value
assert(travel.debugName == 'SM_Teleport_FullBody')
local cast = assert(player_nodes[3944753991])
local pose = assert(player_nodes[cast.value.poseResult.value])
local select = assert(player_nodes[pose.value.input.value]).value
local sample = assert(player_nodes[select.inputPoses[1].value])
assert(cast.value.debugName=='Teleport_Start' and select.type=='SelectPoseByParameterId')
assert(sample.value.animation=='896bb0c8-a7e3-4e68-ab30-c6d8c6fed557' and not sample.value.hasSequences)
local tr
for i=1,travel.numGlobalTransitions do
    if travel.globalTransitions[i].toState.value==cast.value.id.value then tr=travel.globalTransitions[i] end
end
assert(tr and main.numGlobalTransitions<#main.globalTransitions)
local gate=assert(player_nodes[tr.conditionNode.value])
assert(gate.value.values[1].value==1015561533)
local function importNode(def,id)
    assert(not resident_nodes[id])
    table.insert(graph.nodeDefinitions,def)
    local imported=graph.nodeDefinitions[#graph.nodeDefinitions]
    imported.value.id.value=id
    resident_nodes[id]=imported
    return imported.value
end
local phase=importNode(assert(player_nodes[1460006297]),1043877991)
assert(phase.type=='FloatConstant')
phase.value=0.62
local held=importNode(sample,sample.value.id.value)
held.progressionPin.value=phase.id.value
held.sendEvents=false
local output=importNode(pose,pose.value.id.value)
output.input.value=held.id.value
local state=importNode(cast,cast.value.id.value)
state.parentStateMachineId.value=main.id.value
importNode(gate,gate.value.id.value)
table.insert(main.states,{value=state.id.value})
main.numGlobalTransitions=main.numGlobalTransitions+1
main.globalTransitions[main.numGlobalTransitions]=tr
table.insert(graph.usedInputIds.parameterIds,{value=1015561533})

local teleport=assert(game.assets.get_resource('00cce932-b110-42c5-95b5-a33b13b90659','keen::actor::ActorSequenceResource')).data
local base=assert(game.assets.get_resource('9852b802-6210-4122-82f6-d2bf5e0c277a',templates)).data
local lights={
    ['d55cba5e-fd51-4095-9c74-685e64328322']='037c04d6-6ef8-4e97-95b9-64e05e236a42',
    ['170b902c-e4bf-4820-896c-78683a612efe']='037c04d6-6ef8-4e97-95b9-64e05e236a43',
}
local built=0
for _,event in ipairs(teleport.subSequences[1].events) do
    if event.type=='keen::VfxNotifierEvent' and lights[event.value.vfx] then
        local e=event.value
        assert(e.slot=='Root' and e.attach and e.hasVfxParameters)
        assert(#game.assets.get_resource(e.vfx,'keen::VfxResource').data.sounds==0)
        local id=lights[e.vfx]
        assert(not game.assets.get_resource(id,templates))
        local fx=game.assets.create_resource(base,templates,id,0).data
        fx.name='Festival_AltarLight_'..tostring(built+1)
        for _,c in ipairs(fx.components) do
            if c.type=='keen::ecs::VfxComponentResource' then c.value.vfx=e.vfx end
            if c.type=='keen::ecs::VfxParametersTemplateComponent' then
                c.value.parameters=e.vfxParameters.parameters
                c.value.vfxResourceReferences=e.vfxParameters.resourceReferences
            end
            if c.type=='keen::ecs::LifeTime' then c.value.lifeTime.value=20000000000 end
            assert(not tostring(c.type):find('Audio'))
        end
        table.insert(fx.components,{type='keen::ecs::LocaTagComponent',value={locaTag=id}})
        lights[e.vfx]=nil
        built=built+1
    end
end
assert(built==2)
-- The game's red barrel detonates when removed. The conductor needs the model
-- alone, with a temporary lifetime and no destruction, damage or spawn events.
local barrelId='037c04d6-6ef8-4e97-95b9-64e05e236a44'
local original=assert(game.assets.get_resource('e95379d4-82a5-47ee-8a95-a52fdac8f2a0',templates)).data
assert(not game.assets.get_resource(barrelId,templates))
local barrel=game.assets.create_resource(original,templates,barrelId,0).data
barrel.name='Festival_Confetti_Barrel'
local visual={CurrentTransform=true,RenderTransform=true,ModelComponent=true,ModelRenderHint=true,ModelResource=true}
for i=#barrel.components,1,-1 do
    local name=tostring(barrel.components[i].type):match('([^:]+)$')
    if not visual[name] then table.remove(barrel.components,i) end
end
table.insert(barrel.components,{type='keen::ecs::StaticTransform',value={}})
table.insert(barrel.components,{type='keen::ecs::DoNotSave',value={}})
table.insert(barrel.components,{type='keen::ecs::LocaTagComponent',value={locaTag=barrelId}})
for _, id in ipairs({'877ab652-90f8-45da-8865-70e4e0fedc57','ff6cd2cf-b566-482c-ba14-075d1a918b3d'}) do
    local body = assert(game.assets.get_resource(id,templates)).data
    local bound = 0
    for _,c in ipairs(body.components) do
        if c.type == 'keen::ecs::AnimationGraphResourceComponent2' then
            assert(c.value.animationGraph == stock)
            c.value.animationGraph = custom
            bound = bound + 1
        end
    end
    assert(bound == 1)
end

print('[Living Village] Festival Conductors content ready')
