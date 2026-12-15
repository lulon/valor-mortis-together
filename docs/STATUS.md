# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 resolver and F7 capture gate pass.
- Captured Transform restore is disabled after F8 caused the player to fall through the level.
- UE4SS resolves GameEngine::Tick at per-build vtable index 94. Pre-Tick queue caused intermittent repeat-capture crashes; post-Tick queue passed some captures but also later crashed when using GetPlayerSaveData.

## Current M1 experiment, runtime pending
- Queued capture now calls `GetObjectSaveData` with the pawn SaveHandler, not the global `GetPlayerSaveData` function.
- Object dump confirms parameter layout: SaveComponent @ 0x00, Data @ 0x10, ReturnValue @ 0x110; 0x120 params allocation.
- Build hash `C350496D943A6C3831C47558EECD1300C65AAFB119E5D2F5975A2F783E2F4F55`.
- Awaiting fresh log; no safety claim yet.

## Unverified
- Full object scanning on game thread, versioned blob codec, transport, write-back, import/export, cross-pawn apply, visuals, combat/world synchronization, and real-PC test.
