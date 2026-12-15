# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 capture gate and quiet-log gate pass.
- Post-Tick EngineTick hook installs at GameEngine vtable index 94.
- Per-pawn GetObjectSaveData returned true for startup and F7 captures; both report `bHasSaveData=1`, `ActorData.Num=3423`; first `AttributeData.Num=120`, repeat `0`. No crash in latest run.
- CXXHeaderDump confirms FTransform is 0x60 with Rotation @0, Translation @0x20, Scale3D @0x40. Restore remains disabled after prior fall-through-level observation.

## Current diagnostic build
- Adds transform component logging using the confirmed layout so the fall-through issue can be traced.
- SHA-256 `239610DE317305D9244AAB14FD891B13D74C72DA259EFB5EA0A71E6ADB0BFD1E`.
- Runtime verification pending.

## M1 remaining
- UObject resolver scans still run on worker, so game-thread safety is not fully complete.
- Queue repeated capture has intermittent historical crashes; latest per-pawn capture run is stable so far.

## Unverified
- Versioned blob codec, transport, write-back, import/export, cross-pawn apply, visuals, combat/world synchronization, and real-PC test.
