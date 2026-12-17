# Prototype 05 - Phase 03: Aiming Down Sights

Phase 03 develops the existing ADS foundation into a properly aligned, smooth aiming experience for Project Cobra. It focuses on sight alignment, first-person arms and weapon positioning, camera transitions, and aiming movement modifiers.

Phase 02 already provides predicted local aiming, server validation, replicated aim modes, FOV transitions, steady aim, and interruption handling. This phase extends those systems while preserving authoritative firing, ammunition, reloads, cycling, recoil, spread, sway, and muzzle obstruction checks.

## Proposed Phase 03 - Aiming Down Sights

| Step | Focus                                                  | Implementation and expected result                                                                                                                                                                                                                          |
| ---- | ------------------------------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 01   | [[Step 01 - ADS Configuration and Presentation State]] | Add configurable sight socket, alignment offsets, aim-in/out timing, and ADS sensitivity. Expose a local `ADSAlpha` from 0–1 for presentation while retaining the existing authoritative aim modes.                                                         |
| 02   | [[Step 02 - Sight Reference and Weapon Alignment]]     | Establish an `ADSSight` socket convention on the weapon. Calculate the offset needed to align the iron sights with the camera's aiming axis, including configurable eye distance. Validate with one rifle first.                                            |
| 03   | [[Step 03 - First-Person Arms and Weapon Positioning]] | Apply alignment through a dedicated presentation transform. Move the arms and weapon together, preserving the existing `GripPoint` attachment and composing correctly with recoil and sway.                                                                 |
| 04   | [[Step 04 - ADS Transitions and Camera Integration]] | Blend camera zoom and drive the arms and rifle with [[Step 04 Extension - Procedural ADS Follow-Through]]. |
| 05   | [[Step 05 - Aiming Movement Modifiers]]                | Add configurable ADS movement limits for standing, crouching, and prone. Integrate with movement prediction and saved-move replay so the owning client and server apply consistent restrictions. Preserve the existing sprint/steady-aim input behavior.    |
| 06   | [[Step 06 - ADS Sensitivity and Steady Aim Refinement]] | Blend per-weapon look sensitivity with ADS pose and steady-aim zoom. Preserve the authored FOV endpoints and the existing steady-aim sway. |
| 07   | Gameplay and Animation Integration                     | Verify firing, cycling, reloads, stance changes, leaning, downing, and redeployment while aiming. Expose ADS values for animation and HUD use, with replicated aim state available for other players' aiming presentation.                                  |
| 08   | Sight Alignment and Shot Validation                    | Compare the visible sight picture with server-resolved shots at several distances and near cover. Preserve muzzle obstruction checks and distinguish alignment errors from spread, sway, and close-range muzzle offset.                                     |
| 09   | Multiplayer Testing and Refinement                     | Test listen and dedicated servers, latency, rapid input changes, interrupted transitions, and respawning. Check for stuck zoom, transform drift, movement corrections, and mismatches between local and remote aim states. Document tuning and asset setup. |

## Implementation approach

Keep the camera anchored to the existing stance and lean system, and bring the weapon's sights into alignment with it. This preserves the current camera hierarchy and avoids making animated weapon motion drive the player's view.

`ADSAlpha` controls visual blending. The accepted aim mode continues to govern authoritative gameplay, with local prediction providing immediate feedback. Recoil and sway compose with the ADS alignment rather than being overwritten every frame.

Preserve the weapon's `GripPoint` attachment to the first-person arms. Establish the sight reference and alignment on one rifle before extending the configuration to additional weapons. Document the socket orientation, eye distance, and tuning procedure so weapon setup is repeatable.

## Implementation foundation

- `UIP1WeaponComponent`: existing aim modes, input handling, server validation, FOV transitions, and weapon handling integration.
- `AIP1Character`: first-person camera hierarchy, arms positioning, stance and lean presentation, and contextual sprint/steady-aim input.
- `UIP1CharacterMovementComponent`: aiming movement restrictions, prediction, and saved-move replay.
- `IP1WeaponTypes.h`: existing weapon configuration structures and aim mode definitions; extend as appropriate for ADS settings.
- Weapon meshes and animation Blueprints: sight socket setup, pose blending, and ADS presentation consumers.

## Scope boundaries

Phase 03 integrates the recoil and sway already implemented in Phase 02. Phase 04 remains focused on refining recoil and sway. Phase 09 remains responsible for broader infantry animation work; this phase establishes the ADS values and integration points it will consume.

Stamina remains excluded from the infantry gameplay scope.

## Completion criteria

- Iron sights align reliably across standing, crouching, prone, and leaning.
- Arms, weapon position, and FOV transition smoothly together, including rapid input reversals.
- ADS movement and sensitivity behave consistently on the owning client and server.
- Firing and obstruction checks remain consistent with the sight picture, accounting for configured spread, sway, and close-range muzzle offset.
- Reloading, downing, and respawning leave no stuck ADS state or zoom.
- Multiplayer testing confirms responsive local aiming and correct replicated state.
- Weapon socket setup, configuration, and validation steps are documented.

## Status

Steps 01–06 are implemented. See their step pages for validation results and play checklists. Steps 07–09 are planned.

## ADS alignment fix

The original correction aligned the Garand's imported reference pose. Its idle animation rotates the receiver root, so the same correction could place the animated weapon and arms out of view. The existing ADS pivot now aligns the evaluated sight and grip in component space, with the camera as the reference and the authored hip pose as the blend start. See [[Step 02 - Sight Reference and Weapon Alignment]] for socket setup, transform math, and debug switches. [[Step 03 - First-Person Arms and Weapon Positioning]] covers blend and lifecycle checks.

### Fix validation

- `IP1Editor Win64 Development` built with the associated UE 5.8 source engine. All 10 headless `IP1.` tests passed, including the Garand idle animation, eye relief and orientation, camera rig translation and roll, repeated transitions, and the listen-host muzzle position.
- Offscreen listen-server PIE verified the live sight target and mesh visibility flags on the host and one remote client. It also exercised steady aim, missing-socket fallback, firing, reload, downing, and redeployment.
- Dedicated-server PIE with two remote clients verified the live sight target on each owner, hip placement on simulated proxies, and no local ADS correction on the server. The scripted remote trigger check consumed no ammunition on either peer, both with the live correction and with the shooter forced to the missing-socket hip fallback. Remote firing remains to be verified with player input.
- The ADS files compiled for `IP1Server Win64 Development`. The target stopped on the existing `UEnum::HasMetaData` usage in `IP1RoleManager.cpp` and the `ToolWidgetsSlateTypes.h` include in `IP1SquadManager.cpp`.
- The remaining checks are the rendered sight picture with stance changes and both leans, physical ADS and Shift inputs, network-latency interruption, and a standalone dedicated-server session once that target builds.

## Timed steady aim extension

See [[Step 06 Extension - Timed Steady Aim and Breath Recovery]] for timed hold, recovery, tuning and validation. This supersedes the indefinite steady-aim sway behavior described above.
