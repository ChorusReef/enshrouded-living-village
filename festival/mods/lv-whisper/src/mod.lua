-- Living Village | Chorus Reef Productions | 0BSD
-- Whisper's original suit artwork is CC0. The game supplies the geometry,
-- animation graph, item definitions and staff icon on the player's machine.
if not loader.features.patch then return end
local previous = game.version == '1317040|^/game38/branches/release_1.0|2026-12-02T16:26:28.209992Z'
if not previous and game.version ~= '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z' then
    print('[Living Village] Whisper is inactive on game data ' .. tostring(game.version))
    return
end

local TEMPLATE = 'keen::ecs::TemplateResource'
local ITEM = 'keen::ItemInfo'
local ICON = 'keen::UiTextureResource'
local MODEL = 'keen::RenderModel'
local MATERIAL = 'keen::RenderMaterialResource'
local ZERO = '00000000-0000-0000-0000-000000000000'
local function guid(suffix) return '890edf43-4fe6-4afd-914f-ea9deace' .. suffix end
local function id(ref) return {value = game.guid.hash(ref)} end
local actor, staff, presetRef = guid('3a02'), guid('3a03'), guid('2a10')
-- Older installations could provide the same identity. Two registrations
-- would also conflict on the preset, the icon and old saved equipment IDs.
if loader.has_mod('whisper-resident') or (previous and loader.has_mod('village-residents'))
    or game.assets.get_resource(actor, TEMPLATE) then
    print('[Living Village] An existing provider is handling Whisper')
    return
