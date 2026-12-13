# Procedural First-Person Animation

[[Prototype 05 — Infantry Gameplay]] · [[Phase 01 - Infantry Movement & Stances]] · [[Phase 03 - Aiming Down Sights]]

The local player’s arms follow resolved stance, speed, velocity, jump and landing. The server still owns gameplay. This section follows [First Person Game Feel, Part 2](https://www.youtube.com/watch?v=3OW6woGiXh8) from 00:49 to 11:41. It does not change milestone numbering.

## Implementation

| Step | Objective |
| --- | --- |
| [[Step 01 - Procedural Animation Foundation]] | Supply one local pose snapshot each frame. |
| [[Step 02 - Smooth Crouching Integration]] | Move the arms smoothly when the physical capsule changes stance. |
| [[Step 03 - Standing Clearance Validation]] | Keep a stand request queued while overhead geometry blocks the capsule. |
| [[Step 04 - Coyote Time]] | Allow a short, optional jump after leaving a ledge. |
| [[Step 05 - Jump and Landing Dip]] | Respond to jump and landing events without accumulating camera motion. |
| [[Step 06 - Procedural Walking Animation]] | Match arm motion and cosmetic contacts to ground speed. |
| [[Step 07 - Velocity Based Positional Lag]] | Offset the arms in response to movement velocity. |
| [[Step 08 - Animation Blueprint Integration]] | Copy presentation data on the animation game thread. |
| [[Step 09 - Procedural Animation Graph]] | Layer motion onto the original local pose without losing breathing or aiming. |
| [[Step 10 - Multiplayer Testing and Refinement]] | Distinguish automated checks from visual multiplayer acceptance. |

`AIP1Character` owns `UIP1ProceduralAnimationComponent`. Its `GetProceduralAnimationState` snapshot feeds `ABP_Character_FP`. The Animation Blueprint keeps the original aim and breathing branches. The character uses the existing movement component for capsule transitions, prediction and optional jump grace.

## Editor setup and tuning

Open `/Game/Blueprints/Character/BP_IP1Character`, select `ProceduralAnimationComponent` and expand **Settings**. Keep the reference speed at 380 cm/s for the normal run pace. Start with the supplied amplitudes and test ADS before increasing them. Camera dip and Character Movement’s coyote time default off.

| Property | CurveFloat asset | Cubic keys |
| --- | --- | --- |
| `CrouchCurve` | `/Game/FirstPersonArms/Curves/CF_FP_Crouch` | 2 |
| `DipCurve` | `/Game/FirstPersonArms/Curves/CF_FP_Dip` | 4 |
| `WalkLeftRightCurve` | `/Game/FirstPersonArms/Curves/CF_FP_Walk_LeftRight` | 7 |
| `WalkUpDownCurve` | `/Game/FirstPersonArms/Curves/CF_FP_Walk_UpDown` | 7 |
| `WalkRollCurve` | `/Game/FirstPersonArms/Curves/CF_FP_Walk_Roll` | 7 |

## Validation on 2026-12-12

- [x] Built IP1Editor and IP1Server for Win64 Development with Cobra_UE58. The server build required removing an unused editor include in SquadManager and guarding RoleManager’s editor metadata lookup.
- [x] Compiled both Blueprints without warnings. Reopened the editor and checked the saved control chain, pins, spaces, curve assignments and walking interpolation through Unreal MCP.
- [x] Passed 14 of 14 `IP1.` tests. `IP1.Animation.Procedural` covers motion math, stance and jump behavior, curve defaults and evaluated arm poses. The 30, 60 and 120 Hz checks simulate walking phase.
- [x] Ran dedicated-server PIE in Test_World. Both clients selected teams, created squads, received leader roles and deployed at opposing HQs. Crouching replicated physically while only the owning instance received the pose. Checked prone entry and exit, a jump and return to idle.
- [ ] Visually assess sustained locomotion, ADS and lean transitions, short and long falls, optional camera dip, listen-host play, latency corrections and the full downed, death and redeploy loop.

PIE logged existing warmup and pre-team spawn diagnostics at error severity, plus a UI-only focus error on team selection. Both players deployed. No accessed-null, invalid-bone, animation thread or tick-cycle errors appeared in that session. The separate third-person `ABP_IP1Character` reports a pre-existing unreachable transition.
