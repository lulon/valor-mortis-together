# Valor Mortis Together

A 2-player online co-op mod for **Valor Mortis** (One More Level, UE 5.7, Steam).
Host-authoritative, built on [UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) plus a small
native null-guard patch. **Work in progress.**

## Status
- ✅ Host starts a listen server; a 2nd player connects into the same world.
- ✅ Both players are controllable and visible to each other.
- ✅ Native F7 capture runs through the game-thread queue and refreshes stale UObject references off-thread.
- ✅ F7 now exports a versioned `.vmb`; a fresh runtime capture validated the codec round-trip and CRC for 3,423 ActorData bytes and 121 attributes.
- ⚠️ Same-pawn apply is still unverified. The installed DLL keeps F8 disabled; the next source build has a transform-suppressed `PostLoadActorData` trial that still needs a runtime check.
- 🔜 Import/apply, pre-join character transfer, and separated per-player co-op persistence are not implemented yet.

## Install (host and client)
1. Install [ZeroTier](https://www.zerotier.com/download/) on both PCs and join the same
   network, so the client can reach the host across the internet / behind CGNAT.
2. Download the latest **[Release](../../releases)** package and extract it.
3. Copy `dwmapi.dll` and the `ue4ss` folder into:
   `...\steamapps\common\Valor Mortis\ValorMortis\Binaries\Win64\`
4. **Client only:** edit `ue4ss\Mods\vmcoop\host_ip.txt` with the HOST's ZeroTier IP.
5. In-game: **host presses F9** to host, then **client presses F6** to join.

Uninstall: delete `dwmapi.dll` and the `ue4ss` folder.

## Source layout
- `src/mod/vmcoop/` — the UE4SS Lua co-op mod (host/join/diagnostics)
- `src/patch/patch.c` — native null-guard that stops the host crashing when a 2nd player joins
- `src/patch/build.sh` — cross-compile the patch to a Windows DLL with zig
- `vmsync/` — native save resolver/capture DLL source; build with `cd vmsync && ./build.sh`
- `docs/` — recon + development notes

The sync DLL is experimental and is not included in the release package. In the current source, F7 captures and exports a `.vmb` snapshot to `%LOCALAPPDATA%\Minotaur\Saved\SaveGames\vmcoop\character.vmb`. F8 restore is disabled because the earlier restore path caused unsafe movement/physics behavior. Import and network transfer are not implemented yet.

## Build the patch from source
```
cd src/patch && ./build.sh
```
Produces `main.dll` → place at `ue4ss/Mods/vmcoop_patch/dlls/main.dll`.
A prebuilt copy ships inside each Release package.