end
local function collection(kind)
    local resources = game.assets.get_resources_by_type('keen::' .. kind)
    assert(#resources == 1, 'Expected one ' .. kind)
    return resources[1].data
end
local function read(ref, kind)
    return assert(game.assets.get_resource(ref, kind), 'Missing ' .. kind .. ' ' .. ref).data
end
local function copy(kind, source, dest)
    assert(not game.assets.get_resource(dest, kind), 'Duplicate ' .. kind .. ' ' .. dest)
    return game.assets.create_resource(read(source, kind), kind, dest, 0).data
end
local function append(array, value)
    table.insert(array, value)
    return array[#array]
end
local function insert_sorted(array, key, value, key_of)
    local lo, hi = 1, #array + 1
    while lo < hi do
        local mid = math.floor((lo + hi) / 2)
        local current = key_of(array[mid])
        assert(current ~= key, 'Duplicate Whisper entry')
        if current < key then lo = mid + 1 else hi = mid end
    end
    table.insert(array, lo, value)
end
local catalog = collection('CharacterPresetCollection')
local registry = collection('ItemRegistryResource')
local residents = collection('NpcCollection').npcs
local hannah = 'ac5e08e0-0bdb-4300-b7db-dad887c7f4c5'
local placement = '7ff83086-1c4f-4bb1-8d7d-9c0e426fbd6b'
local donor, face, skin
for _, entry in ipairs(residents) do
    assert(entry.id.value ~= id(actor).value, 'Whisper already registered')
    if entry.id.value == game.guid.hash(hannah) then donor = entry end
end
for _, entry in ipairs(catalog.presets) do
    assert(entry.presetId.value ~= id(presetRef).value, 'Duplicate Whisper preset')
    if entry.presetId.value == 2914190431 then face = entry end
end
for _, entry in ipairs(catalog.colors) do
    assert(entry.colorPresetId.value ~= id(guid('3a10')).value, 'Duplicate Whisper palette')
    if entry.colorPresetId.value == 3357882096 then skin = entry end
end
assert(face and skin and face.head.value == 1851136242 and face.beard.value == 0, 'Face donor changed')
assert(donor and donor.workshopId.value == 0 and tostring(donor.itemRef) == placement
    and tostring(read(placement, ITEM).equipment.placedEntity) == hannah, 'Placement donor changed')

-- Both an ItemInfo and a same-GUID UI texture are required, including for
-- pieces that are never offered as recipes. Leave the source item intact.
local function item(source, dest, name)
    local entry = copy(ITEM, source, dest)
    entry.itemId, entry.objectId, entry.debugName = id(dest), dest, name
    copy(ICON, source, dest)
    table.insert(registry.itemRefs, dest)
    table.insert(registry.dbgNames, name)
    return entry
end

-- One private material for six sections of the installed female model.
-- Each original, opaque map includes its mip chain and its streaming tail.
local stockSurface = '6b6b96f0-d6d6-4598-93f3-d5ab31455f14'
local surface = copy(MATERIAL, stockSurface, guid('4e01'))
surface.debugName = 'Whisper_CharcoalGold_BodySuit'
local maps = {
    [20]  = {'albedo',     5592432, 1392},
    [28]  = {'normal',     5592432, 1392},
    [44]  = {'properties', 2796216, 2744},
    [112] = {'skin-mask',  2796216, 2744},
}
for _, image in ipairs(surface.images) do
    local map = maps[image.dataOffset]
    if map then
        local texture = image.texture
        assert(texture.width == 2048 and texture.height == 2048 and texture.levelCount == 12
            and texture.content.hash.size == map[2] and texture.mipTailContent.hash.size == map[3],
            'Unexpected suit texture layout')
        local stem = 'bodysuit-' .. map[1]
        local function set_content(slot, suffix, expected)
            slot.hash = game.assets.create_content(io.read('assets/' .. stem .. suffix))
            assert(slot.hash.size == expected, 'Unexpected suit map size')
            slot.sortKey = slot.hash.hash2
        end
        set_content(texture.content, '.bin', map[2])
        set_content(texture.mipTailContent, '-tail.bin', map[3])
        texture.debugName = 'Whisper_' .. stem
        maps[image.dataOffset] = nil
    end
end
assert(next(maps) == nil, 'Incomplete suit material')

append(catalog.colors, skin).colorPresetId = id(guid('3a10'))
local preset = append(catalog.presets, face)
preset.presetId = id(presetRef)
preset.references.isPlayerCustomizationOption = false
local function assign(field, ref, key)
    preset.references[field] = ref
    preset[key or field] = ref == ZERO and {value = 0} or id(ref)
end
assign('hair', '6c136835-861d-414f-b2c0-cf2eb84d879c')
assign('voicePackId', '7df689aa-916a-4bd4-8f0e-44faa55b5991')
assign('hairColor', 'a98e244a-dc93-40cd-9532-69ecffd48ba2', 'hairColorPresetId')
assign('beardColor', 'a98e244a-dc93-40cd-9532-69ecffd48ba2', 'beardColorPresetId')
assign('eyeColorReference', '2a794105-eb5f-4f7f-b94b-ede0b193f159', 'eyeColorPresetId')
assign('skinColorReference', guid('3a10'), 'skinColorPresetId')
assert(preset.hair.value == 88232603 and preset.eyeBrowColorPresetId.value == 447622887
    and preset.voicePackId.value == 1773411200 and preset.eyeColorPresetId.value == 1236241931
    and preset.hairColorPresetId.value == 2593349132, 'Whisper palette mismatch')
local sections = {
    {'collar',    'e7791ac1-75f9-449f-85b2-759af2692773'},
    {'chest',     '16dafa21-38c0-403a-a788-8a95c26d135c'},
    {'waist',     'f48fb353-a975-4ffc-bf92-82863e4cc383'},
    {'crotch',    'bb2170f4-b9a8-4a0d-8e7e-fa626dbcdb24'},
    {'upperLegs', '28a383fa-3548-4edc-aaca-a21975952bab'},
    {'lowerLegs', 'a0291c61-4892-4f09-b5a0-7e0ab108f5ec'},
}
for index, row in ipairs(sections) do
    local field, original = row[1], row[2]
    local modelRef, pieceRef = guid('4d0' .. index), guid('4c0' .. index)
    local name = 'Whisper_BodySuit_' .. field
    local mesh = copy(MODEL, original, modelRef)
    mesh.debugName = name
    assert(#mesh.materials > 0, 'Missing suit material')
    for _, slot in ipairs(mesh.materials) do
        assert(tostring(slot.material) == stockSurface, 'Unexpected source surface')
        slot.material = guid('4e01')
    end
    local equip = item(tostring(preset.references[field]), pieceRef, name).equipment
    local found = false
    for _, variant in ipairs(equip.visualModels) do
        if tostring(variant.model) == original then
            variant.model = modelRef
            found = true
        end
    end
    assert(found, 'Missing fitted section ' .. field)
    equip.visualModel = modelRef
    assign(field, pieceRef)
end
local gloves = item('c171136c-74bc-4aef-8e64-9998ba292638', guid('4c11'), 'Whisper_CharcoalBronze_Sage')
local dye = gloves.itemColorCombinationSetup
assert(dye.isSet, 'Sage glove dye unavailable')
dye.color0, dye.color1, dye.color2 = 4282480552, 4280952102, 4282480552
local leggings = item('c8aef83a-a33a-4e18-99ee-662eb9e9dd74', guid('4c12'), 'Whisper_BodySuit_Leggings')
-- An empty lower-body slot would let starter trousers cover the suit.
assert(#leggings.equipment.visualModels == 0 and #leggings.equipment.hideMask == 1
    and tostring(leggings.equipment.hideMask[1]) == 'BodyPart_Crotch', 'Legging fit changed')
leggings.equipment.visualModel = guid('4d04')
local boots = '4a83d13f-3308-47a2-acb7-6f5e4b7ff25e'
assign('armourHead', ZERO)
assign('armourUpperBody', ZERO)
assign('armourLowerBody', guid('4c12'))
assign('armourArms', guid('4c11'))
assign('armourFeet', boots)

-- Already placed residents may remember the first four outfit IDs instead
-- of taking the fresh preset. Resolve both paths to the same appearance.
local legacy = {
    {'e1425709-b0b9-4ef9-8c6e-aa8e20c195b5', 'Armour_UpperBody'},
    {'3ce9d5af-ac68-42b2-b7f9-cafef27f1afa', 'Armour_LowerBody', leggings},
    {'e80bb892-4bbd-4101-96d0-5934f5518796', 'Armour_Arms', gloves},
    {'7271b95e-65fb-427f-b173-f2e9dbc2600f', 'Armour_Feet', read(boots, ITEM)},
}
for index, row in ipairs(legacy) do
    local original, slot, current = row[1], row[2], row[3]
    local old = item(original, guid('3b0' .. index), 'Whisper_CharcoalBronze_' .. read(original, ITEM).debugName)
    assert(tostring(old.equipment.slot) == slot, 'Unexpected saved slot')
    if current then
        assert(tostring(current.equipment.slot) == slot, 'Mismatched saved slot')
        old.equipment = current.equipment
        old.itemColorCombinationSetup = current.itemColorCombinationSetup
    else
        local equip = old.equipment
        equip.visualModel, equip.visualModels = guid('4d02'), {}
        equip.hideMask, equip.disableMask, equip.blendShapeMask = {'BodyPart_Chest'}, {}, {}
        local plain = old.itemColorCombinationSetup
        plain.isSet = false
        plain.color0, plain.color1, plain.color2 = 4294967295, 4294967295, 4294967295
    end
end

-- Keep the native schedule, movement and bed handling. Never inherit
-- Hannah's musician graph, wardrobe choice, quest operations or dialogue.
local template = copy(TEMPLATE, hannah, actor)
template.name = 'Whisper_Resident'
local parts = {}
for _, component in ipairs(template.components) do parts[component.type] = component.value end
parts['keen::ecs::AnimationGraphResourceComponent2'].animationGraph = '402df515-5965-4b01-a17b-17d482a91af4'
parts['keen::ecs::ActiveNpcState'].npcId = id(actor)
parts['keen::ecs::EntityTagContainer'].tags[1].tag = guid('3a09')
local setup = parts['keen::ecs::CharacterSetup']
setup.presetId, setup.voicePackId = id(presetRef), preset.voicePackId
setup.gender, setup.useNewProportions = 'Female', true
setup.hair, setup.beard = preset.hair, preset.beard
setup.hairColorId, setup.beardColorId = preset.hairColorPresetId, preset.beardColorPresetId
setup.skinColor, setup.eyeColor = preset.skinColorPresetId, preset.eyeColorPresetId
setup.eyeBrowColor = preset.eyeBrowColorPresetId

local function available()
    return {knowledgeOrQueryId = {value = 0}, type = 'Extern', compareOperator = 'GreaterThan',
        compareValue = 0, isExplicitPlayerKnowledgeQuery = false}
end
local function line(suffix, source, wake)
    return {optionId = id(guid(suffix)), bodyTexts = {id(guid(suffix))}, voiceovers = {ZERO},
        overrideSequence = source.overrideSequence, sequence = source.sequence, isWakeup = wake,
        knowledgeRequirement = available(), knowledgeUnlockOperations = {}, uiHintType = 'None',
        dialogStartAction = 'None', dialogEndAction = 'None'}
end
local talk = parts['keen::ecs::NpcDialog']
local dialog = talk.dialogResource
local wake, greeting
for _, source in ipairs(dialog.initLines) do
    if source.isWakeup then wake = source elseif not greeting then greeting = source end
end
talk.dialog = guid('3a05')
dialog.headline = id(guid('3a04'))
dialog.initLines = {line('3a06', wake, true), line('3a07', greeting, false)}
dialog.farewellLines = {line('3a08', dialog.farewellLines[1])}
dialog.transitionLines, dialog.dialogOptions = {}, {}

local summon = item(placement, staff, 'NPC_Whisper_Resident')
summon.name, summon.description, summon.equipment.placedEntity = guid('3a04'), guid('3a11'), actor
read(staff, ICON).debugName = 'Whisper_Resident_icon'
local npc = append(residents, donor)
npc.id, npc.name, npc.debugName = id(actor), id(summon.name), template.name
npc.itemId, npc.itemRef = id(staff), staff
npc.characterPresetReference, npc.characterPresetId = presetRef, id(presetRef)
npc.unlockRequirement = available()
insert_sorted(collection('ecs::TemplateCollectionResource').templates, actor, actor, tostring)

-- A local name changes only the two English strings. Keep every identifier
-- stable so a placed resident and her original equipment still resolve.
local function display_name()
    if not io.is_file('name.txt') then return 'Whisper' end
    local ok, text = pcall(io.read_to_string, 'name.txt')
    if ok and type(text) == 'string' and #text <= 256 then
        if text:sub(1, 3) == '\239\187\191' then text = text:sub(4) end
        local name = text:match('^%s*(.-)%s*$')
        local count = utf8.len(name)
        if count and count >= 1 and count <= 32 and not name:find('[%c<>{}]') then
            return name
        end
    end
    print('[Living Village] Invalid lv-whisper/name.txt. Using Whisper.')
    return 'Whisper'
end
local name = display_name()
local strings = {
    {'3a04', name}, {'3a11', 'Summon ' .. name .. ' to your village.'},
    {'3a06', 'Good morning.'}, {'3a07', 'Hello.'}, {'3a08', 'Farewell.'},
}
local locales = collection('LocaTagCollectionResource')
local destinations = {locales.keenglishData}
for _, language in ipairs(locales.languages) do
    if tostring(language.language) == 'En_Us' then table.insert(destinations, language.data) end
end
assert(#destinations == 2, 'Missing English dictionary')
for _, destination in ipairs(destinations) do
    local blob = assert(game.assets.get_content(game.guid.from_content_hash(destination.hash)))
    local dictionary = 'keen::LocaTagCollectionResourceData'
    local data = blob:read_data():read_resource(dictionary)
    for _, row in ipairs(strings) do
        local key = id(guid(row[1]))
        insert_sorted(data.tags, key.value, {id = key, text = row[2], arguments = {}, genericArguments = 0},
            function(tag) return tag.id.value end)
    end
    local encoded = buffer.create()
    encoded:write_resource(dictionary, data)
    destination.hash = game.assets.create_content(encoded)
end
print('[Living Village] Whisper registered with her fixed outfit and Summoning Staff item')
