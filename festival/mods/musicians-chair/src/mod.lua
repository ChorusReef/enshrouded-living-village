if not loader.features.patch then return end
if game.version ~= '1317040|^/game38/branches/release_1.0|2026-12-02T16:26:28.209992Z' and
   game.version ~= '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z' then
    print('[Living Village] Musician\'s Chair is inactive on game data ' .. tostring(game.version))
    return
end
local function resource(id,kind) return assert(game.assets.get_resource(id,kind)) end
local CHAIR_ITEM = '037c04d6-6ef8-4e97-95b9-64e05e236a01'
local CHAIR_TEMPLATE = '037c04d6-6ef8-4e97-95b9-64e05e236a02'
local CHAIR_RECIPE = '037c04d6-6ef8-4e97-95b9-64e05e236a03'
local CHAIR_NAME = '037c04d6-6ef8-4e97-95b9-64e05e236a04'
local STONE_ITEM = 'd268044f-555c-4d6c-aa19-50f4450b1f6b'
local STONE_TEMPLATE = '7275e6cf-6ff9-460c-a53f-287c2a157c4f'
local TWIG = '8c2b7ff9-52b3-4b03-8e33-df22d3e40c90'
local TEMPLATE_TYPE = 'keen::ecs::TemplateResource'
local ZERO = '00000000-0000-0000-0000-000000000000'

local function clone(data, kind, id)
    assert(not game.assets.get_resource(id, kind), 'Musician chair resource collision ' .. id)
    return game.assets.create_resource(data, kind, id, 0).data
end

local function add_marker(data, tag)
    for _, component in ipairs(data.components) do
        assert(component.type ~= 'keen::ecs::LocaTagComponent', 'Unexpected existing prop marker')
    end
    table.insert(data.components, {type = 'keen::ecs::LocaTagComponent', value = {locaTag = tag}})
end

local stone = resource(STONE_ITEM, 'keen::ItemInfo').data
assert(stone.debugName == 'Prop_Decoration_Comfort4_T3_Chair' and stone.equipment.placedEntity == STONE_TEMPLATE)
local chair = clone(resource(STONE_TEMPLATE, TEMPLATE_TYPE).data, TEMPLATE_TYPE, CHAIR_TEMPLATE)
assert(tostring(chair.family) == 'Prop')
chair.name = 'Musicians_Chair'
add_marker(chair, CHAIR_NAME)
-- Keep the NPC target and attachment. Staff controls provide the F8 interaction.
local player_offer = {
    ['keen::ecs::InteractionOfferRuntime'] = true,
    ['keen::ecs::ClientInteractionOffer'] = true,
    ['keen::ecs::CheckPlayerInRange'] = true,
}
for i = #chair.components, 1, -1 do
    if player_offer[chair.components[i].type] then table.remove(chair.components, i) end
end

local item = clone(stone, 'keen::ItemInfo', CHAIR_ITEM)
item.objectId = CHAIR_ITEM
item.itemId = {value = game.guid.hash(CHAIR_ITEM)}
item.debugName = 'Musicians_Chair'
item.name = CHAIR_NAME
item.description = ZERO
item.lore = ZERO
item.equipment.placedEntity = CHAIR_TEMPLATE
clone(resource(STONE_ITEM, 'keen::UiTextureResource').data, 'keen::UiTextureResource', CHAIR_ITEM)

local items = resource('3064d35d-7342-40ca-bdc9-aad58f83bf45', 'keen::ItemRegistryResource').data
table.insert(items.itemRefs, CHAIR_ITEM)
table.insert(items.dbgNames, item.debugName)

local recipes = resource('5e57de0f-280c-4559-8191-f02c1ba656e2', 'keen::RecipeRegistryResource').data
local staff_recipe
for _, recipe in ipairs(recipes.recipes) do
    assert(recipe.recipeGuid ~= CHAIR_RECIPE, 'Musician chair recipe collision')
    if recipe.recipeGuid == '1019e9d3-12b6-40cc-87df-5f3ae7fc7808' then staff_recipe = recipe end
