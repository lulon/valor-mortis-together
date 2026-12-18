# Valor Mortis Together status

Updated December 18, 2026. Earlier observations in [NOTES.md](NOTES.md) refer to different builds and experiments.

## What the evidence supports

| Area | Result |
| --- | --- |
| Local play, CL-36765 | Two local processes shared a world with two controllable pawns. The peer view showed incomplete meshes and missing weapons. |
| Two PCs over ZeroTier, December 16 | Failed on four of four attempts. The client entered the campaign as a network client, received two nil pawn restarts, then returned to the standalone menu. The host reported no visible change. The reason is unknown. |
| Host startup, CL-37147 | Confirmed on December 18. Three patch sites installed. F9 opened the campaign, the host acknowledged a player character and the game bound UDP 7777. At 10:10:03 the trace read `mode=listen`, `players=1 connections=0`. |
| Local joins, CL-37147 | The pre-update client crashed about three seconds after joining. Four short connections with the new guard kept both character acknowledgements through controlled exits. One used the host PC's own ZeroTier IP and one used loopback with 75 ms of delay each way. Each had a rendered host and a client without rendering. See the December 18 two-PC result below. |
| Two PCs over ZeroTier, December 18 | The client stayed on GameEntry and returned to standalone after about 17 seconds. The host recorded two 60-second connections without a remote controller. Neither yielded a second player. The precise cause is unknown. |
| [V7 local recovery](NOTES.md#december-18-pre-login-return-and-v7-recovery) | In a controlled interruption with a 17-second first timeout, the client retried once and held its acknowledged character for 93 seconds. The rendered host remained in the campaign after the guest quit. The client ran without rendering. Two-PC recovery awaits a retest. |
| Join diagnostics | V7 records pending driver details and retries once on a qualifying menu return. V5 reports each controller's phase, connection changes, errors, restart events and heartbeats in separate role logs. A separate experiment with a host running without rendering left the visible client on the loading screen even with two acknowledged loading pawns. |
| Local save separation | VMCoop.exe on CL-37147 seeded 17 files, launched the game with a separate user directory and reached the campaign with F9. Five co-op files changed. Every original save folder file retained its hash and timestamp during the launcher test. Earlier ordinary launches updated the normal autosave. |
| F7 on CL-36765 | A queued capture survived stale-reference recovery. The latest 9,504-byte VMSY v1 export contains 3,423 actor bytes, 121 current attributes and zero effect bytes. CRC32 `e3be85e4` matches. |
| F8 on CL-36765 | Failed in all 11 measured PostLoad-only calls. Saved flasks 2, actual 1 before and after. Saved health 78, actual 100 before and after. Vigor did not change before the test so progression restore is unproven. |
| Automatic export, CL-37147 | V6 exported the co-op profile's selected slot before launch. The verified sample had 119 unambiguous stats, 3,423 actor bytes and 460 inventory bytes. The two headshot multipliers share one disk key and are skipped. The export can run without opening a solo world. |
| Native stat restore, CL-37147 | The separate [developer check](../tests/peer) uses UE4SS reflection on the game thread. The host captured 121 live stats per pawn, changed the guest's HealingFlasks and VigorLevel and restored both from the guest snapshot. The host's two samples stayed unchanged. The client needed a separate apply. |
| Distinct guest, CL-37147 | In a [second local run](NOTES.md#distinct-guest-on-one-pc) both processes applied a synthetic guest export. Both retained 2 flasks and Vigor 4 for the guest. The host remained at 1 flask and Vigor 1. |
| Gameplay installation, CL-37147 | The launcher exports locally. The v7 join script and CL-37147 patch are installed. The old address-based sync DLL and the developer check are excluded. There is no automatic gameplay import or write-back yet. |

## Blockers

- The December 18 menu return occurred before any campaign load on the client. A local interruption with a shortened first client timeout reproduced the timeline. V7 recovered in that controlled setup. The original cause and the effect of this retry on a real ZeroTier link remain unknown. Compare pending connection samples and both role logs on the next attempt.
- The December 16 client began leaving the campaign 118–149 ms after the first nil restart. Locally the same pair of nil restarts was followed by a successful retry about 498 ms later. No reason was received by the old client error hooks. Compare both role logs on matching versions.
- The null attribute crash in the inferred enemy status panel did not recur in the short local retests. There is no counter for the guarded branch. Two rendered processes previously triggered Direct3D device loss. See [the dump analysis](NOTES.md#candidate-for-the-cl-37147-client-crash).
- Do not deploy the CL-36765 worker on CL-37147. The old F8 experiment used a process-local map and the combined restore caused a fall through the map. The newer test resolves controller possession and uses reflected attribute setters without restoring the transform.
- The two-field round trip passed locally. The fixture shares a file between processes and uses a client without rendering. No network character transport, equipment or ability transfer, automatic progress write-back or reconnect persistence has been verified. A full peer body, animations, combat, world state, the 30-minute soak and a release package remain open.

## Next evidence

Next, test distinct equipment and abilities on disposable local profiles. The available characters all reference the same saber and level-up ability. Require verified per-slot equip and unlock results and a rendered view before moving on to network character transport.

When two PCs are available, repeat the menu join with v7 on both machines. Confirm the full menu is visible before F9 or F6. Wait for the host to move. Keep the client menu open through the retry. Compare the host connection count, remote controller, pawn phase, acknowledgement, logout, error reason and the client timeline. A working two-PC run requires control on both PCs and a stable connection. See the [run instructions](../README.md).

After an interruption, check the last change against the installed file hashes, game processes, newest role logs and Git status before resuming. A started run or a partial build is not a pass. The last completed local checks and artifact hashes are in [NOTES.md](NOTES.md#december-18-join-retests).
