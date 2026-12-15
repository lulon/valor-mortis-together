# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 capture and quiet-log gates pass; F7 returned `ActorData.Num=3423`, `AttributeData.Num=120` on the rollback build.
- Prior EngineTick queue attempt: startup capture succeeded; subsequent F7 crashed with AV from null source in VCRUNTIME140.

## M1 retry, runtime pending
- Queue is rebuilt against GameEngine::Tick vtable index found from the verified per-build address, but drains after the original Tick returns.
- Rationale: avoid invoking save capture inside the active EngineTick body. This is an experimental change; no success claim until fresh log and dump check.
- Build hash `D73CD4AFC16CA9E1204162E19B2EBF8D4470E6CD34982FE81049C2798561D5E2`.

## Unverified
- Serialized blob codec, transport, write-back, cross-pawn apply, visuals, combat/world synchronization, and real-PC test.
- No Git metadata in the project folder.
