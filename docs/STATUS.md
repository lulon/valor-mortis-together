# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 capture gate and quiet-log gate pass.
- GameEngine post-Tick hook installs at index 94.
- Per-pawn GetObjectSaveData startup capture returns true, `ActorData.Num=3423`, `AttributeData.Num=120`, and transform scale=(1,1,1).

## M1 instability and current experiment
- Repeat queued F7 captures intermittently crash with AV in VCRUNTIME140 while reading from 0x2; fresh heap parameter buffers did not fix it.
- Current build clears and re-resolves runtime UObject/function pointers immediately before each queued capture, on the game thread, to test stale pointer/GC invalidation.
- Build hash `BCD5EDA176DBFD27FE59EBC12224F1CBFF78E79A434BA4C5D6171875A61B2554`.
- F8 restore remains disabled after fall-through-level behavior.

## Unverified
- Repeated capture stability, complete game-thread resolver bootstrap, attribute list construction, versioned serialization, transport, write-back, import/export, cross-pawn apply, visuals, combat/world sync, real-PC testing.
