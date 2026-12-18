# Valor Mortis Together

Experimental two-player co-op for the Steam version of Valor Mortis. Unreal hosts the world through a listen server. This branch is for development and diagnosis.

Two local instances previously shared a playable world. In the December 16 ZeroTier test, the client loaded the campaign and immediately returned to the menu on all four attempts. After the December 18 Steam update, a local client joined and acknowledged its character, then crashed. See [current status](docs/STATUS.md) and [runtime evidence](docs/NOTES.md).

## Check a join

Use the same Steam build, UE4SS version and mod files on both PCs. The December 18 diagnostic update contains **only the Lua script**. It requires an existing UE4SS and vmcoop_patch installation. Keep old vmcoop_sync DLLs out of the active Mods directory.

1. With the game closed, copy [main.lua](src/mod/vmcoop/Scripts/main.lua) to `ValorMortis\Binaries\Win64\ue4ss\Mods\vmcoop\Scripts\main.lua` on both PCs. If using the diagnostic ZIP, extract into `Win64` and replace that one file. Preserve the client’s `host_ip.txt`.
2. Connect both PCs to the same ZeroTier network. On the client, put the host's assigned IPv4 address in `ue4ss\Mods\vmcoop\host_ip.txt`. A port suffix is optional. For a test with two processes on one PC, use `127.0.0.1` instead. F6 rereads the file on every attempt.
3. Launch the host, press **F9** once and wait for a controllable character. This opens the first campaign map. The host trace should show `mode=listen` and `AcknowledgePossession` for a player character.
4. In the client's main menu press **F6** once. Leave the game open for at least ten seconds. Check whether both players can move in the same world.
5. Keep the matching `vmcoop-HOST-*.log` and `vmcoop-CLIENT-*.log` from each PC's `ue4ss\Mods\vmcoop` directory. When sharing files, include only the relevant attempt. If missing, check `ue4ss\UE4SS.log` for `join diagnostics v4 loaded` and script errors.

## Reading the logs

- A host with `mode=listen`, `players=1` and `connections=0` is waiting for a peer.
- `connections=1` shows that the driver saw a peer. Check whether `remote controller`, `pawn` and `ack` become populated. Compare them with the client's local controller and pawn timeline. Object names can differ across machines.
- `mode=client` followed by `mode=standalone` on the entry map means the session did not persist. Look for an error, a kick, a logout or a drop in the host connection count. An individual `pawn=nil` while a level loads is inconclusive.
- `vmcoop_patch_status.txt` in Win64 records patch installation. The tested host reported `done sites_patched base 0x3`. This file has no join events. An old `vmcoop_sync.log` only covers save experiments.
- Each trace logs state changes and a timed check. The host watches while listening. The client samples the first 30 seconds of game time. Event hooks continue afterward. `tick` counts sampling callbacks, which can pause while loading.

## Character saves

The CL-36765 **F7** experiment exported a VMSY file at `%LOCALAPPDATA%\Minotaur\Saved\SaveGames\vmcoop\character.vmb`. It is a development snapshot. The **F8** restore trial failed. Import, automatic transfer and per-player persistence are unfinished. Keep the original game saves. The reviewed Steam installation stores autosaves under `%LOCALAPPDATA%\ValorMortis\Saved\SaveGames`.

## Source and build

- [Lua mod](src/mod/vmcoop) handles host, join and connection logging. The client address in source is for local testing.
- [Native join patch](src/patch/patch.c) guards three matching host sites and includes an experimental check for the CL-37147 client crash. Build with Zig via `sh build.sh` from `src/patch`. Its target is `ue4ss/Mods/vmcoop_patch/dlls/main.dll`.
- [Experimental sync](vmsync) builds with `sh build.sh` from `vmsync` using Python's ziglang package. The worker requires the CL-36765 executable hash. Its fixed addresses are incompatible with CL-37147.

The working host setup uses UE4SS v4.0.0 experimental g69732ea2 with `dwmapi.dll` and `ue4ss` beside the shipping executable. Enable `vmcoop_patch : 1` and `vmcoop : 1` in `ue4ss/Mods/mods.txt`. Build products and personal game data stay outside the source tree.
