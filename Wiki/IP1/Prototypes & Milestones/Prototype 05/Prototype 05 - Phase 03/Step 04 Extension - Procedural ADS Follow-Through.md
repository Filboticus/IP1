# Step 04 Extension - Procedural ADS Follow-Through

Part of [[Phase 03 - Aiming Down Sights]] · Extends [[Step 04 - ADS Transitions and Camera Integration]]

The rifle banks and dips as the player shoulders it. The arms carry the rifle slightly past the target, reverse direction, then settle onto the evaluated iron sights. On release the rifle follows the lowering path slightly beyond idle and springs back. A release during entry lets the existing bank fade away. Late in the descent the rifle rolls left around hand_r, rebounds right and settles. The grip follows the original lowering path. Short releases from partial ADS produce a smaller swing. If the player reverses mid-transition, the arms retain their current position and velocity as the spring pulls toward the new target.

## How the pose works

1. **Choose the target.** In `UIP1WeaponComponent::RetargetADSPresentation`, hip targets 0. ADS and steady aim both target 1. Switching between ordinary ADS and steady aim keeps the same spring target, so pressing Shift does not replay the shoulder motion.
2. **Advance the spring.** `AdvanceADSSpring` solves an underdamped spring using elapsed game time. It samples the previous trajectory at the moment of a reversal. Aim-in or aim-out duration and per-weapon inertia set the response speed. A zero duration snaps to the target.
3. **Apply the motion.** `AIP1Character::UpdateFirstPersonADS` blends the evaluated sight correction using spring position clamped to 0–1. At the sight endpoint, excess travel contributes up to 0.08 cm of lateral movement. At the hip endpoint, negative spring travel extends the translation along the lowering path, capped by Follow Through Distance. The shared ADS pivot moves both arms and the attached rifle. A missing sight reference returns the pivot to identity.
4. **Settle.** When position and speed are near rest, the solver sets the exact target and clears velocity. At rest the pivot uses the full sight correction in ADS and identity at hip. Resetting presentation clears the spring and its offsets.

The camera and pose can finish at different times. `ADSAlpha` still drives the camera FOV, look sensitivity and depth of field. The spring drives the local weapon pose. Systems that need the settled weapon transform should account for this distinction. The spring adds no network traffic. The existing aim request, prediction and correction paths supply the target.

## Tuning in Unreal

Open the weapon component in the Blueprint and expand **ADS Settings → Transition**. The settings live in `FIP1WeaponADSSettings` in `Source/IP1/Weapons/IP1WeaponTypes.h`. The native implementation requires no Animation Blueprint wiring.

| Property | Default | Range | Effect |
| --- | ---: | ---: | --- |
| ADS Spring Damping Ratio | 0.72 | 0.5–0.95 | Lower values give a stronger rebound. Higher values suppress oscillation. |
| ADS Inertia | 1.15 | 0.5–2.0 | Higher values slow the arms and give the weapon more weight. |
| Follow Through Roll | 18° | 0–35° | Controls entry bank around the viewing axis. |
| Follow Through Pitch | 1.2° | 0–5° | Caps the dip as the weapon rises and the lift as it lowers. |
| Follow Through Distance | 0.8 cm | 0–3 cm | Scales depth motion and caps the additional travel past idle. |

**Idle Settle Pullback** draws the rifle and arms toward the camera as they reach idle, then eases them forward to rest. The default is 1.25 cm (range 0 to 3 cm). Zero disables this pull independently of roll. Partial transitions scale the distance down.

**Idle Settle Roll** controls the separate grip rotation in degrees (default 6, range 0 to 15). Zero disables it. Aim-out duration and inertia scale its timing.

The last three settings in the table scale with signed spring velocity. Their values are limits, so a short tap can produce a smaller swing. The spring replaces the earlier fixed 0.22-second depth and 0.52-second roll effects. There is no fixed settling time.

For a heavier rifle, increase inertia first. To reduce repeated rocking, raise damping. If the front post is difficult to follow, reduce pitch or roll independently. Compare full transitions and quick reversals after each adjustment.

## Validation

The Win64 Development editor build passed. All 10 headless `IP1.Weapons` automation tests passed in the spring implementation run (`Saved/Logs/ADSSpring.log`). Coverage includes reversal position and velocity, rebound, settling, repeated sight alignment, and the rifle muzzle reference.

The visual feel and multiplayer behavior still need play checks. Compare full ADS entry and exit with quick taps at 30, 60 and 120 FPS. Check that Shift does not restart the swing, the front post stays visible, and firing during a transition preserves the expected shot direction. Repeat while crouching and leaning, then verify local presentation on a listen host and remote client.
