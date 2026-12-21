local packs = require('mods.dynamic-npc-dialogue.packs')
local M = {}
local supported = '1287369|^/game38/branches/release_1.0|2026-11-04T11:17:54.051725Z'
local function compatible()
    if game.version == supported or
       game.version == '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z' or
       game.version == '1314962|^/game38/branches/release_1.0|2026-12-01T14:55:24.056177Z' or
       game.version == '1317040|^/game38/branches/release_1.0|2026-12-02T16:26:28.209992Z' then return true end
    print('[Dynamic NPC Dialogue] Inactive on unsupported game data '..tostring(game.version))
    return false
end
local function register(pool)
    local resource = game.assets.get_resource(pool.guid, 'keen::ecs::TemplateResource')
    if not resource then return false, 'NPC template is not installed' end
    local wakeup
    for _, component in ipairs(resource.data.components) do
        if component.type == 'keen::ecs::NpcDialog' then
            for _, line in ipairs(component.value.dialogResource.initLines) do
                if line.isWakeup then
                    if wakeup or #line.bodyTexts ~= 1 then return false, 'NPC needs one unvoiced wakeup text' end
                    for _, voice in ipairs(line.voiceovers) do
                        if voice ~= '00000000-0000-0000-0000-000000000000' then return false, 'Voiced wakeup text needs explicit support' end
                    end
                    wakeup = line
                end
            end
        end
    end
    if not wakeup then return false, 'NPC has no supported wakeup text' end
    local collections = game.assets.get_resources_by_type('keen::LocaTagCollectionResource')
    if #collections ~= 1 then return false, 'Localization collection is unavailable' end
    local collection = collections[1].data
    local references = {collection.keenglishData}
    for _, language in ipairs(collection.languages) do
        if tostring(language.language) == 'En_Us' then references[#references + 1] = language.data end
    end
    if #references ~= 2 then return false, 'English localization is unavailable' end
    local prepared = {}
    for _, reference in ipairs(references) do
        local content = assert(game.assets.get_content(game.guid.from_content_hash(reference.hash)))
        local data = content:read_data():read_resource('keen::LocaTagCollectionResourceData')
        local additions = {}
        for i, id in ipairs(pool.ids) do
            local low, high, found = 1, #data.tags, false
            while low <= high do
                local middle = math.floor((low + high) / 2)
                local tag = data.tags[middle]
                if tag.id.value == id then
                    if tag.text ~= pool.lines[i] or #tag.arguments ~= 0 or tag.genericArguments ~= 0 then
                        return false, 'Text ID collision'
                    end
                    found = true
                    break
                elseif tag.id.value < id then low = middle + 1
                else high = middle - 1 end
            end
            if not found then additions[#additions + 1] = {id = id, text = pool.lines[i]} end
        end
        for _, entry in ipairs(additions) do
            local low, high = 1, #data.tags
            while low <= high do
                local middle = math.floor((low + high) / 2)
                if data.tags[middle].id.value < entry.id then low = middle + 1 else high = middle - 1 end
            end
            table.insert(data.tags, low, {id = {value = entry.id}, text = entry.text, arguments = {}, genericArguments = 0})
        end
        prepared[#prepared + 1] = {reference = reference, data = data}
    end
    for _, item in ipairs(prepared) do
        local encoded = buffer.create()
        encoded:write_resource('keen::LocaTagCollectionResourceData', item.data)
        item.reference.hash = game.assets.create_content(encoded)
    end
    wakeup.bodyTexts[1] = {value = pool.ids[1]}
    return true
end
-- Custom NPC providers can call this after creating their template.
-- Reapplying an identical pool is safe and only updates the same text reference.
function M.register(template_guid)
    if not compatible() then return false end
    local guid = template_guid:lower()
    for _, pool in ipairs(packs.load()) do
        if pool.guid == guid then
            local ok, reason = register(pool)
            if not ok then print('[Dynamic NPC Dialogue] Inactive '..pool.name..': '..reason) end
            return ok
        end
    end
    return false
end
function M.register_all()
    if not compatible() then return 0 end
    local total = 0
    for _, pool in ipairs(packs.load()) do
        local ok, reason = register(pool)
        if ok then
            total = total + 1
            print(('[Dynamic NPC Dialogue] %s: %u lines, %s, marker %u'):format(
                pool.name, #pool.lines, pool.mode, pool.ids[1]))
        else print('[Dynamic NPC Dialogue] Inactive '..pool.name..': '..reason) end
    end
    return total
end
return M
