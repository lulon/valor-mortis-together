# Valor Mortis Together status

Updated December 18, 2026. Earlier observations in [NOTES.md](NOTES.md) refer to different builds and experiments.

## What the evidence supports

| Area | Result |
| --- | --- |
| Local play, CL-36765 | Two local processes shared a world with two controllable pawns. The peer view showed incomplete meshes and missing weapons. |
| Two PCs over ZeroTier, December 16 | Failed on four of four attempts. The client entered the campaign as a network client, received two nil pawn restarts, then returned to the standalone menu. The host reported no visible change. The reason is unknown. |
| Host startup, CL-37147 | Confirmed on December 18. Three patch sites installed. F9 opened the campaign, the host acknowledged a player character and the game bound UDP 7777. At 10:10:03 the trace read `mode=listen`, `players=1 connections=0`. |
| Local play, CL-37147 | In the first run the host lost its Direct3D device 41 seconds before F6. In the next run, a client with rendering disabled joined from the menu. Both logs showed two players and acknowledged possession. That client crashed about three seconds later. |
| Join diagnostics | Verified in both processes. V4 logs the map, driver, players, connection count, remote controller, pawn, acknowledgement and restart events. Each attempt writes a separate role log. |
| F7 on CL-36765 | A queued capture survived stale-reference recovery. The latest 9,504-byte VMSY v1 export contains 3,423 actor bytes, 121 current attributes and zero effect bytes. CRC32 `e3be85e4` matches. |
| F8 on CL-36765 | Failed in all 11 measured PostLoad-only calls. Saved flasks 2, actual 1 before and after. Saved health 78, actual 100 before and after. Vigor did not change before the test so progression restore is unproven. |
| Native sync on CL-37147 | Unavailable. The Steam update moved the game functions. The old DLL is outside the Steam mods directory. The new source refuses unrecognized executables before using game addresses. |

## Blockers

- The December 16 client began leaving the campaign 118–149 ms after the first nil restart. Locally the same pair of nil restarts was followed by a successful retry about 498 ms later. No reason was received by the old client error hooks. Compare both role logs on matching versions.
- The new client crash involved a null attribute pointer in what appears to be the enemy status panel. A guard for CL-37147 passed offline instruction checks. It has no in-game result yet. See [the dump analysis](NOTES.md#candidate-for-the-cl-37147-client-crash).
- The previous sync worker performs object discovery and stale-reference refresh off the game thread. The queue handles save calls, but the full threading requirement remains open. The first matching player character may belong to a peer. Never apply to a pawn selected this way in multiplayer.
- The F8 experiment retains a process-local map and does not import the decoded VMSY attributes. The generated SDK on the old build has no reflected `SetNumericAttributeBase`. The combined restore previously caused a fall through the map. The same-pawn restore gate is open.
- Automatic character import, peer targeting, the character transport, persistent progress, separate co-op slots, a full peer body, equipment and animation sync remain unfinished. Enemy, combat and world state, reconnect, the 30-minute soak and a release package have no passing end-to-end run.

## Next evidence

Run the same F6 menu join locally and on two machines. Compare the host connection count, remote controller, pawn, acknowledgement, logout, error reason and the client timeline. A working two-PC run requires control on both PCs and a stable connection. See the [run instructions](../README.md).
