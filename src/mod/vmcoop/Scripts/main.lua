local UE = require("UEHelpers")
local MAP = "/Game/Minotaur/Maps/Campaign/Level_01/L01_Revival_World"
local KISMET = "/Script/Engine.Default__KismetSystemLibrary"
local SAMPLE_MS = 100
local HEARTBEAT = 60000 // SAMPLE_MS
local WATCH_LIMIT = 90000 // SAMPLE_MS
local RETRY_DELAY = 5000 // SAMPLE_MS
local RETRY_MIN_SECONDS = 10
local folders = {"ue4ss/Mods/vmcoop/", "Mods/vmcoop/"}
local role, attempt, lastState = "IDLE", 0, nil
local trace, timer, lastEvent
local repeatCount, sampleIndex = 0, 0
local client

local function log(message)
    local line = ("[vmcoop][%s #%d] %s\n"):format(role, attempt, message)
    print(line)
    if trace then
        trace:write(os.date("%H:%M:%S"), " tick=", tostring(sampleIndex), " ", line)
        trace:flush()
    end
end

-- Keep independent logs when a local host and client share the UE4SS folder.
local function startTrace(side)
    client = nil
    if trace then trace:close() end
    trace, role, attempt, lastState = nil, side, attempt + 1, nil
    lastEvent, repeatCount, sampleIndex = nil, 0, 0
    local filename = os.date("vmcoop-" .. side .. "-%Y%m%d-%H%M%S-") .. attempt .. ".log"
    for _, folder in ipairs(folders) do
        trace = io.open(folder .. filename, "a")
        if trace then break end
    end
    log("join diagnostics v7 " .. (trace and filename or "UE4SS.log only"))
end

local function valid(obj)
    return obj and obj:IsValid()
end

local function world()
    local viewport = UE.GetGameViewportClient()
    if valid(viewport) and valid(viewport.World) then return viewport.World end
    return UE.GetWorld()
end

local function name(obj)
    if not valid(obj) then return "nil" end
    return obj:GetFullName():match("[^.:/ ]+$") or "?"
end

local function value(param)
    if param == nil then return "nil" end
    local ok, v = pcall(function() return param:get() end)
    if not ok then v = param end
    if type(v) ~= "userdata" and type(v) ~= "table" then return tostring(v) end
    local converted, text = pcall(function() return v:ToString() end)
    if converted then return tostring(text) end
    local named, result = pcall(name, v)
    return named and result or "?"
end

local function mode(w)
    local k = StaticFindObject(KISMET)
    if not valid(k) or not valid(w) then return "unknown" end
    if k:IsStandalone(w) then return "standalone" end
    return k:IsServer(w) and "listen" or "client"
end

local function describeController(pc)
    if not valid(pc) then return "controller=nil" end
    local pawn, ack = name(pc.Pawn), name(pc.AcknowledgedPawn)
    -- The temporary loading pawn also receives an acknowledgement.
    local phase = "pending"
    if pawn:match("^BP_PlayerLoadingCharacter_C_") then
        phase = "loading"
    elseif pawn:match("^BP_PlayerCharacter_C_") and pawn == ack then
        phase = "character-acknowledged"
    end
    return ("controller=%s pawn=%s ack=%s phase=%s"):format(name(pc), pawn, ack, phase)
end

local function localController(w)
    local gi = w.OwningGameInstance
    local locals = valid(gi) and gi.LocalPlayers
    local player = locals and #locals > 0 and locals[1]
    return describeController(valid(player) and player.PlayerController)
end

