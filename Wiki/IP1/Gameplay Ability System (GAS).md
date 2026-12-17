# What is the Gameplay Ability System?

GAS is a production-oriented gameplay framework built into Unreal Engine that provides standardized solutions for gameplay actions, character attributes, gameplay states, multiplayer replication, client-side prediction, ability cancellation, cooldowns, and audiovisual feedback.

Despite the name, abilities don't need to be special powers like those found in an RPG or hero shooter. In our game, an ability could simply be a soldier reloading a rifle, bandaging a wound, or holding their breath.

GAS consists of six primary concepts:

| Component                      | Purpose                                         | Project Cobra example            |
| ------------------------------ | ----------------------------------------------- | -------------------------------- |
| Ability System Component (ASC) | Manages abilities, effects, attributes and tags | Each player has an ASC           |
| Gameplay Abilities             | Executes gameplay actions                       | Reloading, steady aim, bandaging |
| Gameplay Attributes            | Stores numerical gameplay values                | Health, suppression              |
| Gameplay Effects               | Modifies attributes and gameplay states         | Damage, bleeding, suppression    |
| Gameplay Tags                  | Identifies gameplay states and restrictions     | `State.Character.Downed`         |
| Gameplay Cues                  | Triggers cosmetic feedback                      | Breathing sounds, injury effects |
# Why GAS makes sense for Project Cobra

As our infantry gameplay becomes more sophisticated, we're going to encounter an increasing number of dependencies between different gameplay systems.

For example:

- A player cannot reload while sprinting.
- A player cannot steady their aim unless aiming down sights.
- A player cannot bandage themselves while firing.
- A player cannot sprint while downed.
- A player cannot use certain equipment unless assigned the appropriate role.
- A player experiencing suppression has increased weapon sway.
- A player holding their breath must eventually exhale and recover.

Without a centralized framework, we'll likely accumulate more and more conditional checks across our character, movement, weapon and health components.

GAS gives us a standardized way to manage many of these relationships through Gameplay Tags, ability requirements, blocking rules and cancellation policies.

This becomes particularly valuable as we introduce medics, engineers, officers, vehicles, equipment and other role-specific gameplay mechanics.

# Which systems should use GAS?

I would divide Project Cobra's gameplay architecture into three categories.

| Gameplay system              | Recommended architecture                | Priority |
| ---------------------------- | --------------------------------------- | -------- |
| Walking and running          | Existing C++ movement                   | Retain   |
| Sprinting                    | C++ movement with GAS state integration | Medium   |
| Crouching                    | Existing C++ movement                   | Retain   |
| Prone                        | Existing C++ movement                   | Retain   |
| Leaning                      | Existing C++ movement                   | Retain   |
| Weapon firing                | Existing C++ weapon system              | Retain   |
| Ballistics and hit detection | Existing server-authoritative C++       | Retain   |
| Ammunition management        | Existing C++ weapon system              | Retain   |
| Weapon cycling               | C++ with optional GAS integration       | Low      |
| Reloading                    | GAS ability calling weapon component    | High     |
| Aim Down Sights              | C++ with GAS state integration          | Medium   |
| Steady Aim                   | GAS ability                             | High     |
| Weapon recoil                | Existing C++ weapon system              | Retain   |
| Procedural weapon sway       | Existing C++ and Animation Blueprint    | Retain   |
| Health                       | GAS attributes                          | High     |
| Damage                       | GAS effects                             | High     |
| Downed state                 | GAS tags and existing C++ lifecycle     | High     |
| Bleeding                     | GAS effects                             | High     |
| Suppression                  | GAS attributes and effects              | High     |
| Bandaging                    | GAS ability                             | High     |
| Reviving                     | GAS ability                             | High     |
| Equipment usage              | GAS ability                             | High     |
| Role-specific actions        | GAS ability sets                        | High     |
| Weapon mounting              | Hybrid C++ and GAS                      | Medium   |
| Vaulting and mantling        | Hybrid C++ and GAS                      | Medium   |
| Squad management             | Existing C++ managers                   | Retain   |
| Deployment and respawning    | Existing C++ managers                   | Retain   |
| Territory control            | C++ objective systems                   | Retain   |
| Match framework              | Existing GameMode and GameState         | Retain   |
The fundamental architectural principle would be:

**GAS manages whether an action can happen, when it happens, how long it lasts and how it interacts with other actions. Our existing C++ components perform the underlying gameplay mechanics.**

# Proposed Project Cobra architecture

I would extend our existing architecture rather than replace it.

