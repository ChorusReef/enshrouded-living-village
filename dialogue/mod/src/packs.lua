local M = {}
local function trim(text) return text:match('^[ \t\r]*(.-)[ \t\r]*$') end
local function hash(value, bytes)
    for i = 1, #bytes do value = ((value ~ bytes:byte(i)) * 16777619) & 0xffffffff end
    return value
end
local function fail(source, line, message)
    error(source..':'..line..': '..message, 0)
end
local function check_line(text, source, line)
    if #text == 0 or utf8.len(text) > 200 or text:find('[%c<>]') then
        fail(source, line, 'Dialogue must contain 1 to 200 Unicode characters without controls or markup')
    end
end
local function assign_ids(pool, source, line)
    local fingerprint = hash(2166136261, pool.guid)
    fingerprint = hash(fingerprint, pool.mode == 'random' and 'R' or 'S')
    for _, text in ipairs(pool.lines) do fingerprint = hash(hash(fingerprint, text), '\n') end
    pool.fingerprint, pool.ids = fingerprint, {}
    local used = {}
    for i = 1, #pool.lines do
        local id = hash(2166136261, ('dynamic-npc-dialogue/v1/%s/%u/%u'):format(pool.guid, fingerprint, i - 1))
        if id == 0 or used[id] then fail(source, line, 'Private text ID collision') end
        pool.ids[i], used[id] = id, true
    end
end
function M.parse(data, source)
    if #data > 16 * 1024 * 1024 then fail(source, 0, 'Pack exceeds 16 MiB') end
    if data:sub(1, 3) == '\239\187\191' then data = data:sub(4) end
    if not utf8.len(data) or data:find('%z') then fail(source, 0, 'Invalid UTF-8 or embedded NUL') end
    local pools, seen, current, header = {}, {}, nil, false
    local line_number = 0
    for raw in (data..'\n'):gmatch('(.-)\n') do
        line_number = line_number + 1
        local line = trim(raw)
        if line ~= '' and line:sub(1, 1) ~= '#' then
            if not header then
                if line ~= 'dynamic-npc-dialogue 1' then fail(source, line_number, 'Expected dynamic-npc-dialogue 1') end
                header = true
            elseif line:sub(1, 5) == '[npc ' then
                local guid = line:match('^%[npc (%x%x%x%x%x%x%x%x%-%x%x%x%x%-%x%x%x%x%-%x%x%x%x%-%x%x%x%x%x%x%x%x%x%x%x%x)%]$')
                if not guid then fail(source, line_number, 'Invalid NPC template GUID') end
                guid = guid:lower()
                if seen[guid] then fail(source, line_number, 'Duplicate NPC section in one file') end
                current = {guid = guid, lines = {}, mode = 'sequential'}
                pools[#pools + 1] = current
                seen[guid] = true
            elseif not current then
                fail(source, line_number, 'Expected an NPC section')
            elseif line:sub(1, 5) == 'mode=' and #current.lines == 0 and not current.mode_set then
                local mode = line:sub(6)
                if mode ~= 'random' and mode ~= 'sequential' then fail(source, line_number, 'Mode must be sequential or random') end
                current.mode, current.mode_set = mode, true
            elseif line:sub(1, 5) == 'name=' and #current.lines == 0 and not current.name then
                current.name = trim(line:sub(6))
                if #current.name == 0 or #current.name > 256 then fail(source, line_number, 'Name must contain 1 to 256 UTF-8 bytes') end
            elseif line:sub(1, 1) == '>' then
                local text = trim(line:sub(2))
                check_line(text, source, line_number)
                current.lines[#current.lines + 1] = text
            else
                fail(source, line_number, 'Expected name=, mode=, or a dialogue line starting with >')
            end
        end
    end
    if not header or #pools == 0 then fail(source, line_number, 'The pack has no NPC sections') end
    for _, pool in ipairs(pools) do
        if #pool.lines == 0 then fail(source, line_number, 'Empty NPC section') end
        pool.name = pool.name or pool.guid
        assign_ids(pool, source, line_number)
    end
    return pools
end

local function ascii_lower(name)
    return (name:gsub('[A-Z]', string.lower))
end

local function personal_additions(data, defaults)
    local source = 'MY_DIALOGUE.txt'
    if #data > 16 * 1024 * 1024 then fail(source, 0, 'File exceeds 16 MiB') end
    if data:sub(1, 3) == '\239\187\191' then data = data:sub(4) end
    if not utf8.len(data) or data:find('%z') then fail(source, 0, 'Save this file as UTF-8 in Notepad') end
    local names, by_guid, changes = {}, {}, {}
    for _, pool in ipairs(defaults) do
        local name = ascii_lower(pool.name)
        if names[name] ~= nil then names[name] = false else names[name] = pool end
    end
    local line_number = 0
    local base
    for raw in (data..'\n'):gmatch('(.-)\n') do
        line_number = line_number + 1
        local line = trim(raw)
        if line ~= '' and line:sub(1, 1) ~= '#' then
            if line:sub(1, 1) == '[' then
                local name = line:match('^%[(.+)%]$')
                if not name then fail(source, line_number, 'Use a character heading such as [Valory]') end
                base = names[ascii_lower(trim(name))]
                if base == false then fail(source, line_number, 'Ambiguous character name') end
                if not base then fail(source, line_number, 'Unknown character name; use a heading from the supplied file') end
            else
                if not base then fail(source, line_number, 'Put this line beneath a character heading such as [Valory]') end
                check_line(line, source, line_number)
                local pool = by_guid[base.guid]
                if not pool then
                    pool = {guid = base.guid, name = base.name, mode = base.mode, lines = {}}
                    for i, text in ipairs(base.lines) do pool.lines[i] = text end
                    by_guid[base.guid] = pool
                    changes[#changes + 1] = pool
                end
                pool.lines[#pool.lines + 1] = line
            end
        end
    end
    for _, pool in ipairs(changes) do assign_ids(pool, source, line_number) end
    return changes
end

function M.load()
    local result, position = {}, {}
    local function merge(pools, replacement_file)
        for _, pool in ipairs(pools) do
            local index = position[pool.guid]
            if not index then
                index = #result + 1
                position[pool.guid] = index
            elseif replacement_file then
                print('[Dynamic NPC Dialogue] '..replacement_file..' overrides '..pool.guid)
            end
            result[index] = pool
        end
    end
    local function load_folder(folder)
        if io.is_directory(folder) then
            local files = io.list_files(folder)
            table.sort(files)
            for _, file in ipairs(files) do
                if file:match('%.dialogue%.txt$') and io.is_file(file) then
                    local ok, parsed = pcall(function() return M.parse(io.read_to_string(file), file) end)
                    if not ok then
                        print('[Dynamic NPC Dialogue] Ignored '..tostring(parsed))
                    else
                        merge(parsed, file)
                    end
                end
            end
        end
    end
    load_folder('defaults')
    -- Enumerating the root makes first-time file creation visible to EML's cache.
    for _, file in ipairs(io.list_files('.')) do
        if file:lower():match('[^/\\]+$') == 'my_dialogue.txt' and io.is_file(file) then
            local ok, parsed = pcall(function() return personal_additions(io.read_to_string(file), result) end)
            if ok then merge(parsed) else print('[Dynamic NPC Dialogue] Ignored '..tostring(parsed)) end
            break
        end
    end
    load_folder('packs')
    return result
end
return M
