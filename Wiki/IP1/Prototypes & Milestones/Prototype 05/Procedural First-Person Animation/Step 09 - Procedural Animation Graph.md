# Procedural Animation Graph

[[Procedural First-Person Animation]] · [Tutorial 09:48–11:41](https://www.youtube.com/watch?v=3OW6woGiXh8&t=588s)

## Objective

Layer motion onto the original local pose without losing breathing or aiming.

## Implementation

Three sequence branches retain their root controls and two boolean blends. The last blend feeds `Local To Component`, six `Transform (Modify) Bone` nodes, `Component To Local` and `Output Pose`. No slot, state machine or cached pose was present.

## Blueprint and defaults

Use `root` on `SK_Mannequin_Arms_Skeleton`. It parents both the arm chain through `pelvis` and the weapon socket chain through `ik_hand_root` → `ik_hand_gun` → `GripPoint`. Applying the same transform to both branches preserves the authored hand placement. The mesh has zero relative rotation. All six controls add in component space and ignore scale. Crouch uses −5° pitch and a compensated root translation of (−16.162808, 0, −1.381638) cm at full `CrouchAlpha`. This gives the intended (−2, 0, −2) cm offset about the camera. If the mesh placement or angle changes, recalculate translation as `Offset + Pivot − Rotation.RotateVector(Pivot)` with the camera pivot relative to the root in mesh space, currently (0, 0, 162.5) cm. Walking uses `WalkAnimPos`, `WalkAnimRot` and `WalkAnimAlpha`. Lag adds `LocationLagPos` at 1. Directional lag adds the two directional fields at 1. Dip adds `DipTranslation` at `DipAlpha`. Lag and dip ignore rotation.

See [[Procedural First-Person Animation#Editor setup and tuning]] for the five assigned curves under `/Game/FirstPersonArms/Curves/`.

## Sprint

The last control before `Component To Local` adds `SprintTranslation` and `SprintRotation` on `root`. Keep its Alpha at 1. C++ applies `SprintAlpha` before calculating pivot compensation. The shared transform swings the front left while keeping both hands attached. It approximates the elbow motion without separate elbow IK.

Tune **Settings → Sprint** on the character's procedural animation component. `SprintPivot` is camera-relative, near the rear hand. `SprintOffset` and `SprintPose` set the carry position and angle. `SprintSwing` and `SprintSwingRotation` vary the pose over the walking phase, which accelerates to 1.55 strides per second. The transition takes 0.32 s in and 0.24 s out. Grounded forward movement and resolved sprint pace activate it. ADS fades it out.

The sprint offset moves the pivot 5.5 cm forward, 1 cm right and 3 cm down. The pose turns 45° left and pitches 3° down to bring the front closer while giving the rear hand room to swing. The rear hand leads yaw by one eighth of a stride (`SprintSwingLead`), about 81 ms at full sprint. The rifle rises at each side and dips through the center. Adjust `SprintSwing.Y` for lateral travel and `SprintSwingRotation.Yaw` for the size of the turning arc. The evaluated pose test checks yaw, lateral travel, lift, depth stability and hand alignment.

## Multiplayer

No replicated bone transforms. The graph consumes the character component snapshot and retains the same input pose at zero weight.

## Status and testing

Implemented with partial gameplay validation.

- [x] Reloaded graph, sprint sweep, pullback, hand alignment and recovery, spine hierarchy, crouch pitch and dip displacement.
- [ ] Check arm and sight alignment through each branch of the original blend.