```
AIP1PlayerState
│
├── UIP1AbilitySystemComponent             [NEW]
│   ├── Gameplay Abilities
│   ├── Gameplay Effects
│   ├── Gameplay Tags
│   └── Gameplay Cues
│
├── UIP1HealthAttributeSet                 [NEW]
└── UIP1CombatAttributeSet                 [NEW]


AIP1Character
│
├── UIP1CharacterMovementComponent        [EXISTING]
├── UIP1WeaponComponent                   [EXISTING]
├── UIP1HealthComponent                   [EXISTING]
├── First Person Camera                   [EXISTING]
├── First Person Mesh                     [EXISTING]
└── Third Person Mesh                     [EXISTING]


AIP1GameState
│
├── UIP1SquadManager                      [EXISTING]
├── UIP1RoleManager                       [EXISTING]
└── UIP1SpawnManager                      [EXISTING]
```

## Ability System Component ownership

I would place the `UIP1AbilitySystemComponent` on `AIP1PlayerState`, rather than directly on `AIP1Character`.

This is also the architecture Epic uses in its Lyra multiplayer sample project. It allows player-specific ability state to be separated from the physical character that the player controls and supports character respawning and pawn switching. [Epic Games Developers](https://dev.epicgames.com/documentation/unreal-engine/abilities-in-lyra-in-unreal-engine?utm_source=chatgpt.com)

For Project Cobra:

|GAS concept|Assigned class|
|---|---|
|Owner Actor|`AIP1PlayerState`|
|Avatar Actor|`AIP1Character`|
|Ability System Component|`UIP1AbilitySystemComponent`|

This would work well with our existing team selection, role selection, deployment and respawn architecture.

It would also accommodate our recently introduced team-specific character Blueprints:

- `BP_IP1Character_Allies`
- `BP_IP1Character_Axis`

Both characters would access the Ability System Component belonging to their respective PlayerState.

We would need explicit lifecycle management to ensure that temporary infantry abilities, health state and gameplay effects do not unintentionally persist between deployments.

# Gameplay Abilities

Rather than creating abilities directly from Unreal's base `UGameplayAbility` class, I would create our own base class.

```
UIP1GameplayAbility : public UGameplayAbility
```

This would provide shared functionality for accessing our existing project components and player information.

A proposed ability hierarchy could look like this:

```
UIP1GameplayAbility
│
├── Infantry
│   ├── UIP1GameplayAbility_Sprint
│   ├── UIP1GameplayAbility_Vault
│   └── UIP1GameplayAbility_Mantle
│
├── Weapon
│   ├── UIP1GameplayAbility_Reload
│   ├── UIP1GameplayAbility_ADS
│   ├── UIP1GameplayAbility_SteadyAim
│   ├── UIP1GameplayAbility_EquipWeapon
│   └── UIP1GameplayAbility_MountWeapon
│
├── Medical
│   ├── UIP1GameplayAbility_Bandage
│   ├── UIP1GameplayAbility_Revive
│   └── UIP1GameplayAbility_Heal
│
├── Equipment
│   ├── UIP1GameplayAbility_UseBinoculars
│   ├── UIP1GameplayAbility_UseEquipment
│   └── UIP1GameplayAbility_PlaceEquipment
│
└── Leadership
    ├── UIP1GameplayAbility_PlaceMarker
    ├── UIP1GameplayAbility_PlaceOutpost
    └── UIP1GameplayAbility_IssueOrder
```

Not all of these would need to be implemented immediately. This is an example of how the framework could grow alongside the project.

## Gameplay Tags

Gameplay Tags are potentially one of the most valuable aspects of GAS for our particular game.

I would establish a centralized native Gameplay Tag hierarchy early in development.

```
Ability
├── Movement
│   ├── Sprint
│   ├── Vault
│   └── Mantle
├── Weapon
│   ├── Fire
│   ├── Reload
│   ├── ADS
│   ├── SteadyAim
│   └── Mount
├── Medical
│   ├── Bandage
│   └── Revive
└── Equipment
    └── Use

State
├── Character
│   ├── Alive
│   ├── Downed
│   └── Dead
├── Movement
│   ├── Walking
│   ├── Running
│   ├── Sprinting
│   ├── Crouching
│   └── Prone
├── Weapon
│   ├── Aiming
│   ├── Reloading
│   ├── Firing
│   ├── SteadyAim
│   ├── BreathRecovery
│   └── Mounted
└── Health
    ├── Bleeding
    ├── Bandaging
    ├── Reviving
    └── Suppressed

Cooldown
├── Weapon
│   └── SteadyAim
└── Equipment

GameplayCue
├── Character
│   ├── BreathIn
│   ├── BreathOut
│   └── BreathRecovery
├── Weapon
│   └── Reload
└── Health
    ├── Injury
    └── Suppression
```

Our existing enums such as `EIP1Pace`, `EIP1Stance`, `EIP1Lean`, `EIP1Team` and role enums would remain. Gameplay Tags would complement them, rather than unnecessarily replace them.

# Example: Steady Aim using GAS

The steady aim mechanic we've recently been developing is an excellent candidate for our first GAS implementation.

We already established that the player should be able to hold their breath for a maximum of 10 seconds, followed by exaggerated weapon sway and breathing recovery.

GAS could coordinate this entire gameplay lifecycle.

### Ability configuration

|Property|Proposed value|
|---|---|
|Ability class|`UIP1GameplayAbility_SteadyAim`|
|Ability tag|`Ability.Weapon.SteadyAim`|
|Required tag|`State.Weapon.Aiming`|
|Activation granted tag|`State.Weapon.SteadyAim`|
|Blocked tags|Downed, Dead, Reloading, Sprinting, BreathRecovery|
|Execution policy|Local Predicted|
|Instancing policy|Instanced Per Actor|
|Maximum duration|10 seconds|
|Recovery duration|3 seconds, configurable|
|Input|`IA_SteadyAim`|

### Ability lifecycle

```
Player enters ADS
        │
        ▼
Player presses Left Shift
        │
        ▼
Validate ability requirements
        │
        ▼
Activate Steady Aim ability
        │
        ├── Play inhale SFX
        ├── Grant SteadyAim state
        ├── Reduce procedural sway
        └── Begin 10-second timer
        │
        ▼
Input released / duration expires /
ability interrupted
        │
        ▼
End Steady Aim ability
        │
        ├── Remove SteadyAim state
        ├── Apply breath recovery effect
        ├── Play exhale SFX
        └── Increase procedural sway
        │
        ▼
Recovery effect expires
        │
        ▼
Return to normal ADS
```

The corresponding GAS assets might be:

|Asset|Purpose|
|---|---|
|`GA_SteadyAim`|Coordinates the ability lifecycle|
|`GE_SteadyAim`|Applies temporary gameplay modifiers if needed|
|`GE_BreathRecovery`|Applies recovery state and activation restriction|
|`GC_BreathIn`|Inhale sound|
|`GC_BreathOut`|Exhale sound|

Our existing weapon component would continue to handle procedural weapon sway, and `ABP_Character_FP` would continue to handle the visual animation.

GAS would coordinate the state and timing without taking ownership of the actual procedural animation calculations.

This also wouldn't require us to reintroduce the stamina system we previously removed from scope.

# Gameplay Attributes

I would initially introduce two Attribute Sets.

## UIP1HealthAttributeSet

|Attribute|Purpose|
|---|---|
|`Health`|Current player health|
|`MaxHealth`|Maximum player health|
|`IncomingDamage`|Temporary damage-processing attribute|

## UIP1CombatAttributeSet

|Attribute|Purpose|
|---|---|
|`Suppression`|Current suppression intensity|
|`MaxSuppression`|Maximum suppression intensity|
|`WeaponSwayMultiplier`|Gameplay modifier for weapon sway|
|`RecoilMultiplier`|Gameplay modifier for recoil|
|`ReloadSpeedMultiplier`|Gameplay modifier for reload duration|

These would be introduced as needed, rather than implementing attributes for hypothetical gameplay features.

I would avoid using GAS attributes for data that belongs exclusively to a particular weapon instance, such as magazine ammunition, chamber state and fire mode.

Similarly, I would retain `UIP1HealthComponent` as the interface responsible for coordinating health-related character behavior, UI notifications, downed state transitions and death.

Once health is migrated to GAS, however, the Health Attribute Set should become the single authoritative source of health values.

# Role-based gameplay abilities

This is an area where GAS could become particularly valuable as we expand the existing role system.

We already have nine infantry roles. GAS would allow us to define ability sets associated with each role.

|Role|Example role-specific abilities|
|---|---|
|Squad Leader|Place outpost, issue orders, place markers|
|Rifleman|Standard infantry and medical self-care abilities|
|Assault|Specialized equipment usage|
|Automatic Rifleman|Weapon mounting|
|Medic|Revive, heal other players|
|Support|Deploy supplies|
|Machine Gunner|Weapon mounting and deployment|
|Anti-Tank|Specialized equipment usage|
|Engineer|Construct fortifications, repair, deploy equipment|

I would introduce a data asset called:

```
UIP1AbilitySet
```

And potentially create the following assets:

```
AS_Infantry_Base
AS_Role_SquadLeader
AS_Role_Rifleman
AS_Role_Assault
AS_Role_AutomaticRifleman
AS_Role_Medic
AS_Role_Support
AS_Role_MachineGunner
AS_Role_AntiTank
AS_Role_Engineer
```

Weapons and equipment could also grant their own abilities.

This would allow our role manager to remain responsible for role availability and assignment, while GAS manages the actual capabilities granted to the player.

Lyra uses a similar approach, granting abilities through character configurations, equipment and ability sets.

# Can GAS handle 50v50 multiplayer?

**Yes, GAS is a viable architecture for a 100-player multiplayer game, but it does not automatically guarantee that level of performance.**

GAS is designed with multiplayer replication, server authority and client-side prediction in mind. Its Ability System Components avoid replicating their entire internal state to every connected client. [Epic Games Developers](https://dev.epicgames.com/documentation/en-us/unreal-engine/understanding-the-unreal-engine-gameplay-ability-system?utm_source=chatgpt.com)

For Project Cobra, I would start with the following configuration.

|Setting|Recommendation|
|---|---|
|ASC ownership|PlayerState|
|ASC replication mode|`Mixed`|
|Ability instancing|`InstancedPerActor` where appropriate|
|Ability execution|Local prediction for responsive player actions|
|Damage application|Server authoritative|
|Health modification|Server authoritative|
|Role ability assignment|Server authoritative|
|Gameplay Cues|Cosmetic feedback only|
|Continuous movement|Native Character Movement Component|
|Continuous animation|Local C++ and Animation Blueprint|
|Per-frame gameplay effects|Avoid|
|Ability ticking|Prefer event-driven logic|
|Weapon firing|Retain existing optimized C++ implementation|

Mixed replication mode is a sensible starting point for player-controlled characters. We would still need to measure the cost of replicated attributes, tags, effects and PlayerState updates.

### What I would avoid

I would not route every aspect of gameplay through GAS simply because we have introduced it.

For example, there is no need to create or update Gameplay Effects every frame to calculate procedural weapon sway, camera position, recoil interpolation or movement speed transitions.

GAS can tell the weapon component that a player is suppressed. The weapon component can then determine how that state affects its continuous visual behavior.

Maintaining this separation should help control CPU and network overhead.

Actual performance validation would take place during **Prototype 07 – Dedicated Server & Multiplayer Infrastructure**, with smaller multiplayer validation tests throughout Prototype 05.

# Proposed source directory structure

Following our existing C++ naming conventions, I would introduce an AbilitySystem directory.

```
Source/IP1/
│
├── AbilitySystem/
│   ├── IP1AbilitySystemComponent.h
│   ├── IP1AbilitySystemComponent.cpp
│   ├── IP1GameplayAbility.h
│   ├── IP1GameplayAbility.cpp
│   ├── IP1AbilitySet.h
│   ├── IP1AbilitySet.cpp
│   ├── IP1GameplayTags.h
│   ├── IP1GameplayTags.cpp
│   │
│   ├── Abilities/
│   │   ├── Infantry/
│   │   ├── Weapon/
│   │   ├── Medical/
│   │   ├── Equipment/
│   │   └── Leadership/
│   │
│   ├── Attributes/
│   │   ├── IP1HealthAttributeSet.h
│   │   ├── IP1HealthAttributeSet.cpp
│   │   ├── IP1CombatAttributeSet.h
│   │   └── IP1CombatAttributeSet.cpp
│   │
│   ├── Effects/
│   ├── Executions/
│   ├── Calculations/
│   ├── Tasks/
│   └── GameplayCues/
│
└── Existing project systems...
```

I would continue our C++-first development approach.

| C++ responsibilities         | Editor asset responsibilities   |
| ---------------------------- | ------------------------------- |
| Base ability classes         | Ability configurations          |
| Multiplayer authority        | Gameplay Effect durations       |
| Gameplay Tags                | Gameplay Cue assets             |
| Attribute Sets               | Audio references                |
| Damage calculations          | Animation references            |
| Component interfaces         | VFX references                  |
| Ability lifecycle            | Designer-adjustable parameters  |
| Ability granting and removal | Role and equipment ability sets |
# Proposed implementation roadmap

I would introduce GAS as an additional foundation within **Prototype 05 – Infantry Gameplay**, without changing our established prototype order.

### Prototype 05 – Gameplay Ability System Foundation

|Step|Name|Implementation|
|---|---|---|
|01|GAS Project Integration|Enable plugins and C++ module dependencies|
|02|Ability System Component|Implement `UIP1AbilitySystemComponent`|
|03|PlayerState and Character Integration|Establish owner/avatar initialization and respawn handling|
|04|Native Gameplay Tags|Establish the centralized tag hierarchy|
|05|Base Gameplay Ability|Implement `UIP1GameplayAbility`|
|06|Ability Input Framework|Integrate with Enhanced Input|
|07|Ability Sets|Implement data-driven ability granting and removal|
|08|Steady Aim Integration|Migrate steady aim as the first test ability|
|09|Health Attribute Set|Integrate GAS with the existing health component|
|10|Damage and Downed State Integration|Establish server-authoritative health effects|
|11|Weapon State Integration|Integrate ADS, reloading and gameplay restrictions|
|12|Role-Based Ability Integration|Connect abilities to the existing role manager|
|13|Gameplay Cues|Establish audio and VFX integration|
|14|Multiplayer Testing and Optimization|Validate prediction, replication, cancellation and respawning|

Each step could be broken down into Codex implementation instructions, similar to how we've approached the previous phases.

# Advantages and disadvantages

|Advantages|Disadvantages|
|---|---|
|Built-in client-side prediction|Significant learning curve|
|Standardized multiplayer gameplay actions|More architectural complexity|
|Centralized gameplay state management|Initial integration requires refactoring|
|Data-driven ability configuration|Additional assets to maintain|
|Ability blocking and cancellation|Debugging prediction can be difficult|
|Reusable gameplay mechanics|Respawn lifecycle requires careful management|
|Role-specific ability sets|Potential replication overhead|
|Standardized damage and status effects|Easy to overengineer simple mechanics|
|Easier expansion of gameplay systems|Does not solve hit registration or lag compensation automatically|
# Official resources

I would use Epic's Lyra project as an architectural reference, without importing its entire framework.

|Resource|Description|
|---|---|
|[Gameplay Ability System](https://dev.epicgames.com/documentation/unreal-engine/gameplay-ability-system-for-unreal-engine?utm_source=chatgpt.com)|General GAS documentation|
|[Understanding Gameplay Ability System](https://dev.epicgames.com/documentation/en-us/unreal-engine/understanding-the-unreal-engine-gameplay-ability-system?utm_source=chatgpt.com)|Framework architecture|
|[Gameplay Abilities](https://dev.epicgames.com/documentation/unreal-engine/using-gameplay-abilities-in-unreal-engine?utm_source=chatgpt.com)|Ability implementation|
|[Ability System Components and Attributes](https://dev.epicgames.com/documentation/en-us/unreal-engine/gameplay-ability-system-component-and-gameplay-attributes-in-unreal-engine?utm_source=chatgpt.com)|ASC and Attribute Sets|
|[Abilities in Lyra](https://dev.epicgames.com/documentation/unreal-engine/abilities-in-lyra-in-unreal-engine?utm_source=chatgpt.com)|Multiplayer architecture reference|
|[Lyra Interaction System](https://dev.epicgames.com/documentation/unreal-engine/lyra-sample-game-interaction-system-in-unreal-engine?utm_source=chatgpt.com)|Gameplay interactions|

# 14. My recommendation for Project Cobra

**I recommend adopting GAS now, but introducing it incrementally.**

Our current prototype is far enough along that we have established multiplayer, combat, movement, roles and deployment foundations, but early enough that migrating certain gameplay systems won't require rewriting a finished game.

I would specifically recommend:

- Retaining our existing movement, weapon, squad, role and deployment systems.
- Using GAS as the orchestration layer for infantry gameplay actions.
- Making steady aim our first fully implemented Gameplay Ability.
- Migrating health and damage after validating that first ability.
- Building future medical, suppression, equipment and role-specific gameplay around GAS.
- Preserving our existing prototype roadmap.

I would also consider GAS part of Project Cobra's long-term technical foundation rather than just another infantry gameplay feature.

The architecture, class names, recovery duration and implementation sequence above are proposals. I haven't inspected the latest IP1 source code in this discussion, so we should audit the existing implementation before starting any migration. Epic's linked documentation is currently labeled UE 5.9, so version-specific APIs should also be checked against our UE 5.8 source build.

Introducing GAS at this stage could save us considerable development time as Project Cobra grows into a more complex combined-arms multiplayer game, provided we maintain a clear separation between GAS and our existing gameplay components.