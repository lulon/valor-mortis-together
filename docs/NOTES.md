# NOTES.md — Valor Mortis Co-op (living registry)

Hooks and offsets break on patch. This file is how the mod survives. Every derived offset, AOB,
class name, and hook signature goes here with the build it was derived against.

## Build identity (patch baseline)
- Target: Steam `ValorMortis-Win64-Shipping.exe`
- Size: 191,330,304 bytes · SHA-256: `d5a30971d14c826a3ba35c75966a08b6ec329b76b40c7793ef701ce12a94799b`
- Engine: **UE 5.7.3-36765** (confirmed at runtime: UE4SS PS scan `Found EngineVersion: 5.7`; usmap tag `5.7.3-36765+++depot+Release-69732ea2`)
- Internal project name: **Minotaur** (native class prefix `MT`, content root `/Game/Minotaur/`)
- Not packed/encrypted. Re-hash after any Steam update; if SHA changes, re-verify everything below.

## Toolchain (installed, reversible)
- UE4SS experimental-latest **v4.0.0 g69732ea2**, zip sha256 `b07a3319a868664029535d2e9665579bd97a72e8ef7e310cba3ce33824d0a4c5`
- Layout: `Binaries/Win64/dwmapi.dll` (proxy) + `Binaries/Win64/ue4ss/` (UE4SS.dll, settings, Mods/)
- Console enabled in UE4SS-settings.ini ([Debug] ConsoleEnabled/GuiConsoleEnabled/GuiConsoleVisible = 1)
- Our mod: `ue4ss/Mods/vmcoop/` (registered in mods.txt). Uninstall = delete `dwmapi.dll` + `ue4ss/`.
- Dumper hotkeys (Keybinds mod): Ctrl+H GenerateSDK · Ctrl+NumPad6 DumpUSMAP · Ctrl+J DumpAllObjects · Ctrl+NumPad7 DumpAllActors

## Runtime markers (per-launch VAs — ASLR; store as base-relative once we compute base)
From UE4SS.log PS scan (launch 2026-12-11 16:45, base not yet recorded):
- GUObjectArray 0x7ff7865fc6c0 · GMalloc 0x7ff7865198f0 · GNatives 0x7ff7862b5d50
- FName::ToString 0x7ff77cc7edd0 · FName::FName(wchar_t*) 0x7ff77cc71b30
- StaticConstructObject_Internal 0x7ff77ce81480 · FUObjectHashTables::Get 0x7ff77ce8bd40
- ConsoleManagerSingleton 0x7ff77cafa610 · GameEngineTick 0x7ff77f40a1a0
- TODO: subtract module base (dump from UE4SS) to store stable RVAs.

## Confirmed class map (from CXXHeaderDump, build d5a30971)
- Player pawn: `ABP_PlayerCharacter_C : APlayerCharacter` (native base APlayerCharacter, likely → AMTCharacter → ACharacter)
  - components: Camera, CameraSpringArm/SpringArm, UCharacterMovementComponent (inherited), GSCAbilityQueue (UGSCAbilityQueueComponent), GSCAbilityInputBinding (UGSCAbilityInputBindingComponent), InteractionHandler, MapEventReceiver, AIPerceptionStimuliSource, wpn_l/wpn_r (child actors), VM_Hands
- Controller: `ABP_PlayerController_C : AMTPlayerController`
- GameMode: `ABP_GameMode_C : AMTGameMode : AGameModeBase` (also `AEntryGameMode : AMTGameMode`)
- GameInstance: `UBP_GameInstance_C : UMTGameInstance`
- Enemy pawn: `AEnemyCharacter : AAICharacter`; controller `AEnemyController : AMTAIController`; spawner `AEnemySpawner : AMTActor`
- Combat = **GAS via GAS Companion (GSC)**. AttributeSets (: UGSCAttributeSetBase): HealthAndResistances, Stamina, Posture, Melee, Ranged, Spells, Blood, CharacterProgression, Currency, Exp, Flasks, Movement. Melee ability: `GA_MeleeAttack_PlayerCharacter`.
- Posture/stagger: `UPostureComponent` + `UPostureAttributeSet` (boss phase via ThirdPhaseHealth etc.)
- First campaign map: `/Game/Minotaur/Maps/Campaign/Level_01/L01_Revival_World`

## Architecture decision — Rung B (confirmed)
Engine netcode present (IpNetDriver), player uses CharacterMovement (native predicted replication once replicating),
combat uses GAS (native replication once ASC active + replication mode set). Plan:
1. Listen server via IpNetDriver (`open ?listen` / NetDriver construct) — direct-IP LAN.
2. Make player/enemy/world actors replicate (bReplicates/RemoteRole) — confirm current defaults at runtime (M1.5 probe).
3. GameModeBase: spawn + possess 2nd BP_PlayerCharacter for the joining controller.
4. GAS: set ASC replication mode (Mixed=players, Minimal=AI); verify GameplayCues/montages multicast.
5. Replicate bespoke non-GAS state: doors, levers, pickups, posture component, boss phase, spawners.

