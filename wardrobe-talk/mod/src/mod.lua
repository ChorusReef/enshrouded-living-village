-- Append a choice to the real conversation. The staff runtime observes the
-- player's selection. This content patch never selects an option itself.
if not loader.features.patch then return end
if game.version ~= '1317040|^/game38/branches/release_1.0|2026-12-02T16:26:28.209992Z' and
   game.version ~= '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z' then
    print('[Living Village] Change Outfit is inactive on game data ' .. tostring(game.version))
    return
end

-- Keep npc, preset and option in sync with runtime/wardrobe/talk_roster.h.
-- Each option has a separate response tag so a line cannot look like a click.
local residents = {
    -- Hugo Vanderhall
    {template = 'bfac95dd-ed74-4dc0-a252-c1c837f53fbb', npc = 210448717, preset = 4169246000,
     option = 3236911867, reply = 3253689486},
    -- Loraine Crim
    {template = '35afe333-75a0-45ec-90d4-5abddb08fdc5', npc = 1095951179, preset = 3561247617,
     option = 3270467105, reply = 3153023772},
    -- Oscar Godwin
    {template = 'fd891f44-670d-468d-b900-e89183bd707e', npc = 1497472537, preset = 2866872227,
     option = 3169801391, reply = 3186579010},
    -- Marianne Reed
    {template = 'cbd5d62a-6d98-4dd2-9191-9cf40d0439b7', npc = 1551167056, preset = 2621127322,
     option = 3203356629, reply = 3085913296},
    -- Ramone Jones
    {template = 'fe2ce3af-e771-4179-9450-f2dee8d21209', npc = 1779249664, preset = 2901066011,
     option = 3102690915, reply = 3119468534},
    -- Gabrielle Fairburn
    {template = '6051343d-b1c5-4808-b7f2-d289b372b253', npc = 2051296717, preset = 795759725,
     option = 2783916154, reply = 2683250440},
    -- Kaori Conway
    {template = 'c07a9bae-55cb-40f7-9122-110af9ad5830', npc = 2228043345, preset = 816646701,
     option = 3136246153, reply = 3018802820},
    -- Anton Godwin
    {template = 'fd4f51df-9a4a-4822-b762-c0344f03926f', npc = 2327016443, preset = 2267497631,
     option = 3035580439, reply = 3052358058},
    -- Mei-Yin Chen
    {template = '877ab652-90f8-45da-8865-70e4e0fedc57', npc = 2797365275, preset = 1416075024,
     option = 3069135677, reply = 2951692344},
    -- Robert Gibson
    {template = '13472018-9ec8-479c-a4b2-317c1c56c4c2', npc = 2884455235, preset = 3659317138,
     option = 2968469963, reply = 2985247582},
    -- Gunther Galeforth
    {template = 'f3cc3b73-23b6-46a9-85bc-cabdfe509174', npc = 3851040981, preset = 2729073285,
     option = 3002025201, reply = 2884581868},
    -- Hannah Reed
    {template = 'ac5e08e0-0bdb-4300-b7db-dad887c7f4c5', npc = 3865858997, preset = 1011044992,
     option = 2767138535, reply = 2800693773},
    -- Captain Melville Fontane
    {template = 'e7666cd3-e530-4f9d-9586-519e4ab969dc', npc = 4192796482, preset = 2684991466,
     option = 2901359487, reply = 2918137106},
}
local zero = '00000000-0000-0000-0000-000000000000'
local labels = {}
local function register(id, text)
    assert(id > 1 and not labels[id], 'Change Outfit has a duplicate text ID')
    labels[id] = text
end
for _, row in ipairs(residents) do
    register(row.option, 'Change Outfit')
    register(row.reply, 'What should I wear?')
end

