# Step 06 Extension - Timed Steady Aim and Breath Recovery

Ready -> Holding -> Recovering -> Ready is separate from aim mode. Holding selects SteadyAim; expiration retains ordinary ADS when permitted. Early release and aim interruptions return to Ready without a lockout. Only reaching the full hold deadline enters Recovering. No stamina or sprint endurance changes.

## Timing and input

BreathSettings defaults: HoldDuration 10 s including inhale, SettleDuration 0.4 s, RecoveryDuration 3 s, HoldSwayMultiplier 0.05, RecoverySwayMultiplier 2. Durations clamp to 0.1-60 s hold, 0.01-hold settle and 0.1-30 s recovery; non-finite values use defaults. Sway clamps to 0-1 and 1-5. Cosmetic translations and angles are bounded to 5 cm and 5 degrees.

Hold ADS and press Shift. Releasing Shift or ADS ends the hold. Early release allows immediate re-entry with a fresh 10-second budget. Sway returns smoothly to normal, and re-entry blends from current sway. Only full expiration incurs recovery and exhale. Expiration does not request sprint. Shift held through expiration cannot restart; pressing during recovery consumes the press without queuing. Release and press again after recovery. The pawn retains the authoritative recovery deadline across weapon replacement.

## Authority and prediction

The existing aim update timer checks server timestamps. A replicated phase snapshot contains start/end time and envelope parameters rather than countdown ticks. Aim confirmations carry that snapshot even for rejection. Request IDs and interruption generations guard corrections. Owners predict phase and use estimated server time; cosmetic inhale retains its predicted start across confirmation. Hosts use the authority path once. Downed/dead updates clear active phase; EndPlay uses existing timer cleanup. New pawns begin Ready.

## Presentation

The previous SteadyAimSwayMultiplier is superseded on this path. Existing stance/movement sway receives the timed modifier once, on both server shot sampling and owner presentation. Spread, look, recoil, firing, cycling, FOV, sensitivity and depth of field retain their existing paths. Recovery retains the ordinary ADS pose target.

Holding adds no cosmetic translation or rotation: its settle uses gameplay sway to preserve the iron-sight eye line. Full-expiration recovery adds cosmetic exhale translation and rotation to arms and attached gun together. Cosmetic motion does not rotate the camera or enter the gameplay sway direction calculation. It smoothly returns to neutral when aiming becomes ineligible. The ADS pivot retains sight alignment ownership. Recovery captures current sway and uses continuous envelopes without accumulating offsets.

## Blueprint/editor setup

Restart the rebuilt editor and compile affected character/weapon Blueprints. No new animation Blueprint nodes, assets or HUD meter are required. Tune the weapon component's BreathSettings, using ExhaleTranslation/ExhaleRotation for expiration recovery. InhaleTranslation/InhaleRotation remain for asset compatibility but no longer drive holding motion. Do not duplicate these transforms in ABP_IP1Character.

Blueprint getters: GetBreathSettings, GetBreathState, GetRemainingHoldTime, GetRemainingRecoveryTime, GetBreathProgress (normalized current phase), IsSteadyAimAvailable. OnBreathChanged reports snapshots; consumers should deduplicate states for future one-shot audio. Existing aim delegates remain available.

## Validation and remaining checks

IP1Editor and IP1Server Win64 Development built successfully using Cobra_UE58 at D:/UnrealEngine/UE_5.8_Source. The new IP1.Weapons.Breath.Timing test covers expiration, early release, recovery rejection, no queued restart, invalid settings, sway boundaries and fresh pawn state. The ADS flow test uses short recovery to retain rapid transition coverage.

Remaining runtime checks: visual inhale/exhale quality, physical input at multiple frame rates, firing/cycling, reload, stances/lean, ADS exit, replacement, downing/redeployment, listen host and dedicated server with two clients under latency/loss. Rejection and stale-response behavior still require multiplayer verification. Headless tests do not establish visual quality or Blueprint integration.

Final headless run: all 10 IP1.Weapons tests passed (Saved/Logs/BreathVerified.log). The first passes caught an obsolete static-sway expectation and a listen-host muzzle translation regression; both were corrected and the full suite rerun. Feature-scoped git diff --check passes. The full check reports only pre-existing trailing whitespace in IP1GameMode.cpp:55 and IP1GameMode.h:44; those edits were preserved. No in-editor play or multiplayer sessions were performed.

## Shift responsiveness follow-up

A fresh Shift press now resolves an elapsed recovery deadline before eligibility is tested. Local ADS/steady zoom samples at camera-frame time instead of displaying only the 60 Hz timer samples. The ADS alignment solver excludes cosmetic breath translation so it does not counteract the inhale. Hold/recovery durations and the no-queued-press rule are unchanged. Regression checks cover the recovery deadline press and alignment invariance during inhale. Validation: editor build passed after closing the editor to release its DLL lock. All 10 IP1.Weapons tests passed, including the new recovery deadline and inhale-alignment assertions (Saved/Logs/SteadyResponsiveness.log). Feature-scoped diff checks passed. Physical input feel and multiplayer have not been play-tested for this follow-up.
Dedicated-server build also passed for the Shift responsiveness follow-up.

## Sight alignment and expiration-only recovery revision

The supplied video shows the front post dropping below the rear aperture around 2.4-2.6 seconds. Holding no longer adds the independent inhale rise/tilt. Existing ADS alignment is preserved throughout zoom, without moving the camera to follow the rifle. No Blueprint rewiring is required.

Early Shift release, including a three-second hold, returns immediately to Ready. Release at or after the exact deadline still incurs recovery. Re-entry starts its sway blend from the current value without a discontinuity. Full expiration still requires release/repress after recovery; input during recovery is not queued. This supersedes the original recovery-on-every-release design.

Editor build passed. All 10 IP1.Weapons tests passed (Saved/Logs/SteadySightRecovery.log), including immediate re-entry, three-second release/repress, sway continuity, deadline expiration and holding transform neutrality. Feature-scoped git diff --check passed. Physical sight feel and multiplayer latency checks remain unverified.

## Character Blueprint audio hooks

Override PlaySteadyAimInhale and PlaySteadyAimExhale in the Character Blueprint and call Play Sound 2D with your chosen cues. Inhale fires on locally accepted/predicted hold start; exhale fires only when the full hold expires. No cues are assigned in C++.

Audio setup: Assign SteadyAimInhaleSound and SteadyAimExhaleSound on each Character Blueprint class defaults under Weapon > Breath. C++ plays the selected cues locally; Blueprint event wiring is no longer needed.

Steady-aim sway tuning: native HoldSwayMultiplier is now 0.0575 (15% more residual sway than 0.05). Existing weapon Blueprint overrides take precedence; set their BreathSettings.HoldSwayMultiplier to 0.0575 to match.

Inhale overlap fix: C++ retains the local inhale audio component and starts a new inhale only after the previous clip stops playing. Releasing/repressing Shift during the clip does not stack another copy. Exhale playback is unchanged.

Camera recoil follow-up: Recoil.RetainedCameraKickFraction defaults to 0.25. Each shot applies its full control-rotation kick; aim recovery removes only the remaining 75%, leaving a persistent camera/shot-direction offset. Tune on the weapon component under Weapon > Recoil > Aim. IP1Editor built and IP1.Weapons.Recoil passed headlessly. In-editor sight feel and network firing remain to be checked.
