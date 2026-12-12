# ADS Transitions and Camera Integration

`UIP1WeaponComponent` owns the local transition values and first-person camera FOV. It samples both blends at the current game time when predicted aim or a server correction changes the local mode. The existing aim timer advances both values and applies them together at up to 60 updates per second. `AIP1Character` still writes the ADS pivot using `ADSAlpha` and the Step 02 sight correction. At alpha 0 the pivot is identity. At alpha 1 the full evaluated-sight correction is applied when the sight reference is valid. A missing reference leaves the pivot at identity while FOV still follows aim.

The weapon continues to check gameplay eligibility while a local or authoritative aim mode is active. Once aim is inactive and both local blends are complete, the idle timer stops. Only the equipped first-person weapon of a local player applies FOV or advances the presentation blends. A listen-server host uses its accepted local mode. An owning client predicts and then retargets from the server response. Dedicated servers and simulated proxies have no local FOV transition.

## Timing and tuning

```text
AimedFOV = Lerp(ADSZoomedFOV, SAZoomedFOV, SteadyAimAlpha)
CameraFOV = Lerp(DefaultFOV, AimedFOV, ADSAlpha)
```

ADS and steady aim both drive `ADSAlpha` toward 1. `SteadyAimAlpha` advances toward 1 only in steady aim and returns toward 0 in ordinary ADS or hip. Releasing Shift leaves the pose aimed. Releasing ADS during steady aim samples both current blends, then fades the pose toward hip while the extra zoom recedes. Retargeting uses the game-time value at the moment of the change, including between timer callbacks. A reversal travels only the remaining fraction of a full traversal.

| Setting | Effect |
| --- | --- |
| `AimInDuration`, `AimOutDuration` | Full 0–1 and 1–0 traversal times for the pose and base zoom. Defaults remain 0.25 s and 0.20 s. Zero applies the target pose and base zoom immediately. |
| `DefaultFOV`, `ADSZoomedFOV`, `SAZoomedFOV` | Existing Blueprint properties and overrides define the three endpoints. Finite values use the existing bounds of 1–170° and descending order from hip to ADS to steady aim. Non-finite values fall back to 90°, 80°, and 40° before clamping. |
| `ZoomInterSpeed` | The existing Blueprint property now controls the steady-aim zoom blend in both directions. A full traversal takes `3 / ZoomInterSpeed` seconds, or 0.25 s at the default 12. The conversion uses three time constants of the previous FOV rate as a timing reference. Positive values below 0.01 use 0.01. Non-positive or non-finite values use 12. |

`GetADSAlpha()`, existing aim events, and legacy zoom input functions retain their Blueprint signatures. Designers who previously tuned `ZoomInterSpeed` for hip-to-ADS timing can use `AimInDuration` and `AimOutDuration` for that timing now.

## Interruptions and camera hierarchy

Reload, rejected or corrected prediction, lost aim eligibility, downing, and death retarget to hip from the current presentation values while the local rig remains available. Unequip, detachment, replacement, possession loss, and EndPlay clear both blends and restore hip pose and FOV immediately. The weapon keeps a weak reference to the camera it presented so cleanup can restore it after the local controller is gone. Each newly equipped local weapon applies its own default FOV, including on redeployment.

Stance and lean still move the camera through the existing parent components. The camera stays above the sway and ADS pivots. `CalcCamera` supplies the existing sway contribution, control rotation supplies aim recoil, and the weapon render matrix supplies visual recoil. The ADS code changes the pivot and FOV, leaving those contributions and the existing shot resolution path intact.

## Editor setup and play checks

Reopen the project with the rebuilt `IP1Editor` target. Step 04 requires no Blueprint or asset edits. Use the Garand socket, `GripPoint` attachment, and inherited pivot setup from [[Step 02 - Sight Reference and Weapon Alignment]] and [[Step 03 - First-Person Arms and Weapon Positioning]]. Check the equipped weapon Blueprint's three FOV values and ADS durations if you intend to retune the transition.

1. At `t.MaxFPS 30`, `60`, and `120`, repeatedly press and release ADS. Toggle Shift during entry and release ADS at full steady aim. Watch `GetADSAlpha()` and the first-person camera FOV. Check that reversals pick up from their current values and that the camera comes back to the authored hip FOV.
2. Aim while standing, crouching, prone, and leaning both ways. Change stance and lean mid-transition. Check for stable stance height and lean and confirm the animated Garand sights center in the view.
3. Fire during aim-in and aim-out, exercise a weapon setup that requires cycling, and reload from ADS and steady aim. Check that view recoil and visual recoil are each applied once, cycling still works, and reload interruption blends the rig back to hip.
4. Become downed, die, and redeploy while aiming. Check the current pawn's aim-out while its first-person view remains active and the fresh pawn's hip state. Where supported, replace or detach the weapon or unpossess the pawn while zoomed and verify an immediate reset.
5. Run listen-server PIE with a host and remote client. Verify both get local pose and zoom and that their simulated proxies retain hip presentation. Repeat with a dedicated server if available. Enable latency emulation and interrupt a predicted aim request on the server, for example with reload or loss of eligibility. Check that the owner's correction blends from the current pose and FOV and returns to hip.

## Validation

- `IP1Editor Win64 Development` built successfully with the UE 5.8 source build.
- All nine headless `IP1.Weapons` tests passed. The ADS coverage includes matched FOV and pose endpoints, frame-rate-independent progression, reversals, zero aim durations, steady-aim entry and release, invalid settings, timer completion, and immediate cleanup on detachment, unequip, and ownership loss.
- The changed C++ files compiled for `IP1Server Win64 Development`. The target build stopped in existing squad code. `IP1RoleManager.cpp` uses `UEnum::HasMetaData`, which is unavailable in this target, and `IP1SquadManager.cpp` includes the unavailable `ToolWidgetsSlateTypes.h`.
- Interactive editor and multiplayer checks for Step 04 are pending.