## Offset / AOB registry  (fill as derived)
| symbol | kind | value | build sha | notes |
|---|---|---|---|---|
| GUObjectArray | VA@launch | 0x7ff7865fc6c0 | d5a30971 | ASLR; convert to RVA |

## Hook registry  (fill at runtime)
| hook point | signature | purpose | milestone | status |
|---|---|---|---|---|

## Runtime replication state (measured 2026-12-11, listen server up)
- Player BP_PlayerCharacter_C: bReplicates=TRUE, bReplicateMovement=TRUE (defaults left ON — Rung A reachable)
- Enemy BP_EnemyFencer_C: bReplicates=TRUE, bReplicateMovement=TRUE
- Listen server bring-up WORKS: console `open <map>?listen` → IsServer=true IsStandalone=false, player respawns, stays playable.
- Client connect WORKS: `open 127.0.0.1` → IsServer=false IsStandalone=false (connected). Transport handshake fine.

## KNOWN CRASH — M3 blocker (host, on 2nd-player login)
- When client connects, HOST crashes ~3s later in the new-player login/spawn path.
- Dump crash_2026_12_11_18_03_40: exception 0xC0000005 (access violation), READ of addr 0x1b8 → null-ptr deref of a member at +0x1B8.
- Faulting instr: ValorMortis-Win64-Shipping.exe+0x52715e3 (RVA; module base in that run 0x7ff77b8c0000). Whole stack in game exe.
- GameMode login/spawn fns are native AGameModeBase (NOT reflected UFUNCTIONs) — only PerformSkylightRecapture/OnInputMethodChanged custom. So login path is not Lua-hookable → needs property-flag workaround or C++ hook.
- M3a experiment RESULT: bStartPlayersAsSpectators=true did NOT help — identical crash (same RVA/offset/stack). Null is upstream of pawn-spawn. Lua workaround ruled out.
- APlayerCharacter.PlayerControllerRef @ 0x0BB8; AMTPlayerController : APlayerController; APlayerCharacter : AMTCharacter.

