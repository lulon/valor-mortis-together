# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 capture gate and quiet-log gate pass.
- EngineTick post-hook installed at index 94. Per-pawn GetObjectSaveData startup capture returns true with `ActorData.Num=3423`, `AttributeData.Num=120` and valid-looking transform values (unit scale).

## M1 stability issue
- Repeated queued F7 capture intermittently crashes with AV in `VCRUNTIME140.dll+0x1BBC7`, attempting a vector read from address 0x2.
- Current experiment uses a fresh 0x120 heap parameter block for every GetObjectSaveData call; build hash `59701D743F738F876200B7D5D0D4BE4A1B1C2135E3679C9D3DE316B12BB7BFD4`.
- F8 restore remains disabled after fall-through-level behavior.

## Unverified
- UObject scanning on game thread, repeated capture stability, attribute-list extraction, versioned serialization, transport, write-back, import/export, cross-pawn apply, visuals, combat/world sync, real-PC testing.
