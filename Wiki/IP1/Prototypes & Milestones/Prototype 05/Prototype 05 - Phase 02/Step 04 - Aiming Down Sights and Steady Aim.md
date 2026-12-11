# Aiming Down Sights and Steady Aim

The owning client predicts aim mode and interpolates camera field of view. The server validates the requested mode and replicates the accepted state. Steady aim requires active ADS. The character routes the shared sprint key to steady aim while ADS is active and to sprint otherwise.

## Blueprint and tuning

Use the start and stop methods for ADS and steady aim. Bind `OnLocalAimChanged` for owning camera and UI presentation. Use `OnAuthoritativeAimChanged` when a consumer needs the accepted mode.

| Property | Default |
| --- | --- |
| Default FOV | 90 degrees |
| ADS Zoomed FOV | 80 degrees |
| Steady Aim Zoomed FOV | 40 degrees |
| Zoom Interp Speed | 12 |

## Manual multiplayer verification

1. On host and remote client, enter ADS, hold and release Shift, then release ADS. Check the transition through all three FOVs.
2. Press Shift outside ADS and confirm it requests sprint. Repeat while changing aim rapidly with network emulation enabled.
3. Reload or get downed while aiming. Check that aim clears and the local view returns to its default FOV.