### Disassembly of crash fn (exe+0x5271500, build d5a30971)
- It's a per-tick fn: this(rcx/rbx), DeltaTime(xmm1). Decrements timer this+0x4c by dt; gates on bool this+0x48; subsystem at this+0x110.
- Crash path: A=call 0x41892a0; then C=call 0x3b757e0(A); D=call 0x3b75c90(A); then `mov rcx,[D()+0x1b8]` — D() is NULL, no null-check. FAULT.
- D (0x3b75c90): `t=C(A); return t ? tailcall 0x3f44940(t) : null`.
- C (0x3b757e0): loads global singleton [rip+0x7354c90], calls lookup 0x442bf7b0(singleton, A, 1) → maps an actor to a per-actor subsystem object; returns null for the just-joined 2nd player (only host's local player has an entry).
- Fix options (native-level, NOT Lua): (a) C++ UE4SS hook on the tick fn to guard D()==null; (b) byte-patch/trampoline to add `test rax,rax; jz skip` before 0x52715e3; (c) ensure the subsystem gets an entry for the 2nd player's controller/pawn before this ticks. All require a compiled C++ UE4SS mod (MSVC + UE4SS C++ SDK). TODO: resolve global @ rip+0x7354c90 and vtable types to name the subsystem (likely GAS/HUD/LocalPlayer-scoped).

## Two-instance local test rig
- steam_appid.txt (2828710) in Win64 → allows direct exe launch (beats Steam single-instance). Confirmed 2 instances run.
- vmcoop_client.bat: sets VMCOOP_ROLE=client + launches exe with `127.0.0.1` arg. Mod reads os.getenv to role-gate F9(host)/F6(join) so global keybinds don't cross-fire.
- Console disabled at main menu (needs in-game PlayerController); console keys: Tilde/Caret/C_Cedille/F10.

## PATCH DELIVERY PIPELINE (working)
- Cross-compile a Win64 DLL in the cloud container with `pip install ziglang`:
  `python3 -m ziglang cc -target x86_64-windows-gnu -shared -O2 -s -o main.dll patch.c -lkernel32 -luser32`
- Load trick: place at ue4ss/Mods/vmcoop_patch/dlls/main.dll + `vmcoop_patch : 1` in mods.txt.
  DLL exports NO start_mod/uninstall_mod -> UE4SS LoadLibrary runs our DllMain (patch applies), then logs
  "Failed to find exported mod lifecycle functions" and skips it. ABI-free (no UE4SS C++ headers needed).
- Patch resilience: signature-scan all exec sections; the `mov rcx,[rax+0x1b8]; test; je+9; add 0x1f0; jmp+7`
  pattern occurs 3x (RVAs 0x39e29a0, 0x52715e3, 0x56befe4) — PATCH ALL THREE (first-match-only missed the real site).
- Trampoline: overwrite 7-byte mov with jmp->cave; cave does `test rax,rax; jnz do_mov; xor rcx,rcx; jmp tail;
  do_mov: mov rcx,[rax+0x1b8]; tail: jmp [rip]->resume(site+7)`. null outer ptr -> rcx=0 -> game's own fallback.
- Status written to <exedir>\vmcoop_patch_status.txt. Use %I64X/manual hex (wsprintf has no %ll).
- Source: patch.c (container /home/claude/vmpatch/). Rebuild + device_commit to dlls/main.dll, relaunch.

## Milestone log
- M0 — recon + architecture. DONE. See docs/RECON.md.
- M1 — UE4SS loads + reads live player transform. DONE (2026-12-11).
- M2 — listen server + client connects + renders host char (FP arms only; replication confirmed). DONE (2026-12-11).
- M2.5 — host-join crash (null-deref +0x1b8) FIXED via vmcoop_patch null-guard (all 3 sites). Host survives join.
- M3 — give player 2 a controllable body. DONE (2026-12-11): spectator OFF + patch => GameMode auto-spawns & possesses P2.
  Client census: PlayerControllers=2 playerPawns=2; client's own pawn Role=2(Autonomous), host pawn Role=1(Simulated).
  Two controllable players in one shared world, both move. Co-op skeleton working.

## OPEN PUNCH-LIST (M4 / polish)
- HUD misplaced on host + sword not visible to client + (likely) loadout gaps: all point to `open <map>?listen` doing a
  RAW map reload that bypasses the game's normal enter-level flow (loadout/equip/HUD/ability grant). FIX DIRECTION:
  host IN-PLACE (don't reload) — start a listen server on the CURRENT world (UWorld::Listen via C++ patch) so the host
  keeps its initialized state; or re-run the game's grant/equip/HUD setup after travel. Expect this to fix HUD+sword together.
- Dodge/parry not usable: NOT the listen-travel (user confirms they didn't work this session even before F9) and NOT the
  null-guard patch (patch is behavior-preserving on the non-null path; null path just reuses the game's own fallback).
  Most likely game progression (L01_Revival_World is the opening area; abilities may be unlocked later). TO CONFIRM:
  run vanilla (vmcoop + vmcoop_patch = 0 in mods.txt) at same spot; if still no dodge/parry -> progression, not a bug.
- Weapon (sword): the visible weapon is NOT wpn_r/wpn_l child actors (those have no child on host OR client). It's a runtime
  actor `ABP_PlayersSaber_C` held in pawn.MeleeWeapon (ranged = ABP_Gun_Mockup_01_C in pawn.RangedWeapon). Pawn also has
  ShowMeleeWeapon()/HideMeleeWeapon(), WeaponTrail, EvolveWeaponHandle (GAS).
- TRIED: host-side SetReplicates(true)+SetReplicateMovement(true) on MeleeWeapon/RangedWeapon (F3). Result: CLIENT crashes on
  receiving it — exception 0xC0000005 read +0x1cc at exe+0x16a7390 (first insn `movss xmm0,[rcx+0xc]`, rcx~0x1c0 => caller
  passed this derived from a NULL; bug is in the caller, deeper null-chain than the join crash). APPROACH REJECTED: force-
  replicating host actors (a) crashes client-init code that assumes authority, and (b) would only ever show the HOST's default
  weapon on P2 — not P2's own. Do NOT pursue SetReplicates on gameplay actors. Leaving F3 unpressed keeps the stable skeleton.
- RIGHT ARCHITECTURE for weapons + the user's goal: data-driven CHARACTER SYNC. Host spawns P2 pawn (works); P2 client reads
  his own loadout (weapon(s), abilities, attributes, level) from his save/live char; send to host; host applies via the game's
  OWN equip/grant code paths (ShowMeleeWeapon / the equip GameplayAbility / GAS GiveAbility + attribute init) server-side =
  crash-safe, and gives P2 HIS character. This is the next milestone.
- USER GOAL CONFIRMED: full character sync (weapons + unlocked abilities + attributes + level + flasks), not weapons-only.
- Cosmetic: FP-only mesh (VM_Hands); players see fragments of each other -> add a 3rd-person body mesh for the other player.
- Next milestones: M4 combat (GAS replication: health/parry/dodge events, damage), M5 world state (enemies/doors/pickups),
  M6 LAN discovery -> replaced by virtual-LAN overlay (ZeroTier/Tailscale) for cross-city play (host behind Starlink CGNAT).
