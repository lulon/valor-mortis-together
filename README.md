# Valor Mortis Together

Experimental two-player co-op for the Steam version of Valor Mortis. Unreal hosts the world through a listen server. This branch is for development and diagnosis.

The CL-37147 join update survived four short local connections with a graphical host and a client running without rendering. These included a reconnect through the same PC's ZeroTier address and a loopback test with 75 ms of delay each way. On December 18 the two-PC attempt returned to the menu before login. V7 adds pending connection diagnostics and one automatic retry. A real two-PC session remains unverified. See [current status](docs/STATUS.md) and [runtime evidence](docs/NOTES.md).

## Check a join

Use Steam build **27487640 / CL-37147**, matching UE4SS and the same mod files on both PCs. The [v7 join update](docs/JOIN-v7.txt) includes the v6 export launcher and the CL-37147 patch. It requires an existing UE4SS installation. Keep old vmcoop_sync DLLs outside the active Mods directory. Back up your game saves first.

1. With the game closed, extract `VMCoop-CL37147-Join-v7.zip` into `ValorMortis\Binaries\Win64` on both PCs. Merge the folders and replace the launcher, Lua script and patch DLL. The archive leaves `host_ip.txt` and `mods.txt` alone. Build paths are below if installing from source.
2. Connect both PCs to the same ZeroTier network. On the client, put the host's assigned IPv4 address in `ue4ss\Mods\vmcoop\host_ip.txt`. A port suffix is optional. For a test with two processes on one PC, use `127.0.0.1` instead. F6 rereads the file on every attempt.
3. Keep Steam running and use **VMCoop.exe** in Win64 on each PC for a separate local profile. Both players must pass the **Press Any Button** screen and reach the menu with Continue or Start Game. The host presses **F9** once and waits for a controllable character in the first campaign map. Dismiss any tutorial and confirm movement before inviting the client. A logged acknowledgement alone can coexist with a loading screen.
4. In the client's main menu press **F6** once. The client can join directly. If returned to the menu before login, wait there without pressing F6 again. After joining, leave both games open for at least 90 seconds. Check whether both players can move in the same world.
5. Keep the matching `vmcoop-HOST-*.log` and `vmcoop-CLIENT-*.log` from each PC's `ue4ss\Mods\vmcoop` directory. Traces can include local addresses. If missing, check `ue4ss\UE4SS.log` for `join diagnostics v7 loaded` and script errors.

V7 retries the original address once about five seconds after an unexplained menu return during login. It requires a pending join lasting at least ten seconds. An explicit error hook, kick or successful map transition cancels recovery. A new F6 starts a new attempt.

## Reading the logs

- `pending driver=` describes the temporary connection before login. `received` is the driver’s LastReceiveTime, meaningful only within that driver. Look for changes. A retry stays in the same file.
- A host with `mode=listen`, `players=1` and `connections=0` is waiting for a peer.
- `connections=1` shows that the driver saw a peer. Check whether `remote controller`, `pawn` and `ack` become populated. Compare them with the client's local controller and pawn timeline. Object names can differ across machines.
- `mode=client` followed by `mode=standalone` on the entry map means the session did not persist. Look for an error, a kick, a logout or a drop in the host connection count. An individual `pawn=nil` while a level loads is inconclusive.
- `vmcoop_patch_status.txt` in Win64 records patch installation. The tested host reported `done sites_patched base 0x3`. This file has no join events. An old `vmcoop_sync.log` only covers save experiments.
- A loading character can also be acknowledged. `phase=loading` identifies that temporary pawn. Check for `phase=character-acknowledged` on both host and remote controllers, then verify control in game.
- Each trace logs changes, a timed check and a heartbeat every 600 sampling callbacks while connected. `tick` counts callbacks, which can pause during loads. Each unsuccessful attempt stops polling after about 90 seconds of game time.

## Character saves

The optional launcher copies local saves and Windows settings into `%LOCALAPPDATA%\VMCoop\Profile` on first use. Later launches reuse that folder. It passes `-UserDir` to the game and never copies anything back. Use Steam normally for solo play. **F9 and F6 alone do not redirect saves.** Starting a co-op session through the ordinary Steam launch can update solo autosaves.

Each launch of **VMCoop.exe** checks the co-op registry's selected slot and its checksum before exporting into `%LOCALAPPDATA%\VMCoop\Profile\Transfer`. To refresh without launching, run `VMCoop.exe --export` with the game closed. A new profile can launch without a save. Missing or unsupported data prevents export.

- Check the current run's `status.txt`. Only a fresh `ready` entry confirms that the two files belong together. Old output may remain after a failed export.
- `character.vmb` holds VMSY v1 actor bytes and unambiguous named stats. The disk format collapses the melee and ranged headshot multipliers into a single key. The exporter skips it. Nonempty tagged effects, component arrays and compressed actor data are unsupported.
- `inventory.bin` preserves the separate serialized inventory and weapon upgrade data. The game still chooses the network character. Sending these files to another PC and saving progress back to it are unfinished.

The CL-36765 **F7** experiment exported a VMSY file at `%LOCALAPPDATA%\Minotaur\Saved\SaveGames\vmcoop\character.vmb`. It is a development snapshot. The **F8** restore trial failed. Import, automatic transfer and per-player persistence are unfinished. Keep the original game saves. The reviewed Steam installation stores autosaves under `%LOCALAPPDATA%\ValorMortis\Saved\SaveGames`.

## Source and build

- [Lua mod](src/mod/vmcoop) handles host, join and connection logging. Copy the script to `ue4ss/Mods/vmcoop/Scripts/main.lua`. The client address in source is for local testing.
- [Profile launcher](src/launcher) builds with `sh build.sh` from `src/launcher`. Place `VMCoop.exe` beside the shipping executable. `VMCoop.exe --prepare` checks the game build and prepares the local profile without starting the game.
- [Native join patch](src/patch/patch.c) guards three matching host sites and includes an experimental check for the CL-37147 client crash. Build with Zig via `sh build.sh` from `src/patch`. Its target is `ue4ss/Mods/vmcoop_patch/dlls/main.dll`.
- [Experimental sync](vmsync) builds with `sh build.sh` from `vmsync` using Python's ziglang package. The worker requires the CL-36765 executable hash. Its fixed addresses are incompatible with CL-37147.
- [Native stat checks](src/character) use UE4SS reflection on the game thread in a [disposable integration test](tests/peer). The test module is excluded from gameplay installations.

The working host setup uses UE4SS v4.0.0 experimental g69732ea2 with `dwmapi.dll` and `ue4ss` beside the shipping executable. Enable `vmcoop_patch : 1` and `vmcoop : 1` in `ue4ss/Mods/mods.txt`. Build products and personal game data stay outside the source tree.

On Windows without `sh`, run the `python -m ziglang cc` line from each build script in PowerShell in its source directory. With the game closed, run `python tests/profile.py "C:\path\to\Win64\VMCoop.exe" -v` from the repository root to test the installed launcher. These checks use temporary profiles and never start the game.
Run `python tests/export.py "C:\path\to\Win64\VMCoop.exe" -v` for selected-slot export and damaged input tests.
Run `lua tests/join.lua` with Lua 5.4 from the repository root to verify retry and cancellation behavior without a game.
