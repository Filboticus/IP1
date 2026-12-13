# Animation Blueprint Integration

[[Procedural First-Person Animation]] · [Tutorial 09:12–09:47](https://www.youtube.com/watch?v=3OW6woGiXh8&t=552s)

## Objective

Copy presentation data on the animation game thread.

## Implementation

`ABP_Character_FP` still derives from `AnimInstance`. Both `Event Blueprint Initialize Animation` and `Event Blueprint Update Animation` call `UpdateProceduralAnimation`. Update continues into the existing aim, steady aim and breathing logic.

## Blueprint and defaults

`Try Get Pawn Owner` → `Cast To IP1Character` → `Set PlayerRef` → `Get Procedural Animation Component` → `Set ProceduralAnimationComponent` → `Is Valid` → `Get Procedural Animation State` → `Set ProceduralState`. Failure clears the snapshot. The function refreshes the owner each update to handle changes. The state starts at zero.

See [[Procedural First-Person Animation#Editor setup and tuning]] for the five assigned curves under `/Game/FirstPersonArms/Curves/`.

## Multiplayer

Worker evaluation reads split struct pins. No pawn queries occur in the skeletal control chain.

## Status and testing

Implemented with partial gameplay validation.

- [x] MCP compilation of both Blueprints with warnings treated as errors.
- [ ] Check owner changes in the animation preview and a deployed session.