end
assert(staff_recipe and staff_recipe.workshopId.value == 0 and #staff_recipe.input == 1 and #staff_recipe.output == 1)
assert(staff_recipe.input[1].itemStack.itemRef == TWIG and staff_recipe.input[1].itemStack.count == 1)
table.insert(recipes.recipes, staff_recipe)
local recipe = recipes.recipes[#recipes.recipes]
local recipe_id = game.guid.hash(CHAIR_RECIPE)
-- The base Workbench uses a numeric workshop ID and a zero GUID.
recipe.workshopGuid = ZERO
recipe.workshopId = {value = 1302892403}
recipe.recipeGuid = CHAIR_RECIPE
recipe.recipeId = {value = recipe_id}
recipe.debugName = 'Recipe_Musicians_Chair'
recipe.recipeName = CHAIR_NAME
recipe.output[1] = {itemRef = CHAIR_ITEM, item = {value = game.guid.hash(CHAIR_ITEM)}, count = 1}
recipe.knowledgeRequirement = {
    knowledgeOrQueryId = {value = game.guid.hash(TWIG)}, compareValue = 1,
    compareOperator = 'Equals', type = 'SimpleFlag', isExplicitPlayerKnowledgeQuery = true
}
recipe.completionRequirementQuery = {
    knowledgeOrQueryId = {value = recipe_id}, compareValue = 2,
    compareOperator = 'Equals', type = 'SimpleFlag', isExplicitPlayerKnowledgeQuery = true
}
recipe.showIsImportantLabel = false
assert(staff_recipe.output[1].itemRef == '30cfb26b-2cab-4073-a4d0-f4afb2045004', 'Staff recipe was mutated')

local collection = assert(game.assets.get_resources_by_type('keen::LocaTagCollectionResource')[1]).data
local english = {collection.keenglishData}
for _, language in ipairs(collection.languages) do
    if tostring(language.language) == 'En_Us' then table.insert(english, language.data) end
end
assert(#english == 2, 'Expected two English localization tables')
for _, reference in ipairs(english) do
    local content = assert(game.assets.get_content(game.guid.from_content_hash(reference.hash)))
    local data = content:read_data():read_resource('keen::LocaTagCollectionResourceData')
    local name_id = game.guid.hash(CHAIR_NAME)
    -- Preserve the sorted dictionary without re-sorting every translated line.
    local lo, hi = 1, #data.tags + 1
    while lo < hi do
        local mid = math.floor((lo + hi) / 2)
        if data.tags[mid].id.value < name_id then lo = mid + 1 else hi = mid end
    end
    assert(lo > #data.tags or data.tags[lo].id.value ~= name_id, 'Musician chair label collision')
    table.insert(data.tags, lo, {id = {value = name_id}, text = "Musician's Chair", arguments = {}, genericArguments = 0})
    local encoded = buffer.create()
    encoded:write_resource('keen::LocaTagCollectionResourceData', data)
    reference.hash = game.assets.create_content(encoded)
end


local list=game.assets.get_resources_by_type('keen::ecs::TemplateCollectionResource')[1].data.templates
local i=#list
while i>0 and tostring(list[i])>CHAIR_TEMPLATE do i=i-1 end
table.insert(list,i+1,CHAIR_TEMPLATE)


-- A recipe in the registry still needs a slot in the Workbench's furniture menu.
local basic_chair_recipe = game.guid.hash('61a8bb82-be4f-42ed-b399-ec92bc4617d2')
if not loader.is_server then
    local menu = game.assets.get_resources_by_type('keen::FbUiBundle')[1].data.menu.crafting.recipes
    local placed = false
    for index, station in ipairs(menu.workshops) do
        if station.value == recipe.workshopId.value then
            for _, group in ipairs(menu.trees[index].groups) do
                if group.groupId == '98541544-4d4f-432f-9102-f2481c912e2e' then
                    assert(not placed and #group.sets == 1, 'Unexpected Workbench Fun category')
                    table.insert(group.sets[1].entries, {value = recipe_id})
                    placed = true
                end
            end
        end
    end
    assert(placed, 'Basic chair missing from Workbench menu')
end

local knowledge = game.assets.get_resources_by_type('keen::GameKnowledgeResource')[1].data.playerKnowledge
local function register_knowledge(donor, id)
    local bucket = id % #knowledge.entries + 1
    local entry = knowledge.entries[bucket]
    local source
    for i, key in ipairs(knowledge.keys) do
        assert(key.id.value ~= id, 'Duplicate musician chair knowledge')
        if key.id.value == donor then source = knowledge.values[i] end
    end
    assert(source, 'Native chair knowledge missing')
    local offset = entry.start + entry.count + 1
    table.insert(knowledge.values, offset, source)
    knowledge.values[offset].id = {id = {value = id}}
    table.insert(knowledge.keys, offset, {id = {value = id}})
    entry.count = entry.count + 1
    for i = bucket + 1, #knowledge.entries do
        knowledge.entries[i].start = knowledge.entries[i].start + 1
    end
end
register_knowledge(game.guid.hash(STONE_ITEM), game.guid.hash(CHAIR_ITEM))
register_knowledge(basic_chair_recipe, recipe_id)

print('[Living Village] Musician\'s Chair content ready')
