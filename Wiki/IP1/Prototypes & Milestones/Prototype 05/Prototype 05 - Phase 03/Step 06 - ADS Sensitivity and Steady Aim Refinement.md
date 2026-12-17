# Step 06 - ADS Sensitivity and Steady Aim Refinement

`AIP1Character::Look` scales yaw and pitch once, after Enhanced Input evaluates the look action and before the local player controller applies its axis scales. The weapon supplies the multiplier from the same local blend values that drive the ADS pose and camera FOV. Owning clients use predicted presentation, and listen-server hosts use accepted local presentation.

## Weapon settings

| Property | Native default | Full-blend behavior |
| --- | --- | --- |
| `ADSLookSensitivityMultiplier` | 1.0 | Scales normal look at full ADS. |
| `SteadyAimLookSensitivityMultiplier` | 1.0 | Scales normal look at full steady aim. |

Both values are absolute relative to the player's normal hip sensitivity. The runtime clamps finite settings to 0.05–4.0 and uses 1.0 for non-finite values. Hip always uses 1.0. The equipped Garand Blueprint also resolves both multipliers to 1.0, so the shipped configuration uses normal look sensitivity in all three modes. Existing Blueprint overrides are used as authored within those bounds.

~~~text
AimedSensitivity = Lerp(ADSMultiplier, SteadyAimMultiplier, SteadyAimAlpha)
LookSensitivity = Lerp(1.0, AimedSensitivity, ADSAlpha)
~~~

Aim changes and server corrections retarget from the current transition values. ADS entry and exit use the weapon's existing aim durations. Shift release blends toward ordinary ADS sensitivity while the full ADS pose is retained. Releasing ADS while steady aiming fades both blends toward hip.

## Input and steady aim

- `IMC_Default` feeds `Mouse2D` displacement into `IA_Look`. The mouse axis configuration specifies 0.07 sensitivity, zero dead zone, a linear response, and no axis-config inversion. The character applies the same scalar to both axes after Enhanced Input processing, which preserves the mapping's axis modifiers and the controller's configured yaw and pitch scales. There is no frame delta applied in the character's look handler.
- The shipped look mapping has no right-stick binding. A gamepad mapping that feeds `IA_Look` would receive the same final multiplier after its mapping modifiers and rate conversion, if authored.
- UE 5.8 Enhanced Input evaluates this action from raw key values and the mapping and action modifiers. The legacy `bEnableFOVScaling` setting applies to the legacy axis path, and the shipped look action and mapping have no Enhanced Input FOV modifier. Control-rotation recoil and recovery use the existing separate path.
- Hold ADS, then press Shift to request steady aim. Release Shift to return to ADS, or release ADS to leave both modes. Shift from hip requests sprint. Steady aim requires ADS eligibility and shares the ordinary ADS movement cap and pose target.
- The weapon evaluates the animated sight using the existing ADS alignment solver. The steady blend affects zoom and sensitivity independently of the ADS pivot. It introduces no sight offset. The existing handling calculation applies `SteadyAimSwayMultiplier` once to the sway target, with authority using the accepted aim mode.
- Native FOV endpoints are 90° hip, 80° ADS, and 40° steady aim. The equipped Garand Blueprint uses those same endpoints. The camera resolves FOV from the same two blend values and clamps the endpoints in descending order. The default `ZoomInterSpeed` of 12 gives a 0.25 s full steady-aim transition.

## Interruptions and Blueprint access

Reload, aim rejection or correction, loss of eligibility, downing, and death use the existing retarget to hip while local presentation is valid. Removing, detaching, or replacing the weapon, losing possession, and EndPlay clear the local blends. A missing or nonlocal weapon returns 1.0, and the replacement weapon or respawn starts at hip. No sensitivity state is stored in the controller, input assets, or replication.

The weapon's BlueprintPure `GetEffectiveLookSensitivityMultiplier()` returns the same value as the character's look path. `GetADSAlpha()` exposes pose progress, and `OnLocalAimChanged` and `OnAuthoritativeAimChanged` remain available for discrete mode notifications.

## Editor setup and tuning

Reopen the project with the rebuilt editor target. The existing ADS sight socket, `GripPoint` attachment, and input bindings provide the required setup. To tune a weapon, edit `ADS Settings > Look Sensitivity` on its weapon component. For a comparison pass, try 0.75 ADS and 0.25 steady aim, then adjust on the test range. These values are test examples. The authored sensitivity and FOV settings were preserved.

## Validation

- `IP1Editor Win64 Development` built with the source engine registered as `Cobra_UE58`.
- All 10 headless `IP1.` tests passed. The local aim flow checks sensitivity endpoints, simultaneous blends, reversals, invalid settings, and neutral fallback after aim-out, unequip, and ownership loss. The suite also covers recoil, sway, sight alignment, and ADS movement prediction.
- Offscreen listen-server PIE passed with a host and remote client, 75–125 ms simulated outgoing lag, and 3% loss. The same injected `Mouse2D` input turned both players by 3.5° yaw and −1.75° pitch at hip. Both axes reached 75% of that response in ADS and 25% in steady aim with temporary test settings. Three steady-aim cycles retained sight alignment. Simulated proxies returned 1.0. Host reload and remote downing restored hip sensitivity, and the remote client redeployed with neutral look.
- The changed character and weapon files compiled for `IP1Server Win64 Development`. The build stopped on existing errors in `IP1RoleManager.cpp` (`UEnum::HasMetaData`) and `IP1SquadManager.cpp` (`ToolWidgetsSlateTypes.h`).

## Remaining play checks

1. Compare the same physical mouse displacement at hip, ADS, and steady aim. Repeat at several `t.MaxFPS` caps and try both axes and any local inversion settings.
2. Rapidly alternate the physical ADS and Shift inputs while standing, crouched, prone, and leaning. Compare the rendered sight picture across repeated steady-aim transitions and confirm the existing ADS movement caps.
3. Compare recoil kick and recovery with two sensitivity settings, then reload, become downed, and redeploy while aiming. Repeat with a remote client under latency and exercise a rejected ADS request.

## Timed steady aim extension

See [[Step 06 Extension - Timed Steady Aim and Breath Recovery]] for timed hold, recovery, tuning and validation. This supersedes the indefinite steady-aim sway behavior described above.
