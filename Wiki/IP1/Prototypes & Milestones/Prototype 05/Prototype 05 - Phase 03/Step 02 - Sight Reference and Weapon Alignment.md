# Sight Reference and Weapon Alignment

The owning player can query a full-ADS transform for the equipped first-person weapon. The calculator aligns the evaluated sight socket with a target in camera space. [[Step 03 - First-Person Arms and Weapon Positioning]] applies the result to the arms.

## Sight socket and tuning

Use the weapon's configured `Sight Socket Name`, which defaults to `ADSSight`. Author a mesh socket on a bone that follows the receiver. Put its origin on the sight axis near the rear aperture. Point local +X from the rear aperture toward the top center of the front post, +Y to the rifle's right, and +Z up. The socket's axes describe the sight line independently of the imported mesh axes. Keep the existing arms `GripPoint` attachment and the firing system's muzzle socket separate.

| Setting | Effect on the target |
| --- | --- |
| Eye Distance | Add this distance in cm along camera-local +X. Default 15 cm. |
| Sight Location Offset | Add the offset in camera-local axes (+X forward, +Y right, +Z up) directly to `(EyeDistance, 0, 0)`. Default zero. |
| Sight Rotation Offset | Use this Unreal rotator as the target's orientation relative to the camera. Default zero. The rotation changes the target axes about the target origin. The location uses the same camera axes at any rotation. |

The unswayed target world transform is `TargetInCamera * CameraToWorld`. Use the existing `GetADSSettings()` sanitization and limits.

## Evaluated pose and transform spaces

The original solver used imported reference bones for the weapon and arms. The Garand idle rotates the receiver root away from that pose. Applying the reference correction to the animated rig could move and rotate the visible rifle and arms out of the view while the ADS alpha and FOV kept advancing.

The solver now reads the configured sight and the arms' `GripPoint` directly from their evaluated component-space bones. It composes them with the weapon's attachment-relative transform and the arms' authored hip placement. In Unreal multiplication order:

```text
SightAtHipInSway = SightInWeapon * WeaponRelativeToGrip * GripInArms * ArmsRelativeToADS
NeutralSwayInCamera = TranslationOnly(FirstPersonSwayPivot.RelativeLocation)
TargetInSway = TargetInCamera * NeutralSwayInCamera.Inverse()
ADSInSway = SightAtHipInSway.Inverse() * TargetInSway
```

`ADSInSway` is the ADS pivot's target relative to its actual parent. The current ADS transform is absent from the input chain, so the active blend cannot feed back into the next solve. The neutral sway frame keeps the existing view and rig sway additive. Camera stance, lean, and control rotation carry the whole rig, and visual recoil still enters through the weapon's render matrix. Missing sockets, unavailable bone poses, incompatible attachments, and invalid rigid transforms leave the pivot at hip.

## Blueprint and Step 03

- `TryGetADSAlignmentTransform(OutCorrection)` returns success and the full-ADS delta. Failure returns identity, which is also a possible successful result for an already aligned baseline.
- `HasValidADSSightReference()` reports whether the current local presentation can resolve that delta. Query once with the Try node when you need both the result and validity.
- The owning player can query during play after the weapon is equipped and attached to `GripPoint`, with the first-person camera, arms, and sockets available. Dedicated servers and remote proxies have no local result. Replacement, detachment, and shutdown invalidate availability without retaining cached alignment.

## M1 Garand setup

`BP_IP1Character` and `BP_IP1WeaponComponent_Test` use `/Game/Weapons/M1_Garand/SK_M1Garand`. The mesh has an `ADSSight` mesh socket under the receiver's `root` bone. It was placed at the rear aperture center and aimed at the front post using the mesh's reference geometry.

To inspect or recreate it, open `SK_M1Garand` in the Skeletal Mesh Editor and switch to the reference pose. In the Skeleton Tree, select `root`, add a socket named `ADSSight`, and ensure it is a mesh socket. Set its relative location to X `0.00000`, Y `2.94470`, Z `6.71165` cm and rotation to Pitch `-0.00509`, Yaw `90.00031`, Roll `0` degrees, with unit scale. Check that local +X passes through the center of the front blade’s top edge. In receiver reference space, that edge is centered at approximately X `-0.00037`, Y `70.34639`, Z `6.70567` cm. The original aim point was farther back and lower, which made the front blade appear above the aperture center at full ADS. Keep `Sight Socket Name` at `ADSSight`. In the weapon component's `Weapon > Aiming > Presentation` settings, start at 15 cm eye distance and zero location and rotation offsets.

## Diagnostics and play checklist

Enable `Draw ADS Alignment Debug` and/or `Log ADS Alignment Debug` under `Weapon > Aiming > Debug` on the equipped weapon Blueprint. Both flags default off and apply only to the local equipped rig in builds with debug drawing enabled. The drawing shows camera and evaluated sight axes. The log samples twice per second and includes camera world pose, forward axis, FOV, sight world pose, hip/target/current pivot transforms in sway-parent space, ADS alpha, authored arms placement, and arms/weapon visibility. An unavailable sight or target is labeled in the log.

1. Keep the default 15 cm eye distance and zero offsets for initial Garand validation. At full ADS, check the rear aperture and front post over the camera center in standing, crouch, prone, and both leans.
2. Temporarily set a missing sight name. The Try node should return false with identity, the camera axes should remain available, and the weapon should stay at hip while FOV follows ADS.
3. Repeat on the listen-server host and the remote owning client. Check that each gets its own local presentation and simulated proxies stay at hip.

## Original Step 02 validation

- UE 5.8 source build of `IP1Editor Win64 Development` succeeded.
- All nine headless `IP1.Weapons` tests passed. The alignment test composes the result back onto the original sight and checks position, orientation, coordinate-frame invariance, tuning, and invalid inputs. The rifle test exercises the local attachment chain, sway independence, missing references, inactive camera, and detachment.
- A separate editor commandlet reopened the saved mesh and verified the `root` parent, rear-aperture origin, and front-post direction.
- Interactive PIE, multiplayer, and the visual play checklist remain pending.

## Garand sight picture calibration

Reopened the saved mesh and verified its socket rotation. In a rendered steady-aim PIE session, the rear aperture center and the measured front blade tip projected to the same viewport pixel. The captured sight picture shows the blade centered in the aperture.
