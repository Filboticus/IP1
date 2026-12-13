# Procedural Walking Animation

[[Procedural First-Person Animation]] · [Tutorial 07:17–08:35](https://www.youtube.com/watch?v=3OW6woGiXh8&t=437s)

## Objective

Match arm motion and cosmetic contacts to ground speed.

## Implementation

`UpdateWalkingAnimation` advances a wrapping cycle from horizontal speed. `ContactIndex` counts crossings at 0.5 and 1.0, including wraps. Stationary and airborne frames freeze phase and settle the held offset. The hitch guard limits dispatch to 200 contacts per update.

## Blueprint and defaults

`WalkReferenceSpeed` is 380 cm/s. Strides per second equal `WalkMaximumPlayRate` (1.06) times the square root of the speed fraction capped at one. This gives 0.81 strides per second at 220 cm/s. `WalkBlendSpeed` settles the stopped pose at 5. The walking control interpolates alpha at 5 both ways.

The lateral curve drives Y by ±0.65 cm and opposing yaw by ±1.2°. Z ranges from −0.55 to +0.4 cm and roll varies by ±0.75°. ADS multipliers are 0.15 for translation and 0.10 for rotation. The component compensates for the low mesh origin so the arms rotate around `WalkPivot`, 50 cm forward and 10 cm below the camera. The lateral curve adds no direct forward travel.

| Property | CurveFloat asset | Cubic keys |
| --- | --- | --- |
| `WalkLeftRightCurve` | `/Game/FirstPersonArms/Curves/CF_FP_Walk_LeftRight` | 7 |
| `WalkUpDownCurve` | `/Game/FirstPersonArms/Curves/CF_FP_Walk_UpDown` | 7 |
| `WalkRollCurve` | `/Game/FirstPersonArms/Curves/CF_FP_Walk_Roll` | 7 |

The normalized keys are spaced at 0, 0.15, 0.30, 0.50, 0.65, 0.80 and 1. The vertical curve peaks twice. Lateral movement completes one cycle.

## Multiplayer

`OnProceduralFootstep` is local. Its boolean alternates left then right. Audio is outside this step. Aim attenuation does not change cadence.

## Status and testing

Implemented with partial gameplay validation.

- [x] Phase at 30, 60 and 120 Hz, marker boundaries, stationary and falling suppression.
- [x] Evaluated grip stays within 1 cm of idle depth at 220, 380, 550 and −380 cm/s, sways and bobs, then returns to idle on stopping.
- [ ] Check direction changes, sprint, diagonal movement and contact timing visually.
