# Prototype 05 - Phase 02: Weapon Handling & Fire Mechanics

Phase 02 establishes the infantry weapon foundation for Project Cobra. It builds on Phase 01 movement and stances, connecting firing, ammunition, aiming, recoil, and accuracy into a shared multiplayer combat system.

The goal is deliberate, responsive gunplay: movement reduces accuracy, stable stances improve control, and cover can obstruct the weapon even when the player can see a target. The server controls shot acceptance, ammunition, hit resolution, and damage, while the owning client provides immediate aiming and recoil feedback.

## Proposed Phase 02 — Weapon Handling & Fire Mechanics

| Step                                            | Work                                                                                                                              | Completion target                                                                    |
| ----------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------ |
| [[Step 01 - Weapon State and Configuration]]    | Consolidate fire timing and weapon settings; introduce explicit handling state; fix initialization, timer ownership, and cleanup. | One consistent foundation for subsequent actions.                                    |
| [[Step 02 - Authoritative Firing & Ammunition]] | Fix the server cooldown; validate and consume ammunition on accepted shots; replicate ammunition to the owner.                    | Empty weapons cannot fire, and misses still consume ammunition and enforce cooldown. |
| [[Step 03 - Authoritative Reloading]]           | Add server reload requests, reserve ammunition, completion timing, and cancellation.                                              | Ammunition transfers only when a valid reload completes.                             |
| [[Step 04 - Aiming Down Sights and Steady Aim]] | Correct input release/cancellation and FOV transitions; apply action restrictions; expose aiming state where needed.              | ADS and steady aim transition reliably without stuck states.                         |
| [[Step 05 - Fire Modes and Cycling]]            | Preserve semiautomatic fire; add automatic fire and bolt cycling support for weapons that require them.                           | Trigger behavior and cadence follow weapon configuration.                            |
| [[Step 06 - Recoil and Recovery]]               | Add configurable recoil, visual weapon kick, and recovery.                                                                        | Shots have consistent feedback with controlled recovery.                             |
| [[Step 07 - Accuracy and Handling]]             | Add configurable spread and sway influenced by ADS, movement, and stance; steady aim reduces sway.                                | Handling reflects movement and stance without introducing stamina.                   |
| [[Step 08 - Shot Origin and Obstruction]]       | Validate standing, crouched, prone, and leaned shot origins; account for muzzle obstruction.                                      | Camera visibility alone cannot permit shooting through nearby cover.                 |
| 09 — Multiplayer Presentation                   | Connect firing/reload animations, remote sounds, muzzle effects, and impacts; expose UI notifications.                            | Other players see and hear accepted weapon actions without duplicated owner effects. |
| 10 — Multiplayer Testing and Refinement         | Test dedicated server behavior, latency, ammunition agreement, interruptions, downing, and redeployment.                          | Weapon state remains consistent across server and clients.                           |

## Implemented scope

| Step | System | Implemented behavior |
| --- | --- | --- |
| 01 | Weapon State and Configuration | Ready, fire cooldown, reload, and cycling states; configurable weapon values; replicated magazine and reserve ammunition. |
| 02 | Authoritative Firing | Server validation of ownership, gameplay restrictions, cadence, ammunition, and submitted aim; server-resolved hits and damage. |
| 03 | Reloading | Timed server reloads, magazine/reserve transfers, eligibility checks, and interruption cleanup. |
| 04 | Aiming Down Sights and Steady Aim | Predicted local aiming, validated replicated aim modes, smooth FOV transitions, and contextual Shift input for sprint or steady aim. |
| 05 | Fire Modes and Cycling | Semiautomatic and automatic fire, server-controlled cadence, and optional cycling after each shot. |
| 06 | Recoil and Recovery | Aim kick, separate visual weapon recoil, configurable recovery, and player compensation that preserves intentional aim adjustments. |
| 07 | Accuracy and Handling | Server-applied spread and sway influenced by actual movement speed, stance, ADS, and steady aim. |
| 08 | Shot Origin and Obstruction | Stance- and lean-aware authoritative view origin, muzzle socket or fallback origin, clearance checks, and muzzle-to-target damage traces. |

## Gameplay behavior

- ADS narrows the spread cone and reduces recoil; steady aim further reduces sway.
- Crouching and prone improve stability, while movement increases spread and sway.
- Firing captures aim before applying the new recoil impulse. Subsequent shots include the remaining aim recoil.
- Fire cooldown and optional cycling must both finish before another shot can be accepted.
- Reloading uses available reserve ammunition and interrupts aiming and automatic fire.
- Movement and health restrictions gate weapon actions, with cleanup when the character is downed, dies, or loses the weapon.
- Muzzle obstruction can stop an accepted shot even when the camera has a clear view. Accepted misses and obstructed shots still consume ammunition and follow normal cadence.

## Implementation foundation

`UIP1WeaponComponent` owns weapon actions and handling. `AIP1Character` supplies camera/input integration and the authoritative view-origin model. `UIP1CharacterMovementComponent` supplies movement state and collision-limited lean. Weapon enums and tuning structures are defined in `IP1WeaponTypes.h`.

Blueprint getters and delegates expose ammunition, action states, aim changes, and shot confirmation data for UI, animation, and feedback. Individual step notes document configuration and manual verification in more detail.

## Validation and refinement

Steps 01-08 are present in the source. Implementation does not yet establish full multiplayer sign-off: continue listen-server and dedicated-server testing, particularly intermittent apparent misses, firing under latency, stance transitions, close targets, and muzzle obstruction. Tune spread, sway, recoil, and weapon timing together before treating the handling values as final.