-- Unlike a greeting, a dialogue choice with a zero requirement is hidden.
-- Use the game's rescue condition for that exact NPC. Do not reuse a quest
-- topic's requirements, as those can expire after the player hears the story.
local collection = assert(game.assets.get_resources_by_type('keen::NpcCollection')[1]).data
local function rescue_condition(row)
    local gate
    for _, entry in ipairs(collection.npcs) do
        if entry.id.value == row.npc then
            assert(not gate and entry.characterPresetId.value == row.preset, 'Unexpected resident preset')
            local condition = entry.unlockRequirement
            assert(condition.knowledgeOrQueryId.value ~= 0 and tostring(condition.type) == 'SimpleBool'
                and tostring(condition.compareOperator) == 'Equals' and condition.compareValue == 1
                and not condition.isExplicitPlayerKnowledgeQuery, 'Unexpected resident rescue condition')
            gate = condition.knowledgeOrQueryId.value
        end
    end
    return assert(gate, 'Missing resident rescue condition')
end

local function conversation(row)
    assert(game.guid.hash(row.template) == row.npc, 'Unexpected resident template')
    local actor = assert(game.assets.get_resource(row.template, 'keen::ecs::TemplateResource'))
    local npc, preset, dialog
    for _, c in ipairs(actor.data.components) do
        if c.type == 'keen::ecs::ActiveNpcState' then
            npc = c.value.npcId.value
        elseif c.type == 'keen::ecs::CharacterSetup' then
            preset = c.value.presetId.value
        elseif c.type == 'keen::ecs::NpcDialog' then
            assert(not dialog, 'Ambiguous resident conversation')
            dialog = c.value.dialogResource
        end
    end
    assert(npc == row.npc and preset == row.preset and dialog, 'Resident identity or conversation changed')
    for _, lines in ipairs({dialog.initLines, dialog.transitionLines, dialog.farewellLines, dialog.dialogOptions}) do
        for _, line in ipairs(lines) do
            assert(not labels[line.optionId.value], 'Duplicate conversation option ID')
        end
    end
    return dialog
end

-- Preserve the native sort order without sorting thousands of mapped rows.
local function add_string(tags, id, text)
    local lo, hi = 1, #tags + 1
    while lo < hi do
        local mid = math.floor((lo + hi) / 2)
        if tags[mid].id.value < id then lo = mid + 1 else hi = mid end
    end
    assert(lo > #tags or tags[lo].id.value ~= id, 'Change Outfit text ID already exists')
    table.insert(tags, lo, {id = {value = id}, text = text, arguments = {}, genericArguments = 0})
end

local function translated(ref)
    local content = assert(game.assets.get_content(game.guid.from_content_hash(ref.hash)))
    local kind = 'keen::LocaTagCollectionResourceData'
    local data = content:read_data():read_resource(kind)
    for id, text in pairs(labels) do add_string(data.tags, id, text) end
    local output = buffer.create()
    output:write_resource(kind, data)
    return game.assets.create_content(output)
end

-- Check the complete roster and both dictionaries before changing any template.
for _, row in ipairs(residents) do
    row.gate = rescue_condition(row)
    row.dialog = conversation(row)
end
local locale = assert(game.assets.get_resources_by_type('keen::LocaTagCollectionResource')[1]).data
local refs = {locale.keenglishData}
for _, lang in ipairs(locale.languages) do
    if tostring(lang.language) == 'En_Us' then table.insert(refs, lang.data) end
end
assert(#refs == 2, 'Expected English and fallback dictionaries')
local hashes = {}
for i, ref in ipairs(refs) do hashes[i] = translated(ref) end
for i, ref in ipairs(refs) do ref.hash = hashes[i] end

for _, row in ipairs(residents) do
    table.insert(row.dialog.dialogOptions, {
        optionId = {value = row.option}, optionText = {value = row.option},
        bodyTexts = {{value = row.reply}}, voiceovers = {zero},
        overrideSequence = false, sequence = zero,
        knowledgeUnlockOperations = {},
        knowledgeRequirement = {
            knowledgeOrQueryId = {value = row.gate}, compareValue = 1,
            compareOperator = 'Equals', type = 'SimpleBool', isExplicitPlayerKnowledgeQuery = false,
        },
        uiHintType = 'None', dialogStartAction = 'None', dialogEndAction = 'None',
    })
end
print('[Living Village] Added Change Outfit to ' .. #residents .. ' resident conversations')
