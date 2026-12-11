# Reloading

Reload input requests a server timer when the weapon is ready, the magazine has space, and reserve ammo is available. The server validates the request and checks eligibility again at completion. It transfers the smaller of the rounds needed and the reserve available.

An accepted reload stops automatic fire and interrupts aiming. Lifecycle cleanup clears the reload timer. Ammunition changes when a reload completes successfully.

## Blueprint and tuning

Bind reload input to `Reload()`. Use `IsReloading()` for the initial display and `OnReloadStateChanged` for transitions. Reload Duration defaults to 8 seconds. Reload Sound provides presentation feedback.

## Manual multiplayer verification

1. Reload a partial magazine and verify that the reserve decreases by the number of rounds added.
2. Repeat with too little reserve to fill the magazine, with no reserve, and with a full magazine.
3. Get downed or unequip during a reload. Check that the timer clears and no rounds transfer.
