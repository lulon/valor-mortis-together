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

## Sync DLL resolver and save-restore verification (2026-12-14 to 2026-12-15)
- The deployed `vmcoop_sync` log showed zero class hits and no resolved objects. Source inspection found that `cls_idx()` returned the class object's FName comparison index, then the resolver incorrectly treated that number as a GUObjectArray index (`obj_at(c)`). FName indices are unrelated to object-array positions.
- `vmsync/main.c` now reads the class name directly from `ClassPrivate`, skips null slots while iterating `NumElements`, and avoids per-slot `VirtualQuery` calls that made scans take tens of seconds.
- Rebuilt successfully with Zig 0.17.1 via `python -m ziglang cc -target x86_64-windows-gnu -shared -O2 -s -o main.dll main.c -lkernel32 -luser32`.
- The deployed DLL used for the successful runtime test had SHA-256 `FB8B509E10FA32E1FF7D7ECD3C3E444ABB93B23438E9F872CC30EB893B852D3E`.
- Runtime log on 2026-12-15 resolves the live player pawn, SaveSubsystem, SaveHandler, ASC, and save UFunctions. Capture reports `bHasSaveData=1`, `ActorData.Num=3392`, and `AttributeData.Num=120`.
- F7 capture → drink a flask → F8 apply restored the flask and reset HP to its pre-drink value. F8 invokes `TryLoadData` followed by `PostLoadActorData`; the test validates the combined path, not either function in isolation.
- The name lookups for `Flasks` and `SetNumericAttributeBase` returned 0, but did not block the observed restore. Cross-pawn application, broader attributes, weapon/ability restoration, and persistence write-back are still unverified.
- The log reached about 4.2 MB because the scan logged every `Function` object and retried every 50 ms while waiting for the pawn. Source now removes per-object scan logging, retries once per second with coarse progress messages, omits the unused second full scan, and gates F7/F8/F10 on the game process being foreground.
- The quieter/focus-aware source rebuild compiled on 2026-12-15. Local DLL SHA-256: `1FE52022AE3B312A25D38C9FC8A278464EAC775268D28187FD43B86B5C9846AF`. The installed DLL remains the verified prior build (`FB8B509E10FA32E1FF7D7ECD3C3E444ABB93B23438E9F872CC30EB893B852D3E`); deployment was rejected by the workspace policy while the game was closed.
- `ProcessEvent` still runs from the native worker thread. UE4SS exposes `ExecuteInGameThreadWithDelay` and `LoopInGameThreadWithDelay`, but a native-to-Lua scheduling bridge has not been validated. Keep transport and save write-back blocked until calls can be safely marshalled to the game thread.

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

## M0 multi-file build runtime verification (2026-12-15)
- The split sources `main.c`, `hook.c`, `save.c`, `state.c`, `log.c` compile together with Zig.
- Build hash: `8CAAC5B283BDCE46E63FD9F6908F381CBB7D972B8444E5F18AF0154047C6DBA0`.
- Deployed build loaded successfully. Fresh log resolved SaveSubsystem, live pawn, MTAbilitySystemComponent, SaveHandlerComponent, and all required save functions except the optional SetNumericAttributeBase lookup.
- Startup capture and F7 capture both reported `bHasSaveData=1`, `ActorData.Num=3392`, `AttributeData.Num=120`.
- Log had 14 lines from 11:24:16 to 11:25:55 (~99 seconds); the prescribed 2-minute/under-100-lines gate is not yet fully observed.

## M1 game-thread queue implementation (2026-12-15)
- Added `InterlockedPushEntrySList` request queue with capture/apply operation codes.
- The worker only queues startup capture and foreground F7/F8 requests. UObject save calls execute while draining the queue from the ProcessEvent detour.
- The detour is installed by scanning the resolved pawn's first 0x100 vtable entries for `base + RVA_PROCESSEVENT`, replacing the matching slot, retaining the original, and calling it after draining.
- Static build succeeded. Runtime installation index, queue-origin ProcessEvent logs, and game stability remain unverified pending deployment and a fresh game log.

## M1 first runtime attempt (2026-12-15)
- Resolvers found the pawn and subsystem, but scanning pawn vtable entries 0..255 did not find `base + RVA_PROCESSEVENT`.
- Hook installation failed closed and disabled F7/F8. This confirms the requested vtable-match assumption is not established by this runtime; do not broaden the scan or patch another slot until the vtable layout is inspected.

## M1 vtable diagnostic build
- Added one-shot `vmcoop_vtable.txt` dump of the resolved pawn's first 256 vtable slots on failed target match.
- Build succeeded, hash `297F6A0F81E45A17285B2F9D3161D1B9CD7847FD7BF3BF6B1D29C72D8B2FADBE`.

## M1 vtable evidence (diagnostic launch)
- Diagnostic dump shows the pawn vtable is a valid game-image vtable, but none of the first 256 slots equals ProcessEvent RVA 0x158EE00. Example slots include RVA 0x15AD890 and 0x15D60C0; exact target is absent.
- The prescribed slot-replacement hook therefore cannot be installed on this pawn as written. Do not select another slot based on proximity; a different, evidence-backed game-thread hook is required before re-enabling save operations.

## M1 alternate evidence-backed hook path (2026-12-15)
- UE4SS log from the same launch reports GameEngineTick VA `0x7ff6d461a1a0`; the native DLL base from the vtable dump is `0x7ff6d0ad0000`, deriving build RVA `0x03B4A1A0`.
- UE4SS settings enable HookEngineTick and the runtime log reports its EngineTick prehooks installed. UE4SS documents EngineTick as a game-thread execution method. UEngine::Tick signature is `(float DeltaSeconds, bool bIdleMode)`.
- Replaced the failed pawn-ProcessEvent-vtable assumption with a scan of the resolved GameEngine object's first 256 vtable slots for this verified tick RVA. This is a new candidate and must pass fresh runtime checks before use.
- Build hash `CCD4971637D373189C04A4E904F9DBC7DCF635F5E081697630194A3EB6ABE857`.

