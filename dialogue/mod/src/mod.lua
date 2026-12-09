if not loader.features.patch then return end
local api = require('mods.dynamic-npc-dialogue.api')
local count = api.register_all()
print('[Dynamic NPC Dialogue] Registered '..count..' dialogue collections')
