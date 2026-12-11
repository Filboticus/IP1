# Authoritative Firing

The owning player captures aim when firing and sends a shot request to the server. `TryServerShot()` checks ownership, gameplay restrictions, readiness, ammunition, and the submitted view data. Accepted shots spend one round and start the server cooldown. Rejected requests leave authoritative ammo unchanged.

The owning client can play immediate firing feedback. Damage comes from the server. Later steps add recoil, sway, spread, and the view-to-muzzle trace sequence to this same path.

## Blueprint and tuning

Use `StartFire()` and `StopFire()` for trigger input. Set Fire Interval on the weapon component defaults. Fire Sound and Dry Fire Sound control local feedback.

## Manual multiplayer verification

1. Shoot a stationary player as host and remote client and compare the server damage log with the target's health.
2. Press the trigger faster than Fire Interval and check that accepted shots follow the configured cadence.
3. Fire with an empty magazine and while downed. Check that the server applies no damage and spends no ammunition.