## M1 EngineTick runtime verification (2026-12-15)
- Fresh launch resolved the GameEngine instance and installed its verified EngineTick vtable slot at index 94.
- Log: `EngineTick vtable hook installed index=94`; queued startup request logged `game-thread queue: capture request`; capture returned `bHasSaveData=1 ActorData.Num=3392 AttributeData.Num=120`.
- This confirms hook installation and game-thread queue drain for startup capture. Foreground F7/F8 queue routing still needs its own fresh log evidence.

## M1 failure: queued F7 capture crash (2026-12-15 11:44)
- `vmcoop_sync.log` ends after `game-thread queue: capture request`; no capture result follows.
- Minidump exception: access violation `0xC0000005`, read from null, RIP `VCRUNTIME140.dll+0x1BB5F`; instruction reads `[RDX]` with RDX=0. Stack returns into the game at RVA `0x137A9B7` and through the sync DLL.
- Startup capture through the same EngineTick queue succeeded, but the later F7 capture crashed. Treat repeated save capture through this hook as unsafe. M1 gate failed; do not use this DLL for normal play or proceed to blob transport.

## Rollback after M1 crash (2026-12-15)
- Removed the unverified EngineTick detour and queue after the later F7 capture crash.
- Restored the M0 worker-thread F7/F8 path. Rebuilt DLL hash exactly matches the earlier deployed M0 build: `8CAAC5B283BD16C635B8942CE460C3D2B1A3B9EBD4176DDEA58A099B093AA07` (correct local SHA recorded in build output: `8CAAC5B283BDCE46E63FD9F6908F381CBB7D972B8444E5F18AF0154047C6DBA0`).
- Deployed the rollback. This restores known behavior but reintroduces worker-thread UObject calls and does not satisfy M1.

## M1 retry after rollback capture verification
- M0 worker-thread rollback passed startup and F7 capture at 11:53; F7 returned `ActorData.Num=3423`, `AttributeData.Num=120`.
- M1 retry build drains queued work after calling original GameEngine::Tick, so it avoids running the save call inside the active tick body. This is a hypothesis to test, not verified. Build hash `D73CD4AFC16CA9E1204162E19B2EBF8D4470E6CD34982FE81049C2798561D5E2`.

## M1 post-Tick retry runtime evidence (2026-12-15 12:05)
- Hook installed at GameEngine vtable index 94 with original tick VA `0x7ff6d461a1a0`.
- Startup queue capture completed: `bHasSaveData=1`, `ActorData.Num=3423`, `AttributeData.Num=120`.
- Foreground F7 produced another queued capture with `bHasSaveData=1`, `ActorData.Num=3423`, `AttributeData.Num=0`; this attempt did not crash.
- Queue call path is proven for repeated capture, but inconsistent AttributeData means further investigation is needed. M1 gate is not marked complete until all queued ProcessEvent hotkeys are verified and the queue path is stable.

## M1 repeated F7 confirmation (2026-12-15 12:07)
- Second queued F7 capture completed without a crash: `bHasSaveData=1`, `ActorData.Num=3423`, `AttributeData.Num=0` again.
- The first queued startup capture in this same session reported AttributeData.Num=120. ActorData remains unchanged across captures.
- Treat the save API AttributeData map as inconsistent/consumed in repeated reads. M2 must construct attribute pairs from live AttributeSets as specified; do not rely on this map.

## F8 restore failure (2026-12-15 12:08)
- Queued F8 logged TryLoadData and PostLoadActorData returning, but the player fell through the level afterward.
- Captured Transform bytes are not validated; prior reverse-engineering also saw an implausible scale component. Restore calls are now disabled in source until Transform capture/apply is validated. Do not press F8 on the old build.
- Safety build hash `C6038E5EBE2C1DA43FDE3F2648BF60D234ED5A323C3D32C698D3B960B75581A6`.

## M1 reverted after intermittent F7 crash (2026-12-15 12:14)
- Post-Tick queue build crashed on another F7 capture. Minidump AV at `VCRUNTIME140.dll+0x1BBC7`, vector read from address `0x2`; stack again passed through game RVA `0x137A9B7` and sync DLL.
- Queue/hook removed again; reverted F7 capture to the prior worker-thread path. F8 restore remains disabled due the fall-through-level behavior.
- New rollback/safe build hash `2B6B59FA212BB2DD13543565A45F14C127061289F794D2A6AE22B82B6DD89CBB`.

## M1 per-pawn capture path (new attempt)
- Switched queued capture from `GetPlayerSaveData` to `GetObjectSaveData` with the live pawn's `SaveHandlerComponent`.
- Build-specific object dump confirms UFunction layout: SaveComponent object @ 0x00, FSerializedSaveData @ 0x10, ReturnValue @ 0x110; current params buffer is 0x120.
- Build hash `C350496D943A6C3831C47558EECD1300C65AAFB119E5D2F5975A2F783E2F4F55`. Awaiting deployment runtime verification.

## Per-pawn queued capture test (2026-12-15 17:00)
- `GetObjectSaveData` returned true on startup and F7; both captures report `bHasSaveData=1`, `ActorData.Num=3423`, `AttributeData.Num=120` at startup and 0 at F7. No crash in this test.
- The CXXHeaderDump confirms `FTransform` size 0x60: Rotation @0, Translation @0x20, Scale3D @0x40. Capture diagnostics are being added to report quaternion/position/scale from blob offsets adjusted by Transform @0x10.
- Diagnostic build hash `239610DE317305D9244AAB14FD891B13D74C72DA259EFB5EA0A71E6ADB0BFD1E`.

## Repeat capture crash: fresh parameter block experiment
- The 17:48 dump repeats the same AV at `VCRUNTIME140.dll+0x1BBC7`, read from address 0x2 during queued `GetObjectSaveData`.
- The compiler already 16-byte aligned the local parameter buffer, so an explicit alignment annotation produced no binary change.
- Next experiment allocates a fresh 0x120-byte parameter block from the process heap per capture, copies the returned `FSerializedSaveData`, then frees only the wrapper. This isolates stack-buffer lifetime/reuse; it does not free internal Unreal arrays.
- Build hash `59701D743F738F876200B7D5D0D4BE4A1B1C2135E3679C9D3DE316B12BB7BFD4`.

