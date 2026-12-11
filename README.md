# Valor Mortis Co-op (WIP)

A 2-player online co-op mod for **Valor Mortis** (UE 5.7, Steam). Host-authoritative,
built on UE4SS + a small native null-guard patch. Work in progress.

## Status
- Working: host becomes a listen server, a 2nd player connects into the same world,
  both players controllable and visible to each other.
- Next: sync each player's own character (weapons, abilities, attributes, level).

## Install (host and client)
1. Install [ZeroTier](https://www.zerotier.com/download/) on both PCs and join the same network
   (so the client can reach the host across the internet / behind CGNAT).
2. Extract `dist/vmcoop_friend_pkg.zip` and copy `dwmapi.dll` + the `ue4ss` folder into:
   `...\steamapps\common\Valor Mortis\ValorMortis\Binaries\Win64\`
3. Client only: edit `ue4ss\Mods\vmcoop\host_ip.txt` with the HOST's ZeroTier IP.
4. In-game: **host presses F9**, then **client presses F6** to join.

Uninstall: delete `dwmapi.dll` and the `ue4ss` folder.

## Layout
- `dist/` — installable package (what your friend downloads)
- `src/mod/vmcoop/` — the UE4SS Lua mod source
- `src/patch/patch.c` — the native null-guard patch (cross-compiled to a DLL with zig)
- `docs/` — dev notes & recon
