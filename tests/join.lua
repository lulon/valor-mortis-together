-- Run from the repository root with Lua 5.4. No game, network or real files needed.
local function fixture()
    local t = {now=100, map="GameEntry", standalone=true, opens={}, keys={}, hooks={}}
    local function object(name)
        return {IsValid=function() return true end, GetFullName=function() return name end}
    end
    local world=object("world")
    world.GetFullName=function() return t.map end
    local ue={GetGameViewportClient=function() return nil end,GetWorld=function() return world end}
    local k=object("kismet")
    k.IsStandalone=function() return t.standalone end
    k.IsServer=function() return t.host end
    k.ExecuteConsoleCommand=function(_,_,cmd)
        table.insert(t.opens,cmd)
        t.hooks["KismetSystemLibrary:ExecuteConsoleCommand"](nil,nil,cmd)
    end
    local env=setmetatable({
        Key={F6="join",F9="host"},
        require=function() return ue end,
        StaticFindObject=function() return k end,
        FindFirstOf=function() return nil end,
        ExecuteInGameThread=function(f) f() end,
        ExecuteInGameThreadWithDelay=function() end,
        LoopInGameThreadWithDelay=function(_,f) t.tick=f; return f end,
        CancelDelayedAction=function(f) if t.tick==f then t.tick=nil end end,
        RegisterHook=function(path,f) t.hooks[path:match("Engine%.(.+)")]=f end,
        RegisterLoadMapPreHook=function() end,
        RegisterLoadMapPostHook=function(f) t.loaded=f end,
        RegisterKeyBind=function(key,f) t.keys[key]=f end,
        os={date=function() return "fixture" end,time=function() return t.now end},
        io={open=function(path,mode)
            if mode=="r" and path:match("host_ip.txt$") then
                return {read=function() return "10.1.2.3:7777" end, close=function() end}
            end
        end},
        print=function(line) t.last=line end,
    },{__index=_G})
    assert(loadfile("src/mod/vmcoop/Scripts/main.lua","t",env))()
    function t:run(n) for _=1,n do if self.tick then self.tick() end end end
    function t:returned(seconds)
        self.now=self.now+seconds
        self.standalone=true
        self.loaded(nil,nil,nil,nil,"")
        self:run(1)
    end
    t.keys.join()
    assert(t.opens[1]=="open 10.1.2.3:7777")
    t.standalone=false
    t:run(3)
    return t,world
end

local t=fixture()
t:returned(17)
t:run(49)
assert(#t.opens==1)
t:run(1)
assert(#t.opens==2 and t.opens[2]==t.opens[1])
t.standalone=false
t:run(4)
t:returned(18)
t:run(100)
assert(#t.opens==2)

for _,name in ipairs({"PlayerController:ClientWasKicked","GameInstance:HandleNetworkError",
    "GameInstance:HandleTravelError","PlayerController:ClientReturnToMainMenuWithTextReason"}) do
    local test=fixture()
    test.hooks[name](nil,1)
    test:returned(17)
    test:run(80)
    assert(#test.opens==1,name)
end
local short=fixture()
short:returned(2)
short:run(80)
assert(#short.opens==1)
local cancel=fixture()
cancel:returned(17)
cancel.hooks["KismetSystemLibrary:ExecuteConsoleCommand"](nil,nil,"disconnect")
cancel:run(80)
assert(#cancel.opens==1)
local new=fixture()
new:returned(17)
new.keys.join()
new:run(80)
assert(#new.opens==2)
local success=fixture()
success.map="L01_Revival_World"
success:run(2)
success.map="GameEntry"
success:returned(17)
success:run(80)
assert(#success.opens==1)

local host,world=fixture()
local function named(text)
    return {IsValid=function() return true end, GetFullName=function() return text end}
end
local live,old=named("live"),named("stale")
local controller=named("pc")
controller.Pawn=named("BP_PlayerCharacter_C_1")
controller.AcknowledgedPawn=controller.Pawn
world.NetDriver=named("driver")
world.NetDriver.ClientConnections={old,live}
world.GameState=named("state")
world.GameState.PlayerArray={1,2}
host.host=true
host.keys.host()
live.OwningActor=controller
host:run(1)
assert(host.last:find("connections=2",1,true))
assert(host.last:find("remote controller=pc",1,true))
assert(host.last:find("phase=character-acknowledged",1,true))
print("PASS single retry, timeout threshold, errors, cancellation, new join, map transition, stale peer")
