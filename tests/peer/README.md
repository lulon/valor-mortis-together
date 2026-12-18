# Two-process character regression

This developer fixture changes a disposable guest's flask count and Vigor. It is excluded from all normal builds. Run only on an isolated local test setup with separate copies of the game profile, no outside players and empty test output. The host and client share a file on one PC. This is a local check for the character code before network transport.

1. With the game closed, verify the CL-37147 executable SHA-256 `96fa0739745fd313451c74ce15320fe8564f55daa8e2351f30b53f674e43e759` and UE4SS g69732ea2 SHA-256 `20073290c9446a832c69dd8bdb89c48419b84a69ced61e90c4d2d90d07551f69`. Use the tested join patch. Exclude the old sync worker.
2. Build from the repository root with the command below. Place the resulting DLL under `Win64/ue4ss/Mods/vmcoop_character_check/dlls/main.dll`, the Lua file under `vmcoop_character_check/Scripts/main.lua` and an empty `enabled.txt` at the test mod root.
3. Make two temporary copies of the profile under separate directories named `character-transfer/Trial` and `character-transfer/Client`, each with its own `Saved` subdirectory. Do not point either at a real profile.
4. Launch the shipping game from Win64 with `-VMCharacterCheck -UserDir="<absolute path to character-transfer\Trial>" -windowed -ResX=1280 -ResY=720 -nosound -nosplash`. Wait for `[vmtrial] listening` in UE4SS.log and UDP 7777 bound by that process.
5. Launch the client from Win64 with `-VMCharacterCheck -VMTestClient -UserDir="<absolute path to character-transfer\Client>" -nullrhi -unattended -nosound -nosplash`. Both games exit automatically. Wait for both processes to finish, then move the entire fixture outside Mods. Keep its two logs and snapshots private.
6. Both logs must have five successful steps with stable per-process identities. The host must capture both players before changing the guest, report unchanged local samples, restore from the guest's own file and retain the result. The client must read back the expected values on the last two samples. Recheck the live save directory and crash dump timestamps.

```sh
python -m ziglang cc -target x86_64-windows-gnu -shared -O2 -Wall -Wextra -Werror -s -I vmsync -I src/character -o main.dll tests/peer/check.c src/character/stats.c vmsync/codec.c -lkernel32 -luser32
```

The script calls the pinned module through Lua's native loader on the game thread. The fixture synchronously reads small test files for this regression. Production transfer needs worker-managed IO and a handoff to the game thread. The DLL has no general input path or normal gameplay hotkey.

## Import a distinct guest

For a separate run, repeat setup with a clean fixture. Before starting either process, use the v6 launcher to export a temporary synthetic character from the repository root.

```powershell
python -B tests/peer/guest.py "$win64\VMCoop.exe" "$win64\ue4ss\Mods\vmcoop_character_check\incoming.vmb"
```

Set `$win64` to the game's absolute Win64 folder. Add `-VMGuestExport` to **both** command lines. The synthetic profile exists only during export. Its actor bytes are dummy data and must never be passed to the game. The check reads only HealingFlasks and VigorLevel from the validated frame. Both must differ from the guest's initial values on the host. Step 0 backs up both live pawns. Step 1 applies 2 flasks and Vigor 4 to the guest on each side. Steps 2 through 4 must retain both values with unchanged host samples. Keep the two logs and all three snapshots outside the mod directory after the run.
