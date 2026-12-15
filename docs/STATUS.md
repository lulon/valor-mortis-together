# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 capture threshold and clean-log gate passed.
- M1 post-Tick hook installed at Engine vtable index 94.
- Startup, first F7, and second F7 all drained through logged queue items without crash; each reports `bHasSaveData=1`, `ActorData.Num=3423`.

## Known capture issue
- Startup capture reported `AttributeData.Num=120`; both repeated F7 captures reported `AttributeData.Num=0` in the same process.
- Character attribute map must be built from live AttributeSets for M2; raw save AttributeData is not reliable for repeated captures.

## M1 remaining
- F8 queued apply has not been runtime-tested under the post-Tick hook.
- Resolver/object scanning and hook installation still run on worker, so the broader all-UObject-on-game-thread requirement is not complete.

## Unverified
- Versioned serializer, network transport, persistent write-back, import/export, peer visuals, combat/world synchronization, and real-PC test.
