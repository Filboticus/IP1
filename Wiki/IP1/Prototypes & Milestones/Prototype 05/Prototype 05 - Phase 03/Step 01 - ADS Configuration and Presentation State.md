# ADS Configuration and Presentation State

The owning player, including a listen-server host, gets a local `ADSAlpha` from 0 (hip fire) to 1 (ADS or steady aim). Predicted aim changes and server corrections retarget the same blend. Switching between ADS and steady aim keeps the target at 1. Reloading, loss of aim eligibility, downing, and death retarget the blend to 0 while local weapon presentation is active. Unequipping, detaching, replacing the local weapon, losing local ownership, or ending play resets it to 0 immediately.

The blend uses the existing aim update timer. It advances linearly in elapsed game time and keeps the timer alive through aim-out even if the FOV is already settled. Durations describe a full 0–1 traversal. For example, reversing at 0.5 with a 0.20 s aim-out takes 0.10 s from the reversal. Zero duration snaps to the destination. The accepted aim mode still governs gameplay, and the existing aim code still handles FOV.

## Blueprint and tuning

Use `GetADSSettings()` for validated settings and `GetADSAlpha()` for the local animation blend. The existing `OnLocalAimChanged` and `OnAuthoritativeAimChanged` delegates still signal discrete state changes. The blend is transient and local. Dedicated servers and simulated proxies have no local blend to advance.

| Setting | Default | Valid range or meaning |
| --- | --- | --- |
| Sight Socket Name | `ADSSight` | Weapon mesh socket at the sight reference point, with +X forward and +Z up |
| Eye Distance | 15 cm | 0–100 cm from the camera eye along camera-local +X, before offsets |
| Sight Location Offset | (0, 0, 0) cm | ±50 cm per axis, added to the target sight origin in camera-local axes (+X forward, +Y right, +Z up) |
| Sight Rotation Offset | (0, 0, 0) degrees | ±180° per axis, orienting the target sight frame relative to the camera |
| Aim In Duration | 0.25 s | 0–5 s for a full hip-to-ADS blend |
| Aim Out Duration | 0.20 s | 0–5 s for a full ADS-to-hip blend |
| ADS Look Sensitivity Multiplier | 1.0 | 0.05–4.0 relative to hip-fire sensitivity |
| Steady Aim Look Sensitivity Multiplier | 1.0 | 0.05–4.0 relative to hip-fire sensitivity |

Runtime validation clamps out-of-range values and substitutes defaults for non-finite values. The sight socket, eye distance, alignment offsets, and sensitivity settings are reserved for later Phase 03 steps. They have no effect on the view in Step 01. The existing Blueprint FOV values and interpolation speed still control zoom. The default ADS settings work with the existing assets.

## Manual multiplayer verification

Use a Blueprint watch or debugger to inspect `GetADSAlpha()` on the equipped weapon. For an easier timing check, temporarily set aim-out to 1 s.

1. On a listen-server host and a remote owning client, enter and exit ADS. Expect alpha to reach exactly 1 and 0, respectively. Check that it finishes aim-out after FOV has already settled when using the longer test duration.
2. Press and release ADS repeatedly before either transition completes. Expect direction changes from the current blend value.
3. Hold ADS and tap Shift to enter and leave steady aim. Expect alpha to continue toward or stay at 1. Release ADS and confirm Shift still sprints when eligible.
4. Reload with a partially empty magazine while aiming. Expect alpha to blend out while reloading follows the existing weapon rules.
5. Become downed while aiming, then redeploy. Check that alpha blends out while local presentation is active and starts at 0 after deployment. Repeat through death and check for stuck zoom.
6. With network latency emulation, have the server revoke aim eligibility or begin a reload before a predicted ADS request arrives. Expect the owner's accepted correction to blend back toward 0.
7. Compare hip, ADS, and steady-aim FOV and the interruption reset against the weapon's existing Blueprint tuning.
8. On a dedicated server with two clients, observe alpha on the owning client, the simulated proxy, and the server. Only the owning client should advance alpha. The server should continue to validate and replicate aim modes.
9. If the test setup supports unequipping, replacing, detaching, or unpossessing the weapon's pawn while aimed, check that its local alpha resets immediately.

## Validation

- The UE 5.8 source build of `IP1Editor Win64 Development` succeeded.
- All seven tests in the headless `IP1.Weapons` suite passed. The three ADS tests cover runtime setting validation, elapsed-time interpolation, reversals, zero durations, steady-aim continuity, endpoint clamping, and the shared timer keeping aim-out active after the camera resets.
- Manual editor play and multiplayer verification, including dedicated-server and network-latency checks, were not performed.
