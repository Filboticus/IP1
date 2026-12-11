# Recoil and Recovery

Each shot captures its direction before it adds recoil. The active native first-person camera is sampled directly for direction so a follow-up shot sees the latest control rotation even when the player camera manager has yet to refresh its cache. The server still validates the submitted view origin and direction, traces from its own eye position, spends ammunition, and applies damage.

The owning client predicts eligible shots, including eligible automatic follow-ups. A listen-server player gets the impulse after local authority accepts the shot. Automatic replies retain their existing cadence and sound handling. Client replies never change recoil. A locally blocked automatic probe can still resolve through the existing cadence protocol. The client applies no kick for that probe. A rejected prediction leaves a brief impulse to settle through the ordinary recovery path. Horizontal recoil is sampled once wherever the impulse is applied. Recoil is a local handling mechanic.

The weapon tracks only its remaining contribution to control rotation. Opposing look movement pays down the tracked offset per axis. Input beyond that amount and input in other directions stay in the player's aim. Recovery begins after the last impulse's delay and removes the residual contribution exponentially. Pitch and yaw use camera-manager limits. Only the angle actually applied counts toward aiming recoil. On downing, death, unequip, or ownership loss the weapon drops its remaining contribution and keeps the current view orientation.

Visual recoil is a mesh-local render transform applied before the authored weapon-to-world transform. The native attachment remains `StanceCameraRoot → LeanOffsetRoot → FirstPersonCamera → CharacterMesh1P/GripPoint → WeaponComponent`. ADS FOV, animation, and attachment transforms keep their existing paths. Collision, gameplay sockets, and traces use the original component transform. Visual kick starts from the owning player's shot and settles through a damped translation and rotation independently of aim. Reload acceptance stops the automatic loop and clears the kick target so the displayed pose settles smoothly.

## Blueprint and tuning

The existing native hierarchy requires no Blueprint changes. For a custom weapon Blueprint, keep the `IP1WeaponComponent` mesh under the first-person camera to receive the render kick. Edit `Weapon → Recoil` on the weapon component. `Get Aim Recoil Offset` returns yaw and pitch in degrees. `Get Visual Recoil Transform` returns the displayed weapon-local translation and rotation. These outputs are local presentation data for animation consumers.

| Property | Default |
| --- | --- |
| Pitch Per Shot | 0.9° up |
| Yaw Per Shot | −0.25° to +0.25° |
| ADS Multiplier | 0.7 for aiming and visual impulses, including steady aim while ADS is active |
| Aim Recovery Delay | 0.12 s |
| Aim Recovery Speed | 8 s⁻¹ |
| Max Aim Offset | 6° combined yaw and pitch |
| Visual Translation Per Shot | −2 cm X, 0 cm Y, +0.5 cm Z in mesh space |
| Visual Rotation Per Shot | +3° pitch, 0° yaw, +0.4° roll |
| Visual Kick Speed | 32 s⁻¹ |
| Visual Recovery Speed | 12 s⁻¹ |
| Max Visual Translation | 5 cm |
| Max Visual Rotation | 8° combined rotation |

For a first tuning pass, set both yaw endpoints to zero and compare single shots before adjusting pitch. Tune visual translation and rotation at the weapon's grip pose. Reduce the ADS multiplier if the sight picture moves too far. Raise the aim delay or lower the recovery speed if closely spaced shots feel too independent. Compare short bursts and sustained fire at the intended cadence.

## Manual multiplayer verification

1. In two-player listen-server PIE, test semi and automatic fire from both windows. Aim at a wall, disable yaw kick for repeatability, and compare the first impact with the original aim. Check that the next shot follows the rising aim and that the local view and weapon kick once per shot on both peers.
2. Repeat with a dedicated server and two clients. Enable network emulation, add latency, and test a release and re-press with a reply in flight. Force a server rejection in a test session by tightening the server's view-origin tolerance. Watch the temporary predicted kick settle without restoring an earlier view or overwriting newer recoil. Observe the other player for local camera or mesh kick.
3. During a burst, move the mouse or right stick against recoil. Release and stop moving. Repeat with partial, full, and excess compensation. Verify that partial compensation leaves only the residual to recover and full compensation leaves the new view in place. Repeat at the upper pitch limit and with `t.MaxFPS` at 30, 60, and 120.
4. Switch ADS on and off during recovery and repeat from a lean and crouch. Check that the grip pose follows the existing hierarchy. Test dry fire, reload acceptance, bolt cycling, downing, death, and unequip while recoiling. Verify that the render offset clears on lifecycle changes and that recovery does not move a newly possessed view.
