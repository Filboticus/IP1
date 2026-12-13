# Coyote Time

[[Procedural First-Person Animation]] · [Tutorial 03:27–05:02](https://www.youtube.com/watch?v=3OW6woGiXh8&t=207s)

## Objective

Allow a short, optional jump after leaving a ledge.

## Implementation

`HandleWalkingOffLedge` starts grace for eligible walking movement. Duration scales by horizontal speed divided by `RunSpeed`, clamped between the minimum multiplier and one. Movement delta ages it. `CanJumpWhileFalling` and the existing action restrictions preserve Unreal jump counts. `OnJumped`, landing, incompatible modes and lifecycle resets clear grace.

## Blueprint and defaults

On Character Movement, `bEnableCoyoteTime` defaults off. `CoyoteTimeDuration` is 0.10 s with a 0.35 s maximum. `CoyoteTimeMinimumSpeedMultiplier` is 0.25. Do not add a Blueprint timer.

This step has no curve dependency.

## Multiplayer

`FSavedMove_IP1` prevents combination during grace. The first replayed move seeds the remaining time when falling. Subsequent moves simulate from there. The server computes its own window and receives no client timer.

## Status and testing

Implemented with partial gameplay validation.

- [x] Disabled behavior, grace expiry, move combination, replay and single jump.
- [ ] Compare real ledge exits and server corrections under latency with the feature on.
