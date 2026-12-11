-- vmcoop co-op (2-PC build): F9 host, F6 join (reads host_ip.txt), F4 diag
local UEHelpers = require("UEHelpers")
local function b2s(v) if v==nil then return "nil" end return tostring(v) end
local function g(a,n) local ok,v=pcall(function() return a[n] end); if ok then return v end return nil end
local HOST_IP="127.0.0.1"
pcall(function()
  for _,p in ipairs({"ue4ss/Mods/vmcoop/host_ip.txt","Mods/vmcoop/host_ip.txt"}) do
    local f=io.open(p,"r"); if f then local s=f:read("*l"); f:close()
      if s then s=s:gsub("%s",""); if #s>0 then HOST_IP=s; break end end end end
end)
local MAP="/Game/Minotaur/Maps/Campaign/Level_01/L01_Revival_World"
local function KSL() local o=StaticFindObject("/Script/Engine.Default__KismetSystemLibrary"); if o and o:IsValid() then return o end end
local function W() local ok,w=pcall(function() return UEHelpers.GetWorld() end); if ok and w and w:IsValid() then return w end end
local function GM() local o=FindFirstOf("MTGameMode"); if o and o:IsValid() then return o end o=FindFirstOf("GameModeBase"); if o and o:IsValid() then return o end end
local function net() local k,w=KSL(),W(); if not k or not w then return "no world" end
  local a,s=pcall(function() return k:IsServer(w) end); local b,t=pcall(function() return k:IsStandalone(w) end)
  return string.format("IsServer=%s IsStandalone=%s", a and tostring(s) or "?", b and tostring(t) or "?") end
local function exec(c) local k,w=KSL(),W(); if not k or not w then return false end return pcall(function() k:ExecuteConsoleCommand(w,c,nil) end) end
local function host() print("[vmcoop] HOST listen...\n"); exec("open "..MAP.."?listen")
  ExecuteWithDelay(7000,function() local gm=GM(); if gm then pcall(function() gm.bStartPlayersAsSpectators=false end) end print("[vmcoop] HOST ready "..net().."\n") end) end
local function join() print("[vmcoop] CLIENT connect "..HOST_IP.."\n"); exec("open "..HOST_IP)
  ExecuteWithDelay(9000,function() print("[vmcoop] CLIENT "..net().."\n") end) end
local function diag() local p=FindAllOf("BP_PlayerCharacter_C") or {}; print("[vmcoop][DIAG] "..net().." pawns="..#p.."\n") end
local function rk(k,fn) local ok=pcall(function() RegisterKeyBind(k,fn) end); if not ok then pcall(function() RegisterKeyBindAsync(k,{},fn) end) end end
rk(Key.F9,host); rk(Key.F6,join); rk(Key.F4,diag)
print("[vmcoop] 2-PC build loaded. HOST_IP="..HOST_IP.." | F9=HOST F6=JOIN F4=diag\n")
