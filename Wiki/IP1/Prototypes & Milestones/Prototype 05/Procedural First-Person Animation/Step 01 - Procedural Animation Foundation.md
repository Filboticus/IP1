# Procedural Animation Foundation

[[Procedural First-Person Animation]] · [Tutorial 07:17–09:47](https://www.youtube.com/watch?v=3OW6woGiXh8&t=437s)

## Objective

Supply one local pose snapshot each frame.

## Implementation

`AIP1Character::Tick` calls `UIP1ProceduralAnimationComponent::UpdateProceduralAnimation` after movement. `Mesh1P` depends on the character tick. `ShouldUpdateProceduralAnimation` checks player control, deployment and life state. The component has no independent tick and no replicated state.

## Blueprint and defaults

Select `ProceduralAnimationComponent` in `BP_IP1Character`. `bEnableProceduralAnimation` defaults on. `GetProceduralAnimationState` returns a zero-initialized `FIP1ProceduralAnimationState`. No Character Blueprint logic is required.

See [[Procedural First-Person Animation#Editor setup and tuning]] for the five assigned curves under `/Game/FirstPersonArms/Curves/`.

## Multiplayer

Possession changes, death, downing, undeployment, teardown and respawn reset state. A late local controller can start updates on the next tick.

## Status and testing

Implemented with partial gameplay validation.

- [x] Reset and ownership loss.
- [ ] Check a listen host, a late possession and a remote proxy.