## M1 refresh-before-capture experiment
- Fresh per-call heap params did not change the repeat-capture crash; second queued F7 still failed.
- New build clears cached SaveSubsystem, pawn, SaveHandler, ASC, and UFunction pointers and rescans the object array immediately before each queued capture. This tests pointer lifetime/GC invalidation, and also moves refresh scanning onto the game thread.
- Build hash `BCD5EDA176DBFD27FE59EBC12224F1CBFF78E79A434BA4C5D6171875A61B2554`.

## Crash dump and bounded refresh build (2026-12-15 18:00)
- The 18:00:19.927 minidump records an access violation (`0xC0000005`) at `VCRUNTIME140.dll+0x1BD49`, reading `0x21F51A6A000`. The crashing thread stack returns through game RVA `0x137A9B7`; the last runtime log reports the full resolver scan took 16,813 ms and then stopped before a capture result. The currently deployed BCD5 build rescanned the entire UObject array on each capture, causing the long game-thread stall before this failure.
- Replaced per-capture full rescans with constant-time checks of cached UObject slots, object identity, class IDs, SaveHandler outer, and function name. Invalid cached references now skip capture instead of launching another multi-second scan.
- Added logs immediately before/after `GetObjectSaveData` ProcessEvent and after the struct copy to isolate the remaining crash boundary.
- Built and deployed DLL SHA-256 `578B63F75619F092A85B83D17A4AA55CB962AA1661C73AC06A0CE9A08C598056`; prior DLL is retained as `main.dll.pre-cache-20261215`.
- This removes the known 16–17 second refresh stall in source, but the access violation inside the save API remains unresolved until the call-boundary log is checked in a fresh run. Do not press F8; restore is still disabled.

## Repeat capture crash dump (2026-12-15 18:10)
- The bounded-refresh build reached `GetObjectSaveData` immediately on F7. Startup capture returned and reported 3,423 ActorData bytes; the F7 call entered ProcessEvent and never returned.
- The minidump shows an access violation in the runtime's vectorized copy routine (`VCRUNTIME140.dll+0x1BBCB`). Game code at RVA `0x137A957` reads a TArray count and data pointer, then calls the copy routine. On the failing call the count was `0x45620780` and the source pointer was `0x1DFBA9C0002`, producing an invalid multi-gigabyte read. This is inside the game save call, before our copy of the output struct.
- Next diagnostic build removes the automatic startup capture. It will test one explicit F7 call in a clean process; if that succeeds, a second call is the trigger. F8 remains disabled.
- Build SHA-256 `8A1CDE9509899A5F8296A7F1E2DBBE55F7A7166A141A2EE62329E1E873DD3B11`; installed in Steam folder. Earlier fast-refresh build retained as `main.dll.pre-cache-20261215`; the fast-refresh test build is retained as `main.dll.pre-single-capture-20261215`.

## Single-capture isolation run (2026-12-15 18:16)
- The new build did not auto-capture. Once the pawn spawned, it installed the EngineTick hook; the user's F7 request was rejected safely by cached-slot validation because `g_savehandler` was still null.
- Root cause: the bootstrap resolver stopped scanning as soon as it found the pawn. A SaveHandlerComponent that appears earlier in GUObjectArray is skipped because its outer cannot match until the pawn is known. The log showed a valid pawn with `saveH=0` and `asc=0`; no ProcessEvent call ran in this test.
- Changed bootstrap to continue worker-thread object resolution until both the live pawn and required SaveHandler are found; ASC remains optional. Rebuild SHA-256 will be recorded after compilation. Current game process is still open, so the built fix is not yet installed.

## Single explicit capture verified (2026-12-15 18:21)
- With startup capture disabled and the resolver waiting for both pawn and SaveHandler, the 18:23 session found all required objects and installed EngineTick hook index 94.
- One explicit F7 call returned from `GetObjectSaveData` and completed the struct copy: return=1, `bHasSaveData=1`, ActorData.Num=3423, AttributeData.Num=120, and Transform scale=(1,1,1).
- This confirms one capture in a fresh process is safe and the previous F7 skip was due to missing SaveHandler. Repeated captures remain unsafe: a second call previously faulted inside a game TArray copy. Do not trigger a second F7 in this session while isolating ownership/lifetime of the returned TArray data.
- Installed build SHA-256 `F2E44D910727DF73F40267E042078D8563BC82F2B344A12A4921044AB13F48F1`; current source pushed as commit `a54b047`.

## SaveSubsystem CDO root-cause fix (2026-12-15)
- Read the 18:10 crash dump's saved UObject bytes at the resolver's `g_savesubsys` address. Its flags byte was `0x31`; `RF_ClassDefaultObject`/archetype bits `0x30` were set. The resolver had been selecting the SaveSubsystem class default object because it accepted the first matching class without excluding CDOs.
- The CDO is not the live world subsystem and can expose invalid/stale save maps. This is the strongest root-cause finding for the repeated TArray-copy crash. The 18:23 single-call test proved a valid-looking capture but its subsystem pointer had the same suspicious image-region address; no flags were logged then.
- Updated resolution to reject CDO/archetype GameEngine and SaveSubsystem objects, continue scanning until a live Engine, live SaveSubsystem, pawn, and SaveHandler are available, and log the selected subsystem flags/outer for verification.
- Built and installed SHA-256 `07763208B2ABB4F1BAC78EBB2F874F20F8CEF090A29876C7A4070A157BA081D9`; previous build retained as `main.dll.pre-live-subsystem-20261215`.
- Next runtime check should confirm `SaveSubsystem live instance` flags exclude `0x30`, followed by one F7 capture. Repeated F7 should wait until the live instance and repeat path are verified.

