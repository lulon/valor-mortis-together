local UE = require("UEHelpers")
local k = StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
local args = k:GetCommandLine():ToString():lower()
if not args:find("-vmcharactercheck",1,true) or not args:find("character-transfer",1,true) then return end
local client = args:find("-vmtestclient",1,true)
local function log(s) print("[vmtrial] " .. s .. "\n") end
local count, stage, started, job = 0,0,0,nil
job=LoopInGameThreadWithDelay(500,function()
    count=count+1
    local v=UE.GetGameViewportClient()
    local w=v and v:IsValid() and v.World
    if not w or not w:IsValid() then return end
    if count>(client and 105 or 310) or stage==3 then
        CancelDelayedAction(job)
        log("end")
        k:QuitGame(w,nil,0,false)
        return
    end
    if stage==0 and count>=10 and w:GetFullName():find("GameEntry",1,true) then
        stage=1
        k:ExecuteConsoleCommand(w,client and "open 127.0.0.1" or "open /Game/Minotaur/Maps/Campaign/Level_01/L01_Revival_World?listen",nil)
    elseif stage==1 and not k:IsStandalone(w) then
        local p=UE.GetPlayer()
        if not p or not p:IsValid() or not p:GetFullName():find("BP_PlayerCharacter_C_",1,true) then return end
        local driver=w.NetDriver
        if not driver or not driver:IsValid() then return end
        if not client and k:IsServer(w) and #driver.ClientConnections==0 then
            if count%10==0 then log("listening") end
            return
        end
        if w.GameState and w.GameState:IsValid() and #w.GameState.PlayerArray==2 then
            log("two players")
            started=count; stage=2
        end
    elseif stage==2 then
        local dt=count-started
        if dt>(client and 48 or 62) then stage=3 end
        if dt==6 or dt==14 or dt==22 or dt==34 or dt==42 then
            local f,err=package.loadlib("ue4ss/Mods/vmcoop_character_check/dlls/main.dll","vm_check")
            if f then f();log("native call returned") else log("load failed "..tostring(err)) end
        end
    end
end)
