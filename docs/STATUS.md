# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 resolver/capture and quiet-log gates pass.
- M1 EngineTick hook installs at vtable index 94; post-Tick queue drain avoids the previous repeat-capture crash on this attempt.
- Startup queued capture reports `bHasSaveData=1`, `ActorData.Num=3423`, `AttributeData.Num=120`.
- F7 queued capture reports `bHasSaveData=1`, `ActorData.Num=3423`, `AttributeData.Num=0`.

## M1 still under verification
- Repeat F7 did not crash on post-Tick path, but empty AttributeData indicates a capture inconsistency.
- F8 queued apply has not been runtime-tested under this queue.
- Do not start M2 until the queue gate is established and this inconsistent result is understood.

## Unverified
- Serialized blob codec, transport, write-back, cross-pawn apply, visuals, combat/world synchronization, and real-PC test.
- Project directory has no Git metadata.