## Live SaveSubsystem selection test (2026-12-15 18:35)
- The CDO filter worked: runtime selected a heap UObject SaveSubsystem with flags `0x00`, while GameEngine was flags `0x40`; pawn and SaveHandler were found. One F7 was safely skipped because the cached-slot guard failed, before ProcessEvent.
- Added per-slot mismatch diagnostics and a worker-thread-only cache refresh. On stale references the game thread now skips capture and signals the worker; the worker resets/re-resolves runtime UObjects off the game thread, then retries that one skipped capture after the live objects are found. This avoids returning to a multi-second game-thread scan.
- Build SHA-256 `E939075EBADD2C15B24E8BD9DC7244FBE1051BAFE222B2B3ACF19DF7328B5A91`. The game is currently running, so this build is prepared but not yet installed.

## Worker cache refresh runtime pass (2026-12-16 09:09)
- The 09:09 session initially resolved a live subsystem, then by the 09:20 F7 its saved GUObjectArray slot pointed to a different object with invalid class memory (`class=-1`). The game thread skipped the call and requested a worker refresh.
- Worker refresh found a replacement live SaveSubsystem (`flags=00`, distinct live UObject), kept the same pawn and SaveHandler, then retried the single F7 request.
- Retry returned successfully: `bHasSaveData=1`, ActorData.Num=3423, AttributeData.Num=120, unit transform scale. No game freeze or crash was reported in this run.
- This confirms stale-reference recovery works off the game thread. The live-subsystem repeat-call path still needs one more F7 in the same process to verify stable repeated capture. Build hash `E939075EBADD2C15B24E8BD9DC7244FBE1051BAFE222B2B3ACF19DF7328B5A91`.

## Repeated capture verified on live subsystem (2026-12-16 09:21)
- After worker refresh selected the replacement live SaveSubsystem, a second F7 call in the same process also returned successfully. Both calls reported `bHasSaveData=1`, ActorData.Num=3423, AttributeData.Num=120, and unit scale. This resolves the repeat-call crash observed when the resolver used the CDO/stale subsystem.

## M2 live AttributeSet capture and owned ActorData (in progress)
- Added descriptors for 12 generated `UGSCAttributeSetBase` subclasses and their 128 `FGameplayAttributeData` fields from the installed SDK. Runtime discovery matches each live set by class and pawn outer; capture stores each field's BaseValue and CurrentValue and logs key progression/flask/health samples. Stale attribute sets participate in the off-thread refresh check.
- Added an owned copy of the ActorData bytes before freeing the ProcessEvent parameter buffer. The stable `g_blob` ActorData TArray now points to that copy. ComponentData and ActiveEffectsData are still reported by count only; their nested arrays and the AttributeData map are not yet deep-copied.
- Built DLL SHA-256 `0A8E5263EB10D896D44DE3B4F10DA2EE14AF412ED6B8AB6C17F330ACBDC4ADE7`. It compiles in both Desktop and repo source. The game is still using the prior installed DLL; this M2 build awaits a full game exit before deployment.

## M2 DLL deployed (2026-12-16)
- User closed the game; installed the M2 build at the Steam mod path and retained the previous DLL as `main.dll.pre-m2-attrs-20261216`.
- Installed SHA-256 matches the reproducible source build: `0A8E5263EB10D896D44DE3B4F10DA2EE14AF412ED6B8AB6C17F330ACBDC4ADE7`. Logs cleared. Runtime validation of live AttributeSet discovery and owned ActorData copy is pending.

## M2 codec source build (2026-12-16)
- Added `vmsync/blob.c`: explicit little-endian `VMSY` version 1 frames with character type, payload length, CRC32, Guid, raw 0x60 Transform, `bSavedPermanently`, bounded ActorData, live current attribute pairs (`SetName::Property`), and copied ActiveEffectsData bytes. Decode checks version, lengths, attribute name/value encodings, and CRC before accepting a frame.
- After F7 capture, the source validates the decoded fields against the captured inputs, then queues the `.vmb` bytes for a worker-thread atomic write to `%LOCALAPPDATA%\Minotaur\Saved\SaveGames\vmcoop\character.vmb`. The portable `g_blob` omits engine AttributeData/ComponentData containers; a separate local-only restore copy retains the source AttributeData map for the same-process apply experiment.
- Added ActiveEffectsData deep-copying before the ProcessEvent buffer is freed. The observed runtime sample had zero active effects and zero ComponentData entries.
- `vmsync/build.sh` now includes `blob.c`. The source compiles from `vmsync/`; a follow-up `-Wall -Wextra` build completed without warnings after removing unused code and making `readable()` validate spans across memory regions.
- Source build SHA-256: `6170E0CAE0656FEB9CAC52416088C5A9D917A9F7CB24637A0AC489A6D6F7F8DA`. Both the release build and the `-Wall -Wextra` build compile cleanly. Installed at the Steam mod path after the user closed the game; the previous DLL is backed up as `main.dll.pre-vmsy-20261216` (hash `0A8E5263EB10D896D44DE3B4F10DA2EE14AF412ED6B8AB6C17F330ACBDC4ADE7`). Archived the previous log and cleared the active log. Runtime codec/CRC/file output is pending the next F7 capture.
- F8 remains disabled. The prior restore path caused unsafe movement, and `SetNumericAttributeBase` still resolves to zero in the runtime log; the apply portion of the M2 gate remains open. Do not start cross-pawn apply/network work until safe same-pawn attribute restore is established.

## M2 codec runtime capture (2026-12-16 10:09)
- Installed build `6170E0CAE0656FEB9CAC52416088C5A9D917A9F7CB24637A0AC489A6D6F7F8DA` loaded. F7 first detected a stale SaveSubsystem, refreshed it on the worker, then retried capture through the game-thread queue.
- Runtime reported `VMSY codec round-trip ok version=1 actor=3423 attributes=121 effects=0 crc32=d1995623 bytes=9504` and `snapshot: wrote 9504 bytes ... character.vmb`.
- Parsed the generated file independently: exact frame length and payload boundaries, version/type, all 121 records, and CRC32 matched. File SHA-256 `d77f748e2e5acf88a29ddc5285ad2decc5c7382e85237061c12bcdc5cfff59e2`.
- This passes the M2 capture/serialize/decode/file subgate. The required same-pawn attribute apply check is not passed; `SetNumericAttributeBase` remains unresolved and F8 stays disabled.