-- Re-read the active world every time. Never carry a controller across travel.
local function state()
    local w = world()
    if not valid(w) then return "world=nil" end
    local net = mode(w)
    local summary = "map=" .. name(w) .. " mode=" .. net
    local driver = w.NetDriver
    if not valid(driver) then return summary .. " driver=nil" end
    local gs = w.GameState
    local players = valid(gs) and gs.PlayerArray
    summary = summary .. " driver=" .. name(driver) .. " players=" ..
        (players and #players or "?")
    if net == "listen" then
        local connections = driver.ClientConnections
        if not connections then return summary .. " connections=?" end
        local n = #connections
        summary = summary .. " connections=" .. n .. " host " .. localController(w)
        if n > 0 then
            -- A timed-out connection can outlive the retry and change order.
            -- Keep the live controller visible while the old entry expires.
            local owners = {}
            for i = 1, n do
                local conn = connections[i]
                local owner = valid(conn) and conn.OwningActor
                if valid(owner) then owners[#owners+1] = describeController(owner) end
            end
            table.sort(owners)
            summary = summary .. " remote " .. (#owners == 0 and "controller=nil"
                or table.concat(owners, " remote "))
        end
    elseif net == "client" then
        summary = summary .. " server=" .. name(driver.ServerConnection) ..
            " local " .. localController(w)
    end
    return summary
end

local function sample(label)
    local ok, result = pcall(state)
    if not ok then result = "sample unavailable " .. tostring(result) end
    if label or result ~= lastState then log((label or "state") .. " " .. result) end
    lastState = result
    return result
end

local function stopWatch()
    if timer then CancelDelayedAction(timer) end
    timer = nil
end

-- While the menu world has no driver, the pending travel owns a different one.
-- Limit global lookup to the join window and re-resolve after every travel.
local function handshake(side)
    local w = world()
    if not valid(w) then return end
    local driver, conn
    if side == "CLIENT" then
        if valid(w.NetDriver) then return end
        local pending = FindFirstOf("PendingNetGame")
        if not valid(pending) then return end
        driver = pending.NetDriver
        if valid(driver) then conn = driver.ServerConnection end
    else
        driver = w.NetDriver
        local peers = valid(driver) and driver.ClientConnections
        if not peers or #peers == 0 then return end
        conn = peers[1]
        if valid(conn) and valid(conn.OwningActor) then return end
    end
    if not valid(driver) or not valid(conn) then return end
    local channels = conn.OpenChannels
    return ("pending driver=%s conn=%s channels=%d received=%.3f packet=%d initial=%.1f timeout=%.1f resolve=%s")
        :format(name(driver), name(conn), channels and #channels or 0, conn.LastReceiveTime,
            conn.MaxPacket, driver.InitialConnectTimeout, driver.ConnectionTimeout,
            tostring(driver.ResolutionConnectionTimeout))
end

-- Only recover a timed-out menu-to-menu attempt. A later disconnect or a
-- player changing maps must never unexpectedly send them back to the server.
local function retryJoin(result)
    local c = client
    if not c then return end
    if result:find("map=GameEntry mode=client driver=nil", 1, true) then
        c.pending = true
    elseif not result:find("map=GameEntry mode=standalone driver=nil", 1, true) then
        client = nil
    elseif c.returned and c.pending then
        if not c.due then
            c.due = sampleIndex + RETRY_DELAY
            log("join returned to menu before login, retrying once in 5s")
        elseif sampleIndex >= c.due then
            client = nil
            local w, k = world(), StaticFindObject(KISMET)
            if not valid(w) or not valid(k) or name(w) ~= "GameEntry" or mode(w) ~= "standalone" then
                log("retry cancelled, menu changed")
                return
            end
            log("retry 1/1 open " .. c.address)
            k:ExecuteConsoleCommand(w, "open " .. c.address, nil)
            return true
        end
    end
end

-- Poll even when the game never calls the Blueprint login/logout events.
local function watch()
    stopWatch()
    local connected = false
    local id = attempt
    local nextProbe, lastProbe = 1, nil
    local deadline = WATCH_LIMIT
    timer = LoopInGameThreadWithDelay(SAMPLE_MS, function()
        if id ~= attempt then return end
        sampleIndex = sampleIndex + 1
        local result = sample(sampleIndex % HEARTBEAT == 0 and "heartbeat" or nil)
        if client and retryJoin(result) then deadline = sampleIndex + WATCH_LIMIT end
        local pending = (role == "CLIENT" and not connected and result:find("driver=nil", 1, true))
            or (role == "HOST" and result:find("remote controller=nil", 1, true))
        if pending and sampleIndex >= nextProbe then
            nextProbe = sampleIndex + 10
            local ok, detail = pcall(handshake, role)
            if not ok then detail = "pending probe unavailable " .. tostring(detail) end
            if detail and detail ~= lastProbe then log(detail) end
            lastProbe = detail
        end
        local active = role == "HOST" and result:find("mode=listen", 1, true)
        if role == "CLIENT" then
            active = result:find("mode=client", 1, true) and result:find(" server=", 1, true)
        end
        if active then
            connected = true
            return
        end
        if sampleIndex >= deadline or (connected and result:find("mode=standalone", 1, true)) then
            client = nil
            sample("watch ended")
            stopWatch()
        end
    end)
end

local function readAddress()
    for _, folder in ipairs(folders) do
        local file = io.open(folder .. "host_ip.txt", "r")
        if file then
            local line = file:read("*l") or ""
            file:close()
            line = line:gsub("^\239\187\191", ""):match("^%s*(.-)%s*$")
            local ip, port = line:match("^([%d.]+):(%d+)$")
            ip = ip or line
            if not ip:match("^%d+%.%d+%.%d+%.%d+$") then return nil end
            for part in ip:gmatch("%d+") do
                if #part > 3 or tonumber(part) > 255 then return nil end
            end
            if port and (tonumber(port) < 1 or tonumber(port) > 65535) then return nil end
            return line
        end
    end
end

local function travel(side, destination)
    stopWatch()
    startTrace(side)
    if not destination then
        log("join cancelled: put the host IPv4 or IPv4:port in vmcoop/host_ip.txt")
        return
    end
    sample("before open " .. destination)
    local w, k = world(), StaticFindObject(KISMET)
    if not valid(w) or not valid(k) then
        log("open cancelled: no active world")
        return
    end
    local id = attempt
    if side == "CLIENT" and name(w) == "GameEntry" and mode(w) == "standalone" then
        client = {address=destination, started=os.time()}
    end
    k:ExecuteConsoleCommand(w, "open " .. destination, nil)
    watch()
    ExecuteInGameThreadWithDelay(side == "HOST" and 7000 or 9000, function()
        if id ~= attempt then return end
        local current = world()
        if side == "HOST" and mode(current) == "listen" then
            local gm = current.AuthorityGameMode
            if valid(gm) then gm.bStartPlayersAsSpectators = false end
        end
        sample("check")
    end)
end

local function hook(path, label, describe)
    local ok, err = pcall(RegisterHook, "/Script/Engine." .. path, function(context, ...)
        local success, details = pcall(describe, context, ...)
        if success and not details then return end
        if not success then details = "unavailable " .. tostring(details) end
        if label == "Kicked" or label == "ReturnToMenu" or label == "TravelError"
            or label == "NetworkError" or label == "ClientTravel" or label == "OpenLevel"
            or label == "OpenLevelByObject" then client = nil end
        local message = label .. " " .. details
        if message ~= lastEvent then lastEvent, repeatCount = message, 0 end
        repeatCount = repeatCount + 1
        if repeatCount > 3 then return end
        log(message)
    end)
    if not ok then log("hook unavailable " .. label .. " " .. tostring(err)) end
end

local function controller(_, pc) return "controller=" .. value(pc) end
local function pawn(pc, p) return "controller=" .. value(pc) .. " pawn=" .. value(p) end
local function reason(_, code) return "reason=" .. value(code) end

hook("GameModeBase:K2_PostLogin", "PostLogin", controller)
hook("GameModeBase:K2_OnRestartPlayer", "RestartPlayer", controller)
hook("GameModeBase:K2_OnLogout", "Logout", controller)
hook("PlayerController:ServerNotifyLoadedWorld", "NotifyLoadedWorld", function(pc, level)
    return "controller=" .. value(pc) .. " level=" .. value(level)
end)
hook("PlayerController:ClientRestart", "ClientRestart", pawn)
hook("PlayerController:ClientRetryClientRestart", "RetryRestart", pawn)
hook("PlayerController:ServerAcknowledgePossession", "AcknowledgePossession", pawn)
hook("PlayerController:ClientWasKicked", "Kicked", reason)
hook("PlayerController:ClientReturnToMainMenuWithTextReason", "ReturnToMenu", reason)
hook("GameInstance:HandleNetworkError", "NetworkError", function(_, code, isServer)
    return "reason=" .. value(code) .. " server=" .. value(isServer)
end)
hook("GameInstance:HandleTravelError", "TravelError", reason)
hook("PlayerController:ClientTravelInternal", "ClientTravel", function(_, url)
    return "url=" .. value(url)
end)
hook("GameplayStatics:OpenLevel", "OpenLevel", function(_, _, level)
    return "level=" .. value(level)
end)
hook("GameplayStatics:OpenLevelBySoftObjectPtr", "OpenLevelByObject", function(_, context)
    return "context=" .. value(context)
end)
hook("KismetSystemLibrary:ExecuteConsoleCommand", "ConsoleTravel", function(_, _, cmd)
    local text = value(cmd)
    local key = text:lower():match("^%s*(%S+)")
    if key == "open" or key == "disconnect" or key == "travel" or
       key == "servertravel" or key == "reconnect" then
        if client and text ~= "open " .. client.address then client = nil end
        return "command=" .. text
    end
end)

local pre = pcall(RegisterLoadMapPreHook, function()
    lastEvent = nil
    sample("LoadMap begin")
end)
local post = pcall(RegisterLoadMapPostHook, function(_, _, _, _, err)
    local message = value(err)
    local result = sample("LoadMap complete error=" .. message)
    if client then
        if client.pending and (message == "" or message == "nil")
            and os.time() - client.started >= RETRY_MIN_SECONDS
            and result:find("map=GameEntry mode=standalone driver=nil", 1, true) then
            client.returned = true
        else
            client = nil
        end
    end
end)
if not pre or not post then log("LoadMap hooks incomplete") end

local function bind(key, side)
    local function onKey()
        ExecuteInGameThread(function()
            local ok, err = pcall(function()
                local target = side == "HOST" and MAP .. "?listen" or readAddress()
                travel(side, target)
            end)
            if not ok then log("travel or diagnostics failed " .. tostring(err)) end
        end)
    end
    if not pcall(RegisterKeyBind, key, onKey) then
        local ok, err = pcall(RegisterKeyBindAsync, key, {}, onKey)
        if not ok then log(side .. " key unavailable " .. tostring(err)) end
    end
end
bind(Key.F9, "HOST")
bind(Key.F6, "CLIENT")
log("join diagnostics v7 loaded | F9 host | F6 join")
