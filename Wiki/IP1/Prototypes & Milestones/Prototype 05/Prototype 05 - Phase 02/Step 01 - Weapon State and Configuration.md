# Weapon State and Configuration

The weapon component owns magazine and reserve ammunition, reload state, fire cadence, and cycling. The server initializes and changes ammunition. The owning client reads replicated counts for HUD and input feedback. `GetWeaponState()` exposes Ready, Fire Cooldown, Reloading, and Cycling. Aim mode is tracked separately so a weapon can stay aimed during its fire cooldown.

## Blueprint and tuning

Use `GetCurrentAmmo()` and `GetReserveAmmo()` for the initial HUD values. Bind `OnAmmoChanged` and `OnReserveAmmoChanged` for updates. Read `GetWeaponState()` for the current action state.

| Property | Default |
| --- | --- |
| Max Ammo | 8 rounds |
| Starting Reserve Ammo | 24 rounds |
| Weapon Damage | 25 |
| Weapon Range | 10,000 cm |
| Fire Interval | 0.30 s |

Use Fire Interval for cadence. Fire Duration is retained for compatibility with older Blueprints.

## Manual multiplayer verification

1. Equip the weapon as host and remote client. Check magazine and reserve values against the weapon defaults.
2. Fire and reload. Compare the owning HUD with authoritative counts and check that ammo updates once per change.
3. Repeat after redeploying and verify that HUD bindings follow the newly equipped weapon.