## Same-pawn apply candidate (2026-12-16)
- The installed SDK/object dump exposes `PostLoadActorData(FSerializedSaveData)` and the SaveHandler flags at `0x1F0..0x1F3`. The previous F8 path called both `TryLoadData` and `PostLoadActorData`, then caused unsafe movement.
- Candidate source now applies only the retained captured blob through `PostLoadActorData`, temporarily sets transform/components/effects off and attributes on, restores the original flags afterward, and logs saved/before/after Vigor, flasks, and health. It does not call `TryLoadData`. Runtime behavior is unverified; this source is not installed yet.
- Epic documents `UAbilitySystemComponent::SetNumericAttributeBase` as a native C++ API method ([API reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/GameplayAbilities/UAbilitySystemComponent/SetNumericAttributeBase)). This Steam build's generated SDK and object dump contain no matching reflected UFunction, consistent with the runtime `SetNumeric=0` lookup. The task's proposed ProcessEvent call is therefore unavailable in this build's reflection data.
- Candidate source build SHA-256 `3812EFD85188F9F3FB874F3287B5827A63685926B78612BC2618DDF5C5992FA2`; release and `-Wall -Wextra` builds compile cleanly. Installed after closing the game; the previous codec-only DLL is backed up as `main.dll.pre-restore-trial-20261216` (hash `6170E0CAE0656FEB9CAC52416088C5A9D917A9F7CB24637A0AC489A6D6F7F8DA`) and its log as `vmcoop_sync.log.pre-restore-trial-20261216`. Runtime test is pending.

## Steam build and session review (2026-12-18)

- The client trace from December 16 contains four F6 attempts. Each reached `L01_Revival_World` with `IsServer=false IsStandalone=false error=`, reported `ClientRestart pawn=nil` twice, then returned to `GameEntry` in standalone mode. No network error, travel error or explicit return reason was recorded by the hooks. The log shows initial connectivity. It cannot establish whether the server created a character, the client resolved it, or which end initiated the disconnect.
- The previous local success used two processes on the same computer. The old local launcher supplied a loopback address at startup. The four remote attempts used F6 from the menu. Both the route and the launch path changed. Repeat the local test with F6 before isolating the network.
- The legacy package only prints a timed status on the host. A quiet log after F9 gives no evidence about incoming connections. The v3 script found in the Steam folder had additional event hooks that were missing from the repository and friend package. The v4 script extends those hooks and samples the actual net driver every 100 ms of game time. It records changes to client count, controller, pawn and acknowledged pawn, including when no Blueprint login/logout event fires. A sample can miss events shorter than one interval.
- F7 at 10:30:41 produced `VMSY codec round-trip ok version=1 actor=3423 attributes=121 effects=0 crc32=e3be85e4 bytes=9504`. The file still hashes to `7e137174c946171e9b71389298d6bb2c297a47c81c94fe1f803f1f0cc2580812` and its CRC matches. Eleven F8 calls from 10:37:54 to 10:38:22 showed `HealingFlasks saved=2.00 before=1.00 after=1.00` and `Health saved=78.00 before=100.00 after=100.00`. Vigor was 1 throughout. The PostLoad-only trial failed. It used the local in-memory attribute map and never applied the decoded portable pairs. The earlier combined restore also caused fall-through and is unsuitable for release.
- The actual Steam autosaves and registry on the reviewed PC are under `%LOCALAPPDATA%\ValorMortis\Saved\SaveGames`. The mod writes its separate export under `%LOCALAPPDATA%\Minotaur\Saved\SaveGames\vmcoop`. The newest .sav can be Identity or settings. Identify an actual progress slot before implementing any write-back.

| Dec 16 client log lines | F6 time | Campaign loaded to next travel | First nil restart to next travel | F6 to standalone menu |
| --- | --- | ---: | ---: | ---: |
| 771–786 | 13:18:01 | 304 ms | 121 ms | 2953 ms |
| 787–802 | 13:23:08 | 313 ms | 118 ms | 3066 ms |
| 803–818 | 13:27:19 | 366 ms | 123 ms | 3323 ms |
| 819–834 | 13:33:29 | 511 ms | 149 ms | 3512 ms |

### CL-37147 compatibility

Steam updated to build 27487640 on December 18, after the failed joins. The executable is 191343104 bytes with SHA-256 `96fa0739745fd313451c74ce15320fe8564f55daa8e2351f30b53f674e43e759`. UE4SS reports engine 5.7. The earlier SDK and object dumps target CL-36765. The following observations came from a single 10:08:56 launch with module base `0x7FF6E0D40000` in the patch log. They are for comparison only.

| Symbol | Observed RVA on CL-37147 |
| --- | --- |
| GUObjectArray | 0xAD3E740 |
| GMalloc | 0xAC5B970 |
| GNatives | 0xA9F7D50 |
| FName::ToString | 0x13BEE20 |
| FName constructor | 0x13B1B80 |
| StaticConstructObject_Internal | 0x15C1520 |
| ProcessEvent | 0x158EEA0 |
| GameEngineTick | 0x3B4AD70 |

The join patch searches for a signature. All three static matches in the new executable agree with the live patch sites at RVAs `0x39E3570`, `0x5273213` and `0x56C0F74`. The log reports `done sites_patched base 0x3`. UE4SS then reports missing lifecycle exports as expected for this DllMain patch. Successful patch installation alone does not establish multiplayer stability.

The separate sync worker previously continued after a failed code check and after an object-count timeout. It now verifies the CL-36765 SHA-256 before using any game offset and exits on a failed check. The inspection helper also rejects the unsupported build. A warning-clean Zig build loaded in an isolated non-game process logged `sync disabled: executable SHA-256 unavailable or unsupported` and did not begin object resolution. No sync build was installed on CL-37147.

