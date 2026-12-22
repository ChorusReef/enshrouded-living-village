if not loader.features.patch then return end
if game.version ~= '1317040|^/game38/branches/release_1.0|2026-12-02T16:26:28.209992Z' and
   game.version ~= '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z' then
    print('[Living Village] Festival Musicians is inactive on game data ' .. tostring(game.version))
    return
end

local graph_type = 'keen::anim_graph::runtime_graph::AnimationGraphResource2_0'
local template_type = 'keen::ecs::TemplateResource'
local resident_id = '402df515-5965-4b01-a17b-17d482a91af4'
local function festival_guid(suffix)
    return '037c04d6-6ef8-4e97-95b9-64e05e236a' .. suffix
end

local performers = {
    -- pose, resident, instrument visual, attachment, private graph/prop/tag suffixes
    {'Hangdrum', 'bfac95dd-ed74-4dc0-a252-c1c837f53fbb', '15aec888-1372-4748-adf1-90b6a3079ee3', 'HandR', '21','22','23'},
    {'Drum', 'cbd5d62a-6d98-4dd2-9191-9cf40d0439b7', 'eb54f016-a95a-4ad0-9456-f359add31d77', 'HandR', '24','25','26'},
    {'Flute', 'ac5e08e0-0bdb-4300-b7db-dad887c7f4c5', '28dfbc1b-fd78-4ae7-8176-b0cefacd1ac1', 'HandL', '27','28','29'},
    {'Harp', '27e2fb44-4975-4b61-988d-c7b4e16ed325', '2d4211a4-8188-4c69-8ced-dafaeae9f04c', 'HandR', '2a','2b','2c'},
}
local player = assert(game.assets.get_resource('21319e83-5087-4fff-8795-22997843649e', graph_type)).data
local residents = assert(game.assets.get_resource(resident_id, graph_type)).data
assert(player.hierarchy == residents.hierarchy, 'Handpan skeleton mismatch')
local function node(graph_data, id)
    for _, definition in ipairs(graph_data.nodeDefinitions) do
        if definition.value.id.value == id then return definition end
    end
end

for _, spec in ipairs(performers) do
    local pose, resident, visual = spec[1], spec[2], spec[3]
    local private_id = festival_guid(spec[5])
    assert(not game.assets.get_resource(private_id, graph_type), 'Festival graph already exists')
    local graph = game.assets.create_resource(residents, graph_type, private_id, 0).data

    local main = assert(node(graph, 518392361)).value
    local player_main = assert(node(player, 419671651)).value
    assert(main.debugName == 'Main' and main.numGlobalTransitions + 3 <= #main.globalTransitions)
    for _, name in ipairs({'Play_' .. pose .. '_Start', 'Play_' .. pose .. '_Loop', 'Play_' .. pose .. '_End'}) do
        local imported = 0
        for i = 1, player_main.numGlobalTransitions do
            local transition = player_main.globalTransitions[i]
            local state = assert(node(player, transition.toState.value)).value
            if state.debugName == name then
                local condition = assert(node(player, transition.conditionNode.value)).value
                local pose = assert(node(player, state.poseResult.value)).value
                local clip = assert(node(player, pose.input.value)).value
                assert(condition.type == 'IdParameterEqualsConstant' and condition.parameterHash.value == 1563163402)
                assert(clip.type == 'SampleAnimationClip' and clip.progressionPin.value == 0)
                assert(not clip.speedController.useInputId and not clip.speedController.rawValueController.exposeAsPin)
                for _, definition in ipairs({condition, state, pose, clip}) do
                    assert(not node(graph, definition.id.value), 'Festival graph node collision')
                    table.insert(graph.nodeDefinitions, node(player, definition.id.value))
                end
                assert(node(graph, state.id.value)).value.parentStateMachineId.value = main.id.value
                table.insert(main.states, {value = state.id.value})
                main.numGlobalTransitions = main.numGlobalTransitions + 1
                main.globalTransitions[main.numGlobalTransitions] = transition
                table.insert(graph.usedInputIds.parameterIds, {value = condition.value.value})
                imported = imported + 1
            end
        end
        assert(imported == 1, 'Missing or ambiguous instrument transition: ' .. name)
    end

    local performer = assert(game.assets.get_resource(resident, template_type)).data
    local bindings = 0
    for _, component in ipairs(performer.components) do
        if component.type == 'keen::ecs::AnimationGraphResourceComponent2' then
            assert(component.value.animationGraph == resident_id)
            component.value.animationGraph = private_id
            bindings = bindings + 1
        end
    end
    assert(bindings == 1, 'Expected one resident graph binding')

    local prop_id = festival_guid(spec[6])
    local prop_tag = festival_guid(spec[7])
    local instrument = assert(game.assets.get_resource(visual,template_type)).data
    assert(not game.assets.get_resource(prop_id,template_type))
    local prop = game.assets.create_resource(instrument,template_type,prop_id,0).data
    local unsaved, hand
    for _,component in ipairs(prop.components) do
        if component.type=='keen::ecs::DoNotSave' then unsaved=true end
        if component.type=='keen::ecs::SlotAttachment' then hand=tostring(component.value.attachmentSlot) end
    end
    assert(unsaved and hand==spec[4])
    prop.name='Festival_' .. pose
    table.insert(prop.components,{type='keen::ecs::LocaTagComponent',value={locaTag=prop_tag}})
end


-- The native seating task reserves each floor position for one performer.
-- Only Valory's visible chair is furniture. Floor marks last for one song session.
local floor_id = festival_guid('31')
local stone = assert(game.assets.get_resource('7275e6cf-6ff9-460c-a53f-287c2a157c4f', template_type)).data
assert(not game.assets.get_resource(floor_id, template_type))
local floor = game.assets.create_resource(stone, template_type, floor_id, 0).data
floor.name = 'Festival_Floor_Mark'
local keep = {ActiveNpcTarget=true, CurrentTransform=true, StaticTransform=true,
              RenderTransform=true, InteractionAttachment=true}
for i = #floor.components, 1, -1 do
    local c = floor.components[i]
    local name = tostring(c.type):match('([^:]+)$')
    if not keep[name] then
        table.remove(floor.components,i)
    elseif name == 'ActiveNpcTarget' then
        assert(c.value.setup.isSeating)
        c.value.targetOffset.localOffset.z=0
    elseif name == 'InteractionAttachment' then
        c.value.guestOffset.localOffset.z=0
    end
end
table.insert(floor.components,{type='keen::ecs::DoNotSave',value={}})

print('[Living Village] Festival Musicians content ready')
