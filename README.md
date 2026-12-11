# Valor Mortis Together

A 2-player online co-op mod for **Valor Mortis** (One More Level, UE 5.7, Steam).
Host-authoritative, built on [UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) plus a small
native null-guard patch. **Work in progress.**

## Status
- ✅ Host starts a listen server; a 2nd player connects into the same world.
- ✅ Both players are controllable and visible to each other.
- 🔜 Sync each player's own character (weapons, abilities, attributes, level).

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
- `docs/` — recon + development notes

## Build the patch from source
```
cd src/patch && ./build.sh
```
Produces `main.dll` → place at `ue4ss/Mods/vmcoop_patch/dlls/main.dll`.
A prebuilt copy ships inside each Release package.