### Local check after the Steam update

The v4 host trace at 10:09:59 recorded `LoadMap complete error= map=L01_Revival_World mode=listen`. At 10:10:00 the host acknowledged a `BP_PlayerCharacter_C`. At 10:10:03 the driver still reported `players=1 connections=0`. Windows reported the host PID bound to UDP `0.0.0.0:7777`.

A second graphical process reached the menu. The host dump `crash_2026_12_18_10_12_29.0286272.dmp` identifies PID 3196, exception 0x8000, and `D3D12Viewport.cpp:572` with `DXGI_ERROR_DEVICE_REMOVED`. The first client F6 was logged at 10:13:10, about 41 seconds after the host failure. The client stayed in GameEntry with `mode=client driver=nil` until it went back to standalone. This run cannot be used to attribute a crash to a join, and it differs from the December 16 campaign loads. The underlying cause of device loss is unknown.

### Local client without rendering (10:18 on CL-37147)

The visible host started normally and opened the campaign with F9. A temporary client harness used `-nullrhi` and invoked the same join routine from the entry menu with loopback. The harness was removed after it ran. The UI and human control on the client were not exercised.

- 10:18:15.588 host reported `players=1 connections=1 remote controller=nil`.
- 10:18:16.867 host recorded `players=2 connections=1` with a remote controller, a player pawn and `ack=nil`.
- 10:18:16.887 and 10:18:16.890 the client logged `ClientRestart` with `pawn=nil` twice, just like the December 16 attempts.
- 10:18:17.384 client received `RetryRestart` with a player pawn. Both sides recorded `players=2` and a matching pawn and acknowledgement on their respective controllers by 10:18:17.702. The initial nil restart is therefore insufficient to diagnose the remote failure.
- At 10:18:20.486 the client crashed. Dump `crash_2026_12_18_10_18_20.4868027.dmp` identifies PID 6760, access violation 0xC0000005 reading 0x1CC at game RVA 0x16A73E0, RCX 0x1C0, return RVA 0x52DF37C. Two December 11 dumps on CL-36765 show the same read address and RCX with getter 0x16A7390 and return 0x52DD60C. This reproduction required no weapon replication changes. A shared fault pattern does not establish that the same event triggered every crash.

### Candidate for the CL-37147 client crash

The caller reads a pointer at offset 0x468, adds 0x1C0 and calls a float getter at +0x0C. The register value at the fault implies a null source pointer. The older SDK identifies matching offsets for `PanelEnemyStats.HealthAttributes`, `HealthAndResistancesAttributeSet.CrystallizationSegments` and the segment widget at 0x600. These names are inferred until a new SDK confirms them.

The proposed join patch leaves the shared getter alone. A missing set skips only the initial segment display call. This may leave that indicator at its default value until a later refresh. It provides no missing attributes or replication. The guard checks the CL-37147 PE identity and the exact caller and getter instructions. The caller sequence was unique in the executable. Offline x64 emulation reproduced the missing-pointer fault, reached the normal continuation after the change, and matched the original UI arguments on ten populated samples. Zig compiled with warnings treated as errors. Candidate SHA-256 `aac9625dc60a49021fa126e5e116125ffa9ecb77907679ad9c663ea3cdd4270c`. Further runtime evidence is required.

### December 18 join retests

The patched builds reported `[vmcoop] enemy panel guard active RVA 0x52DF369` and `[vmcoop] done sites_patched base 0x3`. These lines confirm installation. They do not measure how often a missing attribute was encountered.

A temporary harness drove the mod's menu travel function and sampled both sides every 20 seconds. A rendered host and a client with rendering disabled ran on one PC. In every row the host showed `players=2 connections=1` with an acknowledged remote player character. Each client still had that character at controlled exit. Each time the host returned to `players=1 connections=0`. The timing below is from the client role logs, to the nearest logged second.

| Client log suffix | Route | Character acknowledged | Controlled exit |
| --- | --- | --- | --- |
| 105211-1 | v4, loopback | 10:52:13 | 10:53:58 |
| 105419-1 | v4, same host, local ZeroTier IPv4 | 10:54:22 | 10:56:06 |
| 110051-1 | v5, loopback | 11:00:54 | 11:02:15 |
| 110236-1 | v5, same host, loopback with 75 ms added each way | 11:02:39 | 11:04:00 |

The second route uses an address on the same PC. It does not exercise a ZeroTier peer. A temporary loopback-only forwarder added fixed delay on the fourth route. It recorded `closed, packets received from client=5920 host=6309`. This trial covers added delay only. Neither route tests the other PC's game, firewall, packet loss or routing.

Selected excerpts with object IDs and unrelated fields shortened:

```text
10:53:58 [CLIENT] controlled exit map=L01_Revival_World mode=client ... players=2 ... pawn=BP_PlayerCharacter_C_2147481786 ack=BP_PlayerCharacter_C_2147481786
10:54:22 [HOST] state ... players=2 connections=1 ... pawn=BP_PlayerCharacter_C_2147477744 ack=BP_PlayerCharacter_C_2147477744
11:01:55 tick=600 [CLIENT] heartbeat ... players=2 ... phase=character-acknowledged
11:03:39 tick=1800 [HOST] heartbeat ... players=2 connections=1 host ... phase=character-acknowledged remote ... phase=character-acknowledged
11:04:00 tick=788 [CLIENT] controlled exit ... players=2 ... phase=character-acknowledged
11:04:00 tick=1992 [HOST] state ... players=1 connections=0 host ... phase=character-acknowledged
```

A reversed setup failed to reach gameplay. With rendering disabled on the host, a visible client displayed LOADING. At 10:59:31 it still reported `pawn=BP_PlayerLoadingCharacter_C_2147481692 ack=BP_PlayerLoadingCharacter_C_2147481692`. This prompted the v5 phase field and continued client sampling. The temporary launch code and relay are absent from v5. No new UE4SS dump was found during these retests.

