# Jump and Landing Dip

[[Procedural First-Person Animation]] · [Tutorial 05:03–07:16](https://www.youtube.com/watch?v=3OW6woGiXh8&t=303s)

## Objective

Respond to jump and landing events without accumulating camera motion.

## Implementation

`AIP1Character::OnJumped_Implementation` and `Landed` skip movement replay feedback. `PlayDip` preserves the current envelope on retrigger. `UpdateDipAnimation` returns to zero. Landing strength is downward impact speed divided by positive jump speed, capped at one.

## Blueprint and defaults

`DipCurve` uses `CF_FP_Dip` at (0, 0), (0.20, 1), (0.55, 0.35), (1, 0). Jump strength 1, rates 5 and 3, `MaximumDipDistance` 10 cm and `DipADSMultiplier` 0.4. `bEnableCameraDip` defaults off. When enabled, `CameraDipStrength` is 2 cm on the lean root’s Z axis.

`/Game/FirstPersonArms/Curves/CF_FP_Dip`

## Multiplayer

Only the local owner consumes the events. The camera offset is absolute and leaves stance and lean interpolation intact.

## Status and testing

Implemented with partial gameplay validation.

- [x] Impact normalization, retrigger, measured 10 cm displacement and recovery.
- [ ] Check short and long falls, slopes, consecutive landings and optional camera movement.
