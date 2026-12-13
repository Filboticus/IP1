# Standing Clearance Validation

[[Procedural First-Person Animation]] · [Tutorial 02:36–03:26](https://www.youtube.com/watch?v=3OW6woGiXh8&t=156s)

## Objective

Keep a stand request queued while overhead geometry blocks the capsule.

## Implementation

`UIP1CharacterMovementComponent::CanStand` checks standing eligibility and the default standing capsule at the base-adjusted center with the current collision responses. `UpdateCharacterStateBeforeMovement` lets native `UnCrouch` perform the actual transition and floor adjustment. `ResolveMovementStance` retains crouch if blocked.

## Blueprint and defaults

Keep `ToggleCrouching` and the existing stance input. No Blueprint timer or trace is needed. The query is advisory. The class default capsule sets standing height.

This step has no curve dependency.

## Multiplayer

Existing movement intent and correction rules apply. The clearance query does not replace server collision.

## Status and testing

Implemented with partial gameplay validation.

- [x] Blocked capsule, retained request and automatic stand after removing the ceiling.
- [ ] Test a sloped ceiling and platform movement with packet latency.