### Separate local profile and package

Ordinary test launches updated normal autosaves through 10:56. Pre-test backups were retained. Later tests used distinct user directories. The launcher copies local .sav, .sig, .bak and Windows .ini files once. It publishes the new directory after all copies succeed and reuses it on subsequent starts. Its checks identified a missing game, an incomplete profile and a running game. Tests with a path containing spaces confirmed independent subsequent writes.

On the normal v5 installation, the launcher prepared 17 local save files. The game command line contained `-UserDir` pointing to the VMCoop profile. Pressing F9 at the menu produced the following host log excerpts.

```text
15:01:30 tick=0 [HOST] LoadMap complete error= map=L01_Revival_World mode=listen ... players=1 connections=0 ... phase=loading
15:01:31 tick=9 [HOST] state map=L01_Revival_World mode=listen ... players=1 connections=0 ... phase=character-acknowledged
15:01:33 tick=21 [HOST] check map=L01_Revival_World mode=listen ... players=1 connections=0 ... phase=character-acknowledged
```

The game rendered the campaign and owned UDP 7777. After exit the comparison reported `Solo files unchanged, including timestamps`. Only the separate profile had changes to Autosave2.sav, Autosave2.sig, AutosaveRegistry.sav, Identity.sav and UserSettingsSaveGame.sav. This result is limited to this launcher run. The profile does not select or import the joining player's character on the host.

| Tested local artifact | SHA-256 |
| --- | --- |
| VMCoop-CL37147-Join-v5.zip | `8a683c7083515ab26dd521dad2621f4258a4e9bc9797de452756023c7bb0f6d4` |
| VMCoop.exe | `0d3a8f6febd58185b84025631d605cabcec7196c603e0b24f4af05ccee53cb69` |
| vmcoop_patch/dlls/main.dll | `aac9625dc60a49021fa126e5e116125ffa9ecb77907679ad9c663ea3cdd4270c` |
| vmcoop/Scripts/main.lua | `d2c3481c9bc751294989805ea1bfaea64790dd2e374853074c32c66a1a1ffdf2` |

The ZIP is an update for existing installations. Its CRC test and byte comparisons with the installed files passed. It includes the three files above and VMCoop-READ-ME.txt. It omits UE4SS, host configuration, test scripts and personal files.

## December 18 automatic export and stat restore

The CL-37147 v6 launcher reads SelectedSlotID from AutosaveRegistry.sav in the isolated co-op profile, verifies the selected save's signature and publishes the files before starting the game. A direct export and a launch against a disposable copy produced the same result. The launch reached GameEntry. A separate reader compared every emitted attribute and both byte arrays to the save.

```text
ready slot=2 build=37147 source_crc32=7bd2cd8f version=1 bytes=9405 crc32=d7b95271 actor=3423 attributes=119 ambiguous=1 effects=0 inventory=460 inventory_crc32=16060820 level=1.00 vigor=1.00 flasks=1.00
Verified 2 119 stats, all actor and inventory bytes, slot and VMSY CRCs
Solo files unchanged, including timestamps
```

HeadshotDamageMultiplier has two live owners and one disk entry. V6 skips the ambiguous key. Inventory data is stored separately. Only consume a fresh ready result with matching checksums. A failed export can leave older files in place. The three profile tests and both export tests passed, including bad signatures, invalid lengths, duplicate keys, nonfinite numbers and truncation. The ZIP passed byte and overlay checks.

| Local artifact | SHA-256 |
| --- | --- |
| VMCoop.exe | `027db17593feb262d0bf66e91ffd880b1018def7b6fadf4593964b6ed5f1ab13` |
| VMCoop-CL37147-Export-v6.zip | `b293744f8ca6eb7ce16db262016bcf16a8fcd8fe98a1cd41d68808c2a41c10dd` |

### Controlled restore checks

All checks below used disposable profiles with a separate test module. The gameplay ZIP excludes this module. The reflected GSCCore getter and setter each reported 60 parameter bytes, with a 56-byte attribute followed by a float. ImportText_Direct resolves the property and owner before the call. Each write checks the current pawn identity against its controller. No saved transform or raw TMap is applied.

The standalone run restored two values on the same pawn from the launcher's 9,405-byte export. The third sample still matched.

```text
phase=0 HealingFlasks saved=1.00 before=1.00 after=0.00 live=0.00
phase=0 VigorLevel saved=1.00 before=1.00 after=2.00 live=2.00
phase=1 HealingFlasks saved=1.00 before=0.00 after=1.00 live=1.00
phase=1 VigorLevel saved=1.00 before=2.00 after=1.00 live=1.00
phase=2 checks=1/1
```

The host then captured both pawns in a two-process session. The test identified the guest through the only client connection's owning controller and verified possession. The host saved its own snapshot before writing. Both files passed independent CRC checks. The host changed and restored the guest's two stats using the guest snapshot. Both processes completed five steps.

```text
capture role=0 bytes=9504 actor=3423 attributes=121 crc=eec143d0 flasks=1.00 vigor=1.00 ok=1
capture role=1 bytes=9504 actor=3423 attributes=121 crc=5ba6705c flasks=1.00 vigor=1.00 ok=1
step=1 target=0.00/2.00 after=0.00/2.00 host-sample-unchanged=1
step=2 target=1.00/1.00 after=1.00/1.00 host-sample-unchanged=1
step=4 remote=0000017EBD5EEDC0 flasks=1.00 vigor=1.00
step=4 ok=1
```

In a read-only client trial the client kept reporting 0/0 after host changes. With a client-side apply from the shared file, it retained both values. These are local stat reads, with no evidence of automatic engine replication.

```text
step=2 local=0000018C8E62DB80 flasks=0.00 vigor=0.00
step=3 local=0000018C8E62DB80 flasks=1.00 vigor=1.00
step=4 local=0000018C8E62DB80 flasks=1.00 vigor=1.00
step=4 ok=1
```

### Distinct guest on one PC

