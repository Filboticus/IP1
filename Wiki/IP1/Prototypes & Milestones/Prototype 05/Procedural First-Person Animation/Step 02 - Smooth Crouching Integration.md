# Smooth Crouching Integration

[[Procedural First-Person Animation]] · [Tutorial 00:49–02:35](https://www.youtube.com/watch?v=3OW6woGiXh8&t=49s)

## Objective

Move the arms smoothly when the physical capsule changes stance.

## Implementation

`UpdateCrouchAnimation` uses the resolved stance to play a temporary offset. `CrouchAlpha` reaches one after 0.20 s and fades back to zero by 0.54 s. Holding crouch keeps the standing grip relative to the lowered camera. Use `IsCrouchingStance` for physical stance checks. An early reversal releases the current weight smoothly.

## Blueprint and defaults

`CrouchTransitionDuration` is 0.2 s. `CrouchCurve` uses `CF_FP_Crouch` with zero and one endpoints. `CrouchAlpha` drives the first additive control without a second interpolator. Full ADS scales the offset to zero.

`/Game/FirstPersonArms/Curves/CF_FP_Crouch`

## Crouch and stand dip

`UpdateStanceDip` adds a brief swing when the physical stance changes between standing and crouching. On descent, the rear of the rig swings right and settles. On ascent, it drops more sharply and recovers. A reversal blends from the current rotation. A blocked stand waits for clearance. Transitions involving prone allow any existing swing to finish.

Tune **BP_IP1Character → ProceduralAnimationComponent → Settings → Crouch**. The timing approximates the reference at 1.35–2.48 seconds.

| Motion | Pitch | Yaw | Peak | Total duration |
| --- | --- | --- | --- | --- |
| Crouch | 3° | −8° | 0.17 s | 0.54 s |
| Stand | 8° | −1.5° | 0.12 s | 0.42 s |

`StanceDipPivot` defaults to (58, 0, −6) cm relative to the camera in the hip pose. The existing directional control rotates the arms and grip together around this forward point. The stance swing uses `CrouchADSMultiplier`. The offset peaks after `CrouchTransitionDuration`, capped at half of `CrouchDipDuration` to allow time for recovery. Standing up plays the independent stand dip. Jump and landing use their own curve.

## Multiplayer

The server and predicted movement still own capsule height. The component reads resolved stance only.

## Status and testing

Implemented with partial gameplay validation.

- [x] Halfway reversal, obstructed crouch and evaluated pose in automation. Crouch and stand in multiplayer PIE.
- [ ] Check rapid crouch, prone and ADS transitions in a deployed session.
