# First-Person Arms and Weapon Positioning

The owning player's arms and equipped Garand move from their authored hip pose to the camera-relative ADS reference. The same local `ADSAlpha` drives ADS and steady aim. At full aim, the evaluated sight origin and axes reach the configured target in the unswayed frame. The existing sway and visual recoil still apply.

## Component hierarchy

```text
Capsule
  StanceCameraRoot
    LeanOffsetRoot
      FirstPersonCamera
        FirstPersonSwayPivot
          FirstPersonADSPivot
            CharacterMesh1P
              GripPoint -> equipped weapon
```

The character's stance and lean code move the camera rig. `CalcCamera` owns the existing sway rotation and the corresponding view sway. The character owns the ADS pivot. The arms retain their Blueprint-authored relative transform and the weapon attaches at `GripPoint`. Aim recoil updates control rotation. The arms and weapon share the visual kick and recovery through their render transforms.

## Alignment and lifecycle

The Step 02 solver returns a rigid delta in unswayed `FirstPersonSwayPivot` space. The ADS pivot is its direct child and sits at identity in the hip pose, so the correction is already in the pivot's parent space. The reference chain follows Unreal's multiplication order.

```text
SightInCamera = SightInWeapon * WeaponRelativeToGrip * GripInArms
              * ArmsBaselineRelative * ADSCorrection * NeutralSwayFrameInCamera
```

The character writes identity at alpha 0 and the solved correction at alpha 1. Between those endpoints it interpolates translation linearly and slerps rotation at unit scale. The existing aim-state path updates the layer on input and accepted-state changes. Its timer advances the same alpha and applies the layer before the engine's camera update, where the parent adds sway.

Each active update resolves the current evaluated sight and grip in mesh space and composes the hip chain with the ADS pivot omitted. Aim-in and aim-out always blend against the same identity hip endpoint. A missing or invalid reference restores identity while the regular aim and FOV behavior continue. Reload, downing, death, and aim corrections use the existing aim-out path. Unequip, detachment, weapon replacement, ownership loss, and EndPlay clear the layer.

On a listen-server host, the authority's existing evaluated muzzle socket also moves when the local rig moves. The shot path resolves that position through the sway parent with the ADS pivot removed. This preserves the existing evaluated muzzle position, fallback, handling, and obstruction checks.

## Editor setup

Close the editor before rebuilding `IP1Editor Win64 Development`, then reopen the project. The native constructor creates the new parent, so use a full target build with the editor closed for the hierarchy change. In `BP_IP1Character`, check that `CharacterMesh1P` is under the inherited `FirstPersonADSPivot` and retains its authored relative transform. The weapon still attaches to the arms' `GripPoint` when equipped. Keep both inherited pivot scales at one and the ADS pivot at identity in the Blueprint defaults. Use the Garand socket and tuning from [[Step 02 - Sight Reference and Weapon Alignment]].

The existing `BP_IP1Character` inherited the new hierarchy and retained its authored arms offset in PIE. Its current setup needs only the target rebuild and editor restart.

## Visual play checklist

1. Enable Draw ADS Alignment Debug and Log ADS Alignment Debug on the Garand. At full ADS, compare the live sight axis to the viewing direction and check that both meshes stay visible. Temporarily zero visual recoil and sway to isolate the base sight picture if needed.
2. Restore sway and recoil. Fire and cycle while aiming and check that the view and weapon retain their existing motion. Compare the rendered sight picture in standing, crouch, prone, and both leans.
3. Repeatedly enter and exit ADS, reverse during a transition, and use Shift to switch between ADS and steady aim. Check that the weapon returns to the same hip placement.
4. Reload while aiming, then test downing, death, and redeployment. Check aim-out and the reset on the next pawn.
5. Substitute a missing sight socket and check hip placement while zooming. On a listen-server host and an owning client, confirm local positioning and check that simulated proxies stay unaffected. Test server rejection with latency emulation.

## Original Step 03 validation

- The UE 5.8 source build of `IP1Editor Win64 Development` succeeded with the editor closed.
- All nine headless `IP1.Weapons` tests passed. The Garand test covers a translated and rotated sway parent, full reference alignment, midpoint translation and rotation, reversals, exact hip resets, repeated transitions, missing sight and inactive camera fallback, detachment, and the uncorrected muzzle used by local authority. The existing suite also exercises aim interruption, cycling, spread, sway, and recoil.
- Offscreen listen-server PIE verified the Blueprint hierarchy, authored hip offset, and `GripPoint` on both the host and the owning client. Both reached full ADS, switched to steady aim, and returned to hip while remote rigs stayed at hip. The client kept full alpha during missing-socket fallback. The host fired and reloaded from ADS, then returned to hip. This Garand setup used semiautomatic fire without a separate cycle in the PIE check. The owning client's ADS reset on downing and its new pawn started at hip after redeployment.
- The full visual play checklist remained pending at Step 03. The ADS alignment fix replaced the original imported-pose baseline.
