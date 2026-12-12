# Project Cobra / IP1 — Agent Instructions

## Project context

- Project Cobra is a WWII tactical multiplayer FPS targeting 50v50 play, inspired by Hell Let Loose.
- Unreal Engine 5.8, C++, Blueprints, Enhanced Input, and UMG. The runtime module is `IP1`.
- `IP1.uproject` uses the custom engine association `Cobra_UE58`.
- Targets: `IP1` (game), `IP1Editor` (editor), and `IP1Server` (dedicated server).
- Current target settings are `BuildSettingsVersion.V7` and `EngineIncludeOrderVersion.Unreal5_8`. Preserve them unless the task explicitly changes engine compatibility.
- Resolve the actual engine installation on the current machine; do not assume the same absolute engine path on every computer.

## Working approach

- Read the relevant source and wiki documentation before implementing a change. Current source is authoritative for implemented behavior; wiki plans may describe unfinished work.
- Inspect `git status` and relevant diffs first. Preserve existing edits, untracked work, and binary assets. Never reset, clean, or overwrite unrelated work.
- Keep changes focused on the requested feature or fix. Follow surrounding conventions and extend existing systems before creating parallel ones.
- Complete routine implementation and verification within the requested scope. Ask for clarification when a consequential design decision cannot be resolved from the project or request.
- Do not commit, push, upgrade the engine, or add plugins/dependencies unless requested or required by an explicitly agreed task.

## Source map

| Location | Responsibility |
| --- | --- |
| `Source/IP1/Character/` | Character, health, infantry action state |
| `Source/IP1/Character/Movement/` | Custom movement, stances, leaning, prediction and saved moves |
| `Source/IP1/Weapons/` | Weapon handling, firing, aiming, ADS, recoil and spread |
| `Source/IP1/Weapons/Tests/` | Weapon automation tests |
| `Source/IP1/GameModes/` | Server game rules, replicated match state and manager ownership |
| `Source/IP1/Player/` | Controller requests, player state and life state |
| `Source/IP1/Squad/` | Squad membership, leadership, roles and summaries |
| `Source/IP1/Spawn/` | Spawn points, deployment validation, queues and waves |
| `Source/IP1/UI/` | Native widget classes and UI notifications |
| `Config/` | Project configuration and input settings |
| `Content/` | Unreal assets, including Blueprint implementations |
| `Wiki/IP1/` | Design, technical documentation and prototype plans |

## Multiplayer architecture

- Keep gameplay decisions server-authoritative: damage, ammunition, fire cadence, reloads, team/squad/role assignment, life state and deployment.
- Clients request actions through appropriately owned actors/components. Validate requests on the server against current state; never trust a client-reported hit or eligibility alone.
- Keep local prediction and cosmetic feedback separate from authoritative outcomes. Avoid duplicate effects on the owning client and listen-server host.
- `AIP1GameMode` contains server-only rules. Use replicated GameState/PlayerState data for client queries and UI.
- Squad, role and spawn managers are server-side UObjects owned by GameState. Clients consume replicated state/summaries; do not assume these managers exist on clients.
- Preserve replication declarations, `GetLifetimeReplicatedProps`, RepNotify functions, and delegate notifications. Ensure authoritative local listeners also receive necessary updates; RepNotify does not automatically run on the server when a property is assigned.
- Preserve movement prediction, saved-move serialization, combination rules and replay when changing movement state. Consider owning clients, simulated proxies and server corrections.
- Keep UI, camera and first-person presentation out of dedicated-server dependencies. Distinguish local control from authority.
- Avoid per-frame RPCs, unnecessary reliable traffic and world-wide actor scans, especially on paths that scale with player count.

## Gameplay constraints

