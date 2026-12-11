# Accuracy and Handling

The firing request carries the existing view origin and unswayed aim direction. Local aim includes any recoil left by earlier shots. The server applies the existing origin and control-rotation checks to that base aim, then adds sway and samples a single direction uniformly by solid angle inside the current spread cone. A zero cone uses the pre-spread aim directly. The server uses the sampled direction for both the trace and the confirmed shot event. It consumes one round and starts the existing cadence and cycle on acceptance, including on misses.

The owning camera uses the same sway function before drawing the first-person view. An identity-default pivot under `FirstPersonCamera` applies the same world rotation to the first-person mesh and weapon. Sway is computed in a roll-free basis derived from the aim direction. This gives the camera and server the same forward direction for identical inputs while preserving the camera's existing roll. The authored camera and grip transforms and the shot origin retain their existing paths. Recoil applies after the shot captures base aim. The weapon's mesh-local render kick still composes with the sight pose independently.

## Network behavior

The server uses its clock and authoritative stance, ground velocity, and ADS or steady-aim state. The owning player predicts handling transitions locally and samples the phase from GameState's synchronized server clock. The clock falls back to local world time until GameState is available. The server samples sway at receipt, so latency, clock error, or an aim or movement transition can cause the camera and shot to sample different offsets. Neither the phase nor the envelope comes from the fire request. The existing base-aim validation tolerance applies unchanged.

The sway envelope is capped at 2° combined, so camera and server sway can differ by up to 4° for identical base aim under extreme settings or clock/state disagreement. Default standing ADS at rest has a 0.47° envelope. At the default frequencies, a phase timing difference of 100 ms puts the standing ADS sway difference at about 0.13° or less while the envelope agrees. This bound covers sway alone. Local aim prediction, camera effects, and spread can independently affect the sight picture or the final shot.

`On Shot Direction Confirmed` reports the trace direction for every accepted shot on authority. The owning remote client also receives it, quantized, in the existing automatic-fire acknowledgment. A listen-server owner receives the authority event once. Remote semiautomatic fire retains the existing request-only protocol.

## Configuration

Edit **Weapon → Handling** on each weapon component. Movement is the actual horizontal ground speed. Standing weapons blend from the stationary multiplier of 1 to the walking multiplier over the configured walk-speed range, then to the running multiplier over the walk-to-run range. Crouching and prone blend from 1 to the walking multiplier over their respective speed ranges. Lean affects handling only if it changes actual speed. Rates are exponential response rates in inverse seconds. A zero rate switches immediately to the target.

| Property | Default |
| --- | --- |
| Hip Spread Half Angle / ADS Spread Half Angle | 1.1° / 0.15° |
| Walking / Running Spread Multiplier | 1.35 / 2.0 |
| Standing / Crouching / Prone Spread Multiplier | 1.0 / 0.8 / 0.6 |
| Spread Interpolation Speed | 12 s⁻¹ |
| Sway Pitch / Yaw Amplitude | 0.28° / 0.38° |
| Sway Pitch / Yaw Frequency | 0.55 Hz / 0.37 Hz |
| Walking / Running Sway Multiplier | 1.3 / 1.8 |
| Standing / Crouching / Prone Sway Multiplier | 1.0 / 0.75 / 0.5 |
| Steady Aim Sway Multiplier | 0.3 |
| Sway Transition Speed | 10 s⁻¹ |

Sway fades in with ADS, scales down while steady aim is valid, and fades out when ADS ends. Set both spread half-angles to zero to isolate sway. Set either sway axis's amplitude or frequency to zero to disable it. The evaluation clamps the spread to 15°, response rates to 120 s⁻¹, sway frequencies to 3 Hz, movement and stance multipliers to 4, and steady aim to the range from 0 to 1. Non-finite settings evaluate to zero. Author matching weapon defaults for both builds so the local presentation estimate uses the server's authored settings.

## Blueprint integration

The native first-person rig requires no Blueprint updates. Its mesh now attaches under `FirstPersonCamera → FirstPersonSwayPivot → CharacterMesh1P`, with the weapon still at `GripPoint`. Custom rigs that override camera selection or attachment should use the native first-person camera and attach their sight mesh under `FirstPersonSwayPivot`. Keep the pivot at its native identity transform. If authored camera code bypasses native evaluation, it must use the handling offset once for matching presentation.

`Get Current Spread Half Angle` and `Get Current Sway Offset` return server values on authority and predicted presentation values on the owning client. They return zero on other clients. `Get Handling Settings` returns the authored configuration.

## Dedicated-server and tuning checks

1. Run two clients in dedicated-server PIE. Disable spread and recoil in a test weapon, enable ADS sway, and fire at a wall from a stationary stance. Compare the rendered sight with the authority's `On Shot Direction Confirmed` event. Test both fire modes and use the automatic acknowledgment to compare the owning client's confirmed direction. A second client should observe damage only from the server trace.
2. Repeat with network emulation and roughly 100 ms of one-way delay. Compare the confirmed direction with the sight while aimed at rest, then during an ADS or movement transition. The steady-state difference should track the documented phase bound. A transition can add an envelope mismatch. Repeat as the listen-server owner and check for one direction event and one recoil impulse per accepted shot.
3. With sway at zero, inspect the spread getter while stationary, walking and running, then crouching and prone. At rest, changing desired pace should leave the stationary cone unchanged. Toggle ADS with an exaggerated test cone so the transition is easy to see. Check that leaning at the same actual speed preserves the value and that firing remains blocked while sprinting or airborne.
4. Re-enable recoil and sway. Test ADS, the shared Left Shift input, and steady-aim release. Compare at `t.MaxFPS 30`, `60`, and `120`. Check that the sight follows the camera, sway resumes smoothly, the subsequent shot uses remaining recoil, and the controller's view does not drift. Down, kill, unequip, and repossess during ADS and verify the pivot returns to identity while the authored grip pose stays intact.