To distinguish import from merely seeing equal initial values, the v6 launcher exported a separate synthetic test slot with two flasks and Vigor 4. The test received the file through the local filesystem. Only those two fields were imported, with no actor deserialization. The game used disposable profiles for both processes.

```text
ready slot=2 build=37147 source_crc32=3dcb3628 version=1 bytes=439 crc32=7cdbc897 actor=150 attributes=3 ambiguous=1 effects=0 inventory=9 inventory_crc32=72db2954 level=7.00 vigor=4.00 flasks=2.00

host
step=1 remote=000001D0A37CC940 flasks=1.00 vigor=1.00
step=1 target=2.00/4.00 after=2.00/4.00 host-sample-unchanged=1
step=4 local=000001D205EE9280 flasks=1.00 vigor=1.00
step=4 remote=000001D0A37CC940 flasks=2.00 vigor=4.00
step=4 ok=1

client
step=1 local=000001E00DABDB80 flasks=0.00 vigor=0.00
step=1 client target=2.00/4.00
step=4 local=000001E00DABDB80 flasks=2.00 vigor=4.00
step=4 ok=1

[2026-12-18 16:22:07.0855264] Event loop end
[2026-12-18 16:22:14.1974860] Event loop end
```

All ten step results and all three snapshot CRCs passed. Both processes exited, the latest crash dump was still from 10:18:20 and the test mod was removed from Steam. The solo save comparison passed again. These checks cover only two values for a short session. The real disk and live samples contained the same DA_PlayersSaber and GA_LevelUp paths. Distinct equipment, abilities, visible gear, progress retention and transport to a different machine remain unverified.

## December 18 pre-login return and v7 recovery

The 16:29 two-PC test failed earlier than the December 16 campaign disconnects. The client never logged campaign travel. Both traces used join diagnostics v5. The host bound UDP 7777. Times below come from the respective PC clocks. Neither the host trace nor the client trace gives the cause or proves an executable match.

```text
client
16:29:48 tick=1 state map=GameEntry mode=client driver=nil
16:29:57 tick=76 check map=GameEntry mode=client driver=nil
16:30:05 tick=127 LoadMap begin map=GameEntry mode=standalone driver=nil
16:30:08 tick=127 LoadMap complete error= map=GameEntry mode=standalone driver=nil

host
16:29:50 tick=91 players=1 connections=1 ... remote controller=nil
16:30:50 tick=655 players=1 connections=0
16:30:58 tick=730 players=1 connections=1 ... remote controller=nil
16:31:58 tick=1295 players=1 connections=0
```

A separate local client on the same host reached two acknowledged characters at 16:35:28. Keep that event separate from the remote attempts. A temporary second port was closed without a peer test. The normal game endpoint remains UDP 7777.

V7 samples the pending driver's server connection on the client and the pending peer on the host. A delayed return to the standalone menu before reaching a campaign can trigger a single repeat of the original open command. The watcher cancels recovery on explicit departure, error hooks, new attempts or a map transition. A pending socket can remain alongside a new one, so the host logs all valid owning controllers. No packet contents, guest files or IP configuration are distributed.

### Recovery test

A temporary loopback relay stopped forwarding after the first two datagrams in each direction on the first attempt only. The client ran without rendering. With engine defaults the client returned after 60 seconds. It retried, but the host had been started at the title prompt and the guest only reached a loading pawn. The rendered host also showed LOADING despite logging a character. This is why the instructions require the full menu and a movement check.

For the next checks the host entered the full menu before F9 and reached the playable campaign. The test harness set the first pending client driver's timeouts to 17 seconds to reproduce the observed timing. It did not modify the retry driver. The first run logged two acknowledged characters at 21:00:29. The longer run used copies of the profiles and the final Lua code. Excerpts omit controller IDs.

```text
21:02:47 tick=11 pending driver=IpNetDriver_2147482030 ... initial=17.0 timeout=17.0 resolve=20.0
21:03:03 tick=161 LoadMap complete error= map=GameEntry mode=standalone driver=nil
21:03:03 tick=162 join returned to menu before login, retrying once in 5s
21:03:08 tick=212 retry 1/1 open 127.0.0.1:17781
21:03:09 tick=221 pending driver=IpNetDriver_2147481775 ... initial=60.0 timeout=60.0 resolve=20.0
21:03:11 tick=225 state map=L01_Revival_World mode=client ... players=2 ... phase=character-acknowledged
21:03:11 tick=456 state map=L01_Revival_World mode=listen ... players=2 connections=1 ... phase=character-acknowledged ... phase=character-acknowledged
21:04:30 tick=1200 heartbeat map=L01_Revival_World mode=listen ... players=2 connections=1 ... phase=character-acknowledged ... phase=character-acknowledged
21:04:44 tick=1112 retention map=L01_Revival_World mode=client ... players=2 ... phase=character-acknowledged
21:04:48 tick=1374 state map=L01_Revival_World mode=listen ... players=1 connections=0
```

The client retained the same acknowledged pawn for 93 seconds before the controlled disconnect. The host remained in the world. The client had no rendered window, so this test cannot verify the guest's view or controls. The setup simulated a single interruption. It does not show why the real peer left or that a persistent failure will recover. No new crash dump appeared. The co-op profile autosaved during the host tests. The original solo saves matched the earlier hash and timestamp inventory.

The v7 ZIP passed CRC, installed-file and overlay checks against the earlier UE4SS package. It preserves mods.txt and host_ip.txt. It contains no artificial timeouts, relay, automatic test triggers or saved data. The Lua 5.4 regression test covers the retry limit, cancellation paths, a map change and an old connection preceding an active controller.

| Local artifact | SHA-256 |
| --- | --- |
| VMCoop-CL37147-Join-v7.zip | `bfe0c0350dbab9a4a63bc94af3a5e48670f1ce5e42dab218ad5c6ccdab0ca41e` |
| vmcoop/Scripts/main.lua | `5c6f3ecef793d9363871c36e8283fab57ebc2602bd4f4e4b87df5fc657a33556` |
