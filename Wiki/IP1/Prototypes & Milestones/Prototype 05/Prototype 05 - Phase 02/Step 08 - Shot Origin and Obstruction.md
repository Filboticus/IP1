# Prototype 05 - Phase 02 - Step 08: Shot Origin and Obstruction

## Implementation model

`AIP1Character::GetAuthoritativeWeaponViewOrigin()` is the shared gameplay view-origin model. It computes the view point from the server-known capsule base, the configured stance camera height, the camera root's stable forward offset, and `CurrentLeanAlpha * MaxLeanDistance`. `CurrentLeanAlpha` is the resolved movement value after the existing server-side lean collision sweep; requested lean input is never used as shot displacement.

The owning client smooths `StanceCameraRoot` toward the same authored stance height. That smoothing is visual only. During a transition, the camera can temporarily sit between stances while the server uses the current resolved stance; the submitted camera point is checked against `MaxViewOriginError` and never becomes a trace start. Lean uses the existing predicted movement component and its collision-limited alpha; there is no second lean system.

## Accepted-shot resolution

Every accepted shot follows this order in `UIP1WeaponComponent::TryServerShot()`:

1. Validate ownership/lifecycle, cadence, ammo, client origin distance, and aim direction. Rejections do not spend ammunition.
2. Sample existing authoritative sway and spread once, in their established order. The shot uses the aim captured before its recoil impulse.
3. Trace from the authoritative view origin along the final direction to get the intended aim point, bounded by `WeaponRange`.
4. Resolve a server-valid `MuzzleSocketName` transform when present. Otherwise, transform `FallbackMuzzleOffset` from the authoritative view frame. The fallback does not require first-person animation evaluation.
5. Sweep a small sphere from view origin to muzzle on `WeaponTraceChannel`. A blocking hit ends the shot at that cover. If the sweep starts penetrating, the accepted shot spends ammo and follows normal cooldown/cycling, but applies no damage.
6. If clear, trace once from muzzle toward the aim point, clamped to `WeaponRange`. Damage is applied only from this muzzle-path hit. If the intended aim point is behind the muzzle, the shot safely produces no damage trace.

The server stores `LastShotResolution` with muzzle start, endpoint, impact normal, blocking status, and muzzle obstruction. Automatic-shot acknowledgments also return this compact result to the owner through the existing confirmation path. `OnShotResolutionConfirmed` is confirmation data; any client-side obstruction check should remain a presentation estimate.

## Configuration

Set these on the weapon component defaults or weapon Blueprint:

| Property | Default | Use |
|---|---:|---|
| `MuzzleSocketName` | `Muzzle` | Skeletal weapon socket evaluated on server when available |
| `FallbackMuzzleOffset` | `(35, 10, -10)` cm | Aim-frame offset when socket is absent/unusable |
| `WeaponTraceChannel` | `Visibility` | Shared aim, clearance, and damage trace channel |
| `MuzzleClearanceRadius` | `3` cm | Sphere radius for the view-to-muzzle clearance sweep |
| `MaxViewOriginError` | `120` cm | Rejects implausibly distant submitted client origins; it does not move the server trace |
| `bDrawShotDebug` | `false` | Draws aim, muzzle clearance, damage trace, and impact on authority |

Add a socket named `Muzzle` to the weapon skeletal mesh at the barrel exit. The socket is optional; validate the fallback offset on each weapon. Keep cosmetic recoil in the render transform; do not move the weapon component's authoritative collision transform for kick.

The current trace channel remains `Visibility`. World cover and target collision that should stop a shot must block Visibility. No global capsule or mesh response change is required. Existing downed/dead collision behavior remains in effect. If a cover asset ignores Visibility, update that asset's collision response rather than changing character-wide collision.

## Manual test map and multiplayer checks

Use a flat test map with: (a) an open lane and target with a health component; (b) a thin wall with Visibility blocking; (c) a close target located between camera and muzzle; and (d) an offset wall to limit left/right lean. Run one listen server and one remote client, then repeat with a dedicated server.

1. Set `bDrawShotDebug=true` on the test weapon. Confirm aim trace starts at the expected standing, crouched, prone, or collision-limited leaned view point, and the damage trace starts at the muzzle.
2. Fire in open space in each stance and both lean directions. Confirm a single health change, one ammo decrement, and one normal cooldown/cycle. Repeat while entering and leaving each stance.
3. Place the muzzle behind the thin wall while the view point remains clear. Confirm the clearance sweep resolves at the wall and the target behind it takes no damage.
4. Place the character/muzzle so the clearance sweep starts inside the wall. Confirm the shot spends one round and starts normal cadence, with no damage past the wall.
5. Fire at the close target whose aim point falls behind the muzzle. Confirm no reverse trace or damage.
6. Remove/rename the weapon muzzle socket. Confirm the configured fallback is used on the dedicated server with first-person mesh animation ticking disabled.
7. Test rejected ownership/lifecycle and malformed direction/origin requests. Confirm ammo and cadence are unchanged.
8. Repeat with semiautomatic and automatic fire, including cycling/reload interruption, to confirm existing action state remains intact and server damage occurs once.

## Validation record

- Source inspection: completed for weapon firing, camera hierarchy, stance/crouch camera handling, movement stance, and collision-limited lean.
- Added focused assertions to `IP1.Weapons.Handling.Authority` for recorded muzzle start, blocking impact, and clear-muzzle state.
- Editor build: attempted with the UE 5.8 project build script. `Build.bat` reported it was waiting for an already-running script and produced no build output; the waiting invocation was stopped without terminating another build. Compilation and runtime automation therefore remain unverified in this environment.
