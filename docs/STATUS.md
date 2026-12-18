# Valor Mortis Together status

Updated December 18, 2026. Earlier observations in [NOTES.md](NOTES.md) refer to different builds and experiments.

## What the evidence supports

| Area | Result |
| --- | --- |
| Local play, CL-36765 | Two local processes shared a world with two controllable pawns. The peer view showed incomplete meshes and missing weapons. |
| Two PCs over ZeroTier, December 16 | Failed on four of four attempts. The client entered the campaign as a network client, received two nil pawn restarts, then returned to the standalone menu. The host reported no visible change. The reason is unknown. |
| Host startup, CL-37147 | Confirmed on December 18. Three patch sites installed. F9 opened the campaign, the host acknowledged a player character and the game bound UDP 7777. At 10:10:03 the trace read `mode=listen`, `players=1 connections=0`. |
| Local joins, CL-37147 | The pre-update client crashed about three seconds after joining. Four short connections with the new guard kept both character acknowledgements through controlled exits. One used the host PC's own ZeroTier IP and one used loopback with 75 ms of delay each way. Each had a rendered host and a client without rendering. No two-PC result yet. |
| Join diagnostics | V5 reports each controller's phase, connection changes, errors, restart events and heartbeats in separate role logs. A separate experiment with a host running without rendering left the visible client on the loading screen even with two acknowledged loading pawns. |
| Local save separation | VMCoop.exe on CL-37147 seeded 17 files, launched the game with a separate user directory and reached the campaign with F9. Five co-op files changed. Every original save folder file retained its hash and timestamp during the launcher test. Earlier ordinary launches updated the normal autosave. |
| F7 on CL-36765 | A queued capture survived stale-reference recovery. The latest 9,504-byte VMSY v1 export contains 3,423 actor bytes, 121 current attributes and zero effect bytes. CRC32 `e3be85e4` matches. |
| F8 on CL-36765 | Failed in all 11 measured PostLoad-only calls. Saved flasks 2, actual 1 before and after. Saved health 78, actual 100 before and after. Vigor did not change before the test so progression restore is unproven. |
| Native sync on CL-37147 | Unavailable. The Steam update moved the game functions. The old DLL is outside the Steam mods directory. The new source refuses unrecognized executables before using game addresses. |

## Blockers

- The December 16 client began leaving the campaign 118–149 ms after the first nil restart. Locally the same pair of nil restarts was followed by a successful retry about 498 ms later. No reason was received by the old client error hooks. Compare both role logs on matching versions.
- The null attribute crash in the inferred enemy status panel did not recur in the short local retests. There is no counter for the guarded branch. Two rendered processes previously triggered Direct3D device loss. See [the dump analysis](NOTES.md#candidate-for-the-cl-37147-client-crash).
- The previous sync worker performs object discovery and stale-reference refresh off the game thread. The queue handles save calls, but the full threading requirement remains open. The first matching player character may belong to a peer. Never apply to a pawn selected this way in multiplayer.
- The F8 experiment retains a process-local map and does not import the decoded VMSY attributes. The generated SDK on the old build has no reflected `SetNumericAttributeBase`. The combined restore previously caused a fall through the map. The same-pawn restore gate is open.
- Automatic character import, peer targeting, the character transport, persistent progress, a full peer body, equipment and animation sync remain unfinished. The separate local folder provides no cross-PC write-back. Enemy, combat and world state, reconnect with retained progress, the 30-minute soak and a release package have no passing end-to-end run.

## Next evidence

Repeat the v5 menu join on two machines. Compare the host connection count, remote controller, pawn phase, acknowledgement, logout, error reason and the client timeline. A working two-PC run requires control on both PCs and a stable connection. See the [run instructions](../README.md).

After an interruption, check the last change against the installed file hashes, game processes, newest role logs and Git status before resuming. A started run or a partial build is not a pass. The last completed local checks and artifact hashes are in [NOTES.md](NOTES.md#december-18-join-retests).
