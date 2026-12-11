# Valor Mortis 2P LAN Co-op — RECON (M0)

Target: Valor Mortis (One More Level / Lyrical Games), UE5, first-person soulslike, single-player.
Goal: host-authoritative 2-player LAN co-op, direct-IP + LAN discovery, no dedicated server, no anti-cheat.
Status of this doc: **static-analysis evidence only.** Items needing the running game are marked `[RUNTIME]`.

## 0. Two installs exist — target the Steam build

| | Game Pass / MS Store build | Steam build (TARGET) |
|---|---|---|
| Path | `D:\gry\Valor Mortis` | `C:\Program Files (x86)\Steam\steamapps\common\Valor Mortis` |
| Packaging | MSIX + XVC (GDK, full-trust Win32) | plain loose files |
| Shipping exe | `ValorMortisMSG-Win64-Shipping.exe` → **I/O error on read (XVC-encrypted)** | `ValorMortis-Win64-Shipping.exe` → **readable, MZ header** |
| Paks | inside encrypted container | loose `...\Content\Paks\*.pak/.ucas/.utoc` |
| Binaries/Win64 | protected ACL, non-writable, breaks MSIX signature | loose, writable |
| Mod verdict | NO-GO (encryption + package integrity + injection gating) | **GO** |

Decision: **all modding targets the Steam build.** The MS Store copy is left untouched.

## 1. Phase 0 findings (Steam build)

- **Anti-cheat — GO.** No EAC / BattlEye / EOS binaries anywhere in the tree. `NetworkFailure` handling present but no beacon system.
- **Engine — UE5, IoStore/Zen packaging.** `Content/Paks/*.utoc` carry IoStore TOC magic `-==--==--==--==-`; `pakchunk0/1` ~45 GB `.ucas`. Build stream is a licensee "Mino" CI (`++Mino+Prod-CI`), stock Epic engine source paths embedded. UE4SS supports UE 5.7, so the toolchain is viable.
- **Net stack — PRESENT, not stripped.** Compiled-in `.cpp` path strings prove the modules are linked:
  - `Engine\Source\Runtime\Engine\Private\RepLayout.cpp`
  - `Engine\Plugins\Online\OnlineSubsystemUtils\...\IpNetDriver.cpp`
  - `Engine\Source\Runtime\Engine\Private\DemoNetDriver.cpp`
  - Config keys: `NetDriverDefinitions`, `GameNetDriver`, `GameNetDriverReplicationSystem`.
  - Travel: `ServerTravel`, `ClientTravel`, `ClientTravelInternal`, `PendingNetGame`, `PendingLevel`, plus `ETravelFailure::*`.
  - Replication primitives + Iris: `RepLayout`, `RemoteRole`/`GetRemoteRole`, `FastArraySerializer`, `IrisFastArraySerializer`, `ReplicationStateDescriptor`, push-model.
- **Transport — IpNetDriver (UDP/IP).** `OnlineSubsystemSteam` + raw Steamworks interfaces (`SteamNetworkingSockets012`, `SteamNetworkingMessages002`, `SteamNetworkingUtils004`) are compiled in, but the **SteamSockets UE NetDriver plugin is NOT present** (`SteamSocketsNetDriver` = 0). → Use classic `IpNetDriver` direct-IP for LAN, which matches the goal. OSS-Steam remains available if NAT/session help is ever wanted (not needed on LAN).
- **Combat — Gameplay Ability System (GAS).** Heavy GAS footprint: `GameplayEffect` ×316, `GameplayTag` ×161, `GameplayCue` ×124, `GameplayAbility` ×86, `AttributeSet` ×17, `AbilitySystemComponent` ×19. Combat/damage/status almost certainly run through GAS. **This is the key finding** — GAS is multiplayer-first and carries its own replication (abilities, effects, attributes, cues, tags).

## 2. GO / NO-GO / DEGRADED

| Item | Verdict | Basis |
|---|---|---|
| 1. Anti-cheat | **GO** | none present |
| 2. Package mountability | **GO (Steam)** / NO-GO (Store) | loose readable paks + writable Binaries on Steam |
| 3. Class layout dump | **GO** `[RUNTIME]` | readable exe + UE4SS 5.7 → SDK dump at first launch |
| 4. Dormant netcode | **PRESENT, unregistered** | net modules linked; no game-actor replication registration evident (single-player) |

## 3. Architecture decision — Rung B, with a GAS shortcut

- **Rung C (own UDP protocol) — rejected.** The engine netcode is physically compiled in, not absent.
- **Pure Rung A (flip a listen server, actors already replicate) — rejected.** Single-player title; game actors are not pre-flagged for replication.
- **Rung B (netcode present but unregistered) — SELECTED.** Plan: construct a listen-server `IpNetDriver` (`open ?listen` / NetDriver construction), then register replication per-actor (`SetReplicates`, registered-subobject list). For combat specifically, lean on GAS's existing replication rather than hand-rolling — set the ASC replication mode and let abilities/effects/attributes replicate as designed.

## 4. Replication whitelist (refined from the prompt)

- **Player (manual):** transform, velocity, movement mode, montage/anim state, equipped weapon, camera pitch; movement client-predicted.
- **Combat (via GAS where possible):** health/stamina as replicated Attributes; fire/parry/dodge as GameplayAbilities + GameplayCues; damage as GameplayEffects. `[RUNTIME]` confirm combat is GAS-driven vs bespoke.
- **World (manual, host-authoritative):** enemy transform/health/aggro/target, boss phase, door/lever state, pickup consumption, interactable cooldowns, spawned projectiles.

## 5. Open items requiring the running game `[RUNTIME]`

1. Does an `IpNetDriver` actually construct and a listen server come up? (definitive A-vs-B proof)
2. Is combat GAS-driven end-to-end, or do bosses/enemies use bespoke C++/BP outside the ASC?
3. Pak AES encryption: `pakchunk0-Windows.utoc` has a non-zero field where `global.utoc` is zeroed — possible EncryptionKeyGuid. Confirm via UE4SS key dump; affects asset extraction / `~mods` cooking (not UE4SS Lua/C++ hooking).
4. Exact engine patch version (not in loose files; read at runtime).
