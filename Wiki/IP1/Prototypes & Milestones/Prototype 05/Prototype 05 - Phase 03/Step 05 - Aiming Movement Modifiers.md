# Aiming Movement Modifiers

Tune the caps in the character movement component's `Movement Settings` under `Movement | Speed`. The defaults keep aiming slower than ordinary movement in each stance. Standing uses the Phase 01 design value.

| Resolved stance | Setting | ADS and steady aim | Ordinary speed |
| --- | --- | ---: | ---: |
| Standing | `StandingADSSpeed` | 150 cm/s | 220 walk, 380 run, 550 sprint |
| Crouching | `CrouchingADSSpeed` | 120 cm/s | 180 cm/s |
| Prone | `ProneADSSpeed` | 60 cm/s | 85 cm/s |

The effective grounded speed is the minimum of the ADS cap and the speed already permitted by stance, resolved pace, and existing lean restrictions. Non-finite caps use the stance default. Negative values clamp to zero. A zero cap prevents ordinary movement input, including analog input, from generating speed. Existing braking still controls how quickly the pawn slows down. Aim release restores the speed permitted by the current movement state.

ADS entry is rejected during a resolved sprint. An eligible ADS press discards a queued sprint request, and sprint resolution is blocked during active ADS. Shift requests steady aim while aimed and sprint from hip. Releasing Shift returns steady aim to ordinary ADS, and releasing ADS with Shift held does not generate a new Shift press. Steady aim uses the ordinary ADS cap.

## Prediction and server validation

The locally predicted weapon aim mode applies the cap immediately, including during aim-in. The weapon's reliable aim requests and confirmations still govern accepted weapon aim, firing and handling. The movement cap uses gameplay state and is independent of camera FOV and `ADSAlpha`.

Each saved move records a single ADS movement bit in `FLAG_Custom_3`. Walk, sprint, and prone retain their existing compressed flags. Lean retains its two packed bits. ADS changes stop move combination and make those moves eligible for resend. Unreal passes the recorded flags to `MoveAutonomous` after `PrepMoveFor`. Replay uses the saved ADS bit during that move, then restores the live movement context without changing the weapon mode or issuing aim or presentation callbacks. The weapon's pace listener ignores historical pace transitions during replay.

On the server, a set bit can apply the cap before the corresponding aim RPC arrives, provided the equipped weapon passes the existing aim eligibility checks. The bit only constrains that move. The server does not grant weapon aim or change its aim interruption generation from movement packets. Accepted ADS still applies while the release RPC is in flight, including on moves requesting sprint. When the RPC and movement packets represent different moments, the server can briefly use a stricter cap or reject an ADS entry if it still sees a resolved sprint. The existing aim confirmation and movement correction paths reconcile subsequent moves.

Reload, loss of eligibility, rejection, downing, death, equipment changes, and possession changes feed through the existing weapon and character state. Aim eligibility includes deployment, grounded movement, and the currently equipped aim weapon. Unequip and detachment clear active aim, and the per-move bit has no lifetime beyond the move being processed. A redeployed pawn starts from its own weapon and movement state.

## Validation

- `IP1Editor Win64 Development` built with the registered Cobra UE 5.8 source engine.
- All ten headless `IP1` tests passed, including `IP1.Movement.ADS.SpeedAndPrediction` and the nine existing weapon tests.
- Scripted Play In Editor passed on a dedicated server with two clients and on a listen host with one remote client. Both runs used 75–125 ms of simulated outgoing packet lag and 3% packet loss. The checks exercised the bound aim and sprint actions, all three ADS caps during movement, steady aim, aim release with Shift held, ADS rejection during sprint, rapid input changes, reload, downing, and redeployment. Owner and authority agreed on the caps after correction and saved-move replay.
- Changed runtime files compiled for `IP1Server Win64 Development`. The build remains blocked by the existing use of `UEnum::HasMetaData` in `IP1RoleManager.cpp` and the unavailable `ToolWidgetsSlateTypes.h` include in `IP1SquadManager.cpp`.
- Remaining manual checks cover physical key mappings, detachment and weapon replacement in multiplayer, and running with a standalone dedicated-server executable once the server target builds.

## Editor setup and play checks

Reopen the project with the rebuilt editor to load the reflected movement settings. The new defaults require no Blueprint wiring or asset edits. For custom speeds, tune the three caps on the character movement component so the server and client use the same class defaults.

1. On a listen server with one remote client and a dedicated server with two clients, hold movement through ADS entry, stance changes, steady aim, and ADS release. Compare the displayed ground and maximum speeds on owner and authority with `ip1.Debug.Movement 2`. Allow the existing braking to bring ground speed down to the new maximum.
2. Exercise the physical Shift binding during ADS and from hip. Release ADS with Shift held, then release Shift. Try to aim during a resolved sprint and alternate sprint and ADS rapidly.
3. Repeat with latency and packet loss. Use `p.NetShowCorrections 1` to inspect corrections and compare both sides once input settles.
4. Reload, become downed, die, and redeploy while testing ADS. Check that the new pawn starts at hip speed. Where supported, unequip or replace the active weapon and verify that the old weapon's aim is cleared.
