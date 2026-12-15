# Valor Mortis Together status

Updated: 2026-12-15

## Verified
- M0 capture gate and quiet-log gate pass. Worker-thread M0 build repeatedly captured ActorData and attributes in prior logs.

## Safety / M1
- Queued EngineTick captures were intermittent: some repeat captures succeeded; F7 later crashed with AV in VCRUNTIME140 during vector read at address 0x2.
- EngineTick hook/queue removed from current source. F7 reverted to the prior worker-thread capture path, which is not M1 compliant but was the last repeated-capture path without observed crash.
- F8 restore calls disabled after user observed falling through the level; captured Transform is unvalidated.
- New safety build hash `2B6B59FA212BB2DD13543565A45F14C127061289F794D2A6AE22B82B6DD89CBB`.

## Unverified
- Game-thread safety, versioned blob serializer, transport, write-back, import/export, cross-pawn apply, visuals, combat/world sync, real-PC testing.
- Project directory has no Git metadata; source mirror branch is available on GitHub.
