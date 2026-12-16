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
- Updated source build SHA-256: `6170E0CAE0656FEB9CAC52416088C5A9D917A9F7CB24637A0AC489A6D6F7F8DA`; both the release build and a `-Wall -Wextra` build compile cleanly. It is installed at the Steam mod path; the prior DLL is backed up as `main.dll.pre-vmsy-20261216`.
- Fresh runtime proof at 10:09: stale SaveSubsystem detected, worker refresh resolved it, and F7 retried on the game thread. The log reports `VMSY codec round-trip ok version=1 actor=3423 attributes=121 effects=0 crc32=d1995623 bytes=9504`, followed by the worker writing `character.vmb`.
- Independently parsed `%LOCALAPPDATA%\Minotaur\Saved\SaveGames\vmcoop\character.vmb`: 9,504 bytes, version 1/type 1, ActorData 3,423 bytes, 121 attributes, effects 0, CRC32 `d1995623`; file SHA-256 `d77f748e2e5acf88a29ddc5285ad2decc5c7382e85237061c12bcdc5cfff59e2`. This verifies capture/encode/decode/file output only; same-pawn apply remains unverified.

## Unverified or blocked
- M2's apply gate is still open. After the earlier combined restore caused fall-through/unsafe movement, the installed trial calls only `PostLoadActorData`, temporarily turns off SaveHandler transform/component/effect flags, and leaves attribute saving on; it deliberately skips `TryLoadData`. Build SHA-256 `3812EFD85188F9F3FB874F3287B5827A63685926B78612BC2618DDF5C5992FA2`; it is installed but not yet runtime-tested.
- The requested `SetNumericAttributeBase` lookup is not a reflected UFunction in this build's object dump (`fnSet=0`), although Epic documents it as a native C++ API method. The ProcessEvent route from the task cannot resolve it; a verified native call target or safe reflected fallback is still needed for portable attribute import.
- Do not begin M3 cross-pawn apply until the M2 capture/serialize/decode/apply gate has safe runtime evidence.
- Network transport, automatic pre-join transfer, per-player co-op persistence/write-back, full peer bodies/weapons/montages, enemy/world sync, and two-PC ZeroTier validation are not implemented or verified.
