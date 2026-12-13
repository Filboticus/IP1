# Velocity Based Positional Lag

[[Procedural First-Person Animation]] · [Tutorial 08:36–09:11](https://www.youtube.com/watch?v=3OW6woGiXh8&t=516s)

## Objective

Offset the arms in response to movement velocity.

## Implementation

`UpdateLocationLag` unrotates velocity into actor space, negates forward and up and retains the right sign. Horizontal components use reference speed and vertical uses jump speed. The component clamps magnitude and interpolates with `VInterpTo` before ADS scaling.

## Blueprint and defaults

`LocationLagStrength` 2, `LocationLagMaxDistance` 4 cm, `LocationLagInterpSpeed` 10 and `LocationLagADSMultiplier` 0.2. Vertical settling uses half the ADS-adjusted X lag. Then `ForwardLagMultiplier` scales X to 0.15 of its value before pitch is calculated at 2° per cm. At 380 cm/s forward without ADS this gives 1 cm of lowering, −0.3 cm of X lag and −0.6° of pitch. The component offsets the mesh root so pitch rotates around the camera.

This step has no curve dependency.

## Multiplayer

All smoothing is local. Only raw lag feeds the next interpolation so aim changes do not compound.

## Status and testing

Implemented with partial gameplay validation.

- [x] Magnitude clamp, ADS scaling and reset.
- [ ] Check lateral signs and sight alignment during sustained lean and ADS.