- Preserve the team → squad → role → spawn selection/deployment flow and its server validation. Do not bypass spawn eligibility to fix UI symptoms.
- Route role assignment through the existing role manager and squad membership through the squad manager. Keep leadership, membership and selected role consistent.
- Preserve downed/death/redeployment cleanup, including action cancellation, timers, input state and first-person visibility.
- Weapon changes must preserve authoritative firing, ammunition, reloads, fire modes, cycling, recoil, spread, sway and shot-origin obstruction unless explicitly being revised.
- Stamina was intentionally excluded from infantry movement. Do not introduce a stamina system without a new design decision.
- Preserve the agreed roadmap: Prototype 05 Infantry Gameplay, Prototype 06 Territory Control & Objectives, Prototype 07 Dedicated Server & Multiplayer Infrastructure. Do not renumber or reorder milestones without discussion.

## Unreal C++ and Blueprint conventions

- Follow Unreal naming (`A`, `U`, `F`, `E`, `b`) and existing IP1 class/file organization.
- Keep each `.generated.h` include last in its header. Use explicit includes and forward declarations where appropriate.
- Use reflected properties for UObject references that require garbage-collection tracking. Respect ownership and object lifetime; validate references at lifecycle boundaries.
- Call the appropriate `Super` lifecycle methods. Clean up timers and delegates on teardown, and prevent duplicate bindings during widget reconstruction or possession changes.
- Preserve reflected names, signatures, enum values, component names and Blueprint hooks where practical. If an intentional change breaks assets, provide redirects or precise migration instructions as appropriate.
- Expose tuning values through the existing settings structs/properties rather than scattering constants. Validate ranges and non-finite values where inputs affect gameplay or transforms.
- Prefer existing state-change delegates over UI polling. Initialize widgets from current replicated state as well as responding to subsequent changes.
- Do not edit `.uasset` or `.umap` files as text. Use supported Unreal editor tooling for asset changes. When editor access is unavailable, document the exact Blueprint/editor steps still required.
- Do not manually modify generated files or build products in `Binaries`, `Intermediate`, `DerivedDataCache` or `Saved`.

## Build and validation

- Use the engine associated with this project and UnrealBuildTool through the engine build scripts. Do not substitute a different installed engine to get a passing build.
- Example PowerShell build commands, after setting `$EngineRoot` to the verified engine directory and `$ProjectFile` to the absolute `IP1.uproject` path:

  ```powershell
  & "$EngineRoot\Engine\Build\BatchFiles\Build.bat" IP1Editor Win64 Development "-Project=$ProjectFile" -WaitMutex
  & "$EngineRoot\Engine\Build\BatchFiles\Build.bat" IP1Server Win64 Development "-Project=$ProjectFile" -WaitMutex
  ```

- Build the editor target for C++ changes when the environment permits. Also validate the server target when changes affect dedicated-server compatibility.
- Treat reflected header, layout and constructor changes as requiring a full rebuild/editor restart when appropriate; Live Coding alone is not sufficient evidence of compatibility.
- Run relevant existing automation tests. Weapon tests live under the `IP1.Weapons` namespace; inspect test declarations to select the appropriate subset.
- Add focused regression tests for meaningful logic changes when practical. Documentation-only changes do not require an engine build.
- For networking changes, validate with a dedicated server and at least two clients when available. Cover ownership, replication, latency and lifecycle transitions relevant to the change.
- C++ compilation does not validate Blueprint wiring or gameplay behavior. Identify required Blueprint compilation and in-editor checks separately.
- Review the final diff and run `git diff --check`. Report what was actually built/tested, what failed, and what remains unverified. Never claim multiplayer or editor testing that was not performed.

## Documentation and handoff

- Keep implementation notes and requested milestone documentation under `Wiki/IP1/`, following nearby files and the current prototype/phase/step structure.
- Preserve existing milestone numbering, including intentionally skipped steps. Do not mark a planned feature complete based only on a written plan.
- Do not modify Obsidian workspace state as part of documentation edits.
- Summarize the behavior changed, the affected files, validation results, and any required editor setup. Give concrete Blueprint node/property names when manual integration is needed.
