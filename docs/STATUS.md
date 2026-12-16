# Valor Mortis Together status

Updated: 2026-12-16

## Verified
- M0 host/join works in two local instances; both pawns are controllable and visible.
- M1 capture requests drain from the EngineTick hook on the game thread. The 2026-12-16 09:44 log shows a stale SaveSubsystem detected, refreshed on the worker, then one queued `GetObjectSaveData` retry returning `bHasSaveData=1`, `ActorData.Num=3423`, and unit Transform scale.
- That runtime also found 10 live AttributeSets and captured 121 Base/Current pairs; the game's serialized `AttributeData` map had 120 entries. The API map is intentionally omitted from the portable snapshot.
- Source build `0A8E5263EB10D896D44DE3B4F10DA2EE14AF412ED6B8AB6C17F330ACBDC4ADE7` owned a copy of ActorData before releasing the ProcessEvent parameter buffer.

## Current M2 work
- Added `vmsync/blob.c` for the explicit little-endian `VMSY` v1 character frame, bounded decoding, and CRC32 validation. The frame carries Guid, Transform, saved-permanently flag, owned ActorData, live current attribute pairs, and copied ActiveEffectsData bytes.
- F7 now validates a decode round-trip and queues the finished `.vmb` bytes to the worker thread for an atomic write to `%LOCALAPPDATA%\Minotaur\Saved\SaveGames\vmcoop\character.vmb`.
- Updated source build SHA-256: `6170E0CAE0656FEB9CAC52416088C5A9D917A9F7CB24637A0AC489A6D6F7F8DA`; both the release build and a `-Wall -Wextra` build compile cleanly. It is installed at the Steam mod path; the prior DLL is backed up as `main.dll.pre-vmsy-20261216`. The prior log is archived and the active log cleared. Fresh codec round-trip and file output are pending the next F7 run.

## Unverified or blocked
- M2's apply gate is still open. F8 restore remains disabled after the earlier restore path caused fall-through/unsafe movement. The runtime resolver still reports `SetNumericAttributeBase` as unavailable (`fnSet=0`), so no attribute write-back is enabled.
- Do not begin M3 cross-pawn apply until the M2 capture/serialize/decode/apply gate has safe runtime evidence.
- Network transport, automatic pre-join transfer, per-player co-op persistence/write-back, full peer bodies/weapons/montages, enemy/world sync, and two-PC ZeroTier validation are not implemented or verified.
