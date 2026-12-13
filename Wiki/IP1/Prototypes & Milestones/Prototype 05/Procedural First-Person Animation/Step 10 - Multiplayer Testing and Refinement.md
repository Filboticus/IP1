# Multiplayer Testing and Refinement

[[Procedural First-Person Animation]] · [Tutorial 00:49–11:41](https://www.youtube.com/watch?v=3OW6woGiXh8&t=49s)

## Objective

Distinguish automated checks from visual multiplayer acceptance.

## Implementation

Run the editor automation filter `IP1.` and review `IP1.Animation.Procedural`, movement prediction and the existing ADS and handling tests. Check the PIE log for access errors, thread warnings and tick cycles.

## Blueprint and defaults

Use the assigned character defaults, camera dip off, grace off and default stance restrictions. Repeat with each optional feature enabled separately. Observe `ProceduralState` in the owning animation instance.

See [[Procedural First-Person Animation#Editor setup and tuning]] for the five assigned curves under `/Game/FirstPersonArms/Curves/`.

## Multiplayer

Use a dedicated server and two clients. Complete team, squad, role and deployment normally. Compare each local arms mesh and ensure the other client’s pawn has no local motion state.

## Status and testing

Implemented with partial gameplay validation.

- [x] Earlier two-client PIE verified owner-only crouch presentation. The dedicated world and simulated copy showed zero.
- [ ] Repeat with the temporary crouch offset. Check that the owner's alpha peaks during descent and returns to zero while crouched.
- [ ] Test extended movement, corrections with latency, downing, death, redeployment, possession transfer and listen-host feedback.
