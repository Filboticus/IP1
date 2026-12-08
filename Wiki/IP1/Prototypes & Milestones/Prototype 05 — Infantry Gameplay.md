## Prototype Objectives

By the end of Prototype 05, we should have a functional, networked infantry combat experience that establishes the foundation for a 50v50 WWII tactical FPS.

The experience should emphasize:

- Grounded, deliberate infantry movement.
- Weight and physicality in weapon handling.
- Distinct weapon characteristics.
- Meaningful differences between infantry roles.
- Lethal and consequential combat.
- Squad interdependency.
- Immersive combat feedback.
- Responsive, server-authoritative multiplayer gameplay.

I would use _Hell Let Loose_, _Squad 44_, and _Red Orchestra 2_ as gameplay reference points without necessarily replicating their individual mechanics.

## **Development Phases**

| **Phase 1** | **[[Phase 01 - Infantry Movement & Stances]]**<br>Walking, sprinting, crouching, prone, leaning, stamina<br>and movement restrictions.                 |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------------------- |
| Phase 2     | Weapon Handling & Firing Mechanics<br>Weapon architecture, equipping, firing modes, weapon states <br>and firing validation.                |
| Phase 3     | **Aiming Down Sights**<br>Sight alignment, camera transitions, aiming movement modifiers <br>and weapon positioning.                        |
| Phase 4     | **Recoil & Weapon Sway**<br>Camera recoil, visual recoil, procedural sway, breathing<br>and stance modifiers.                               |
| Phase 5     | **Ammunition & Reloading**<br>Ammunition tracking, magazine management, reload states <br>and interruptions.                                |
| Phase 6     | **Role-Based Weapons & Loadouts**<br>Faction-specific weapons, role definitions, loadout data <br>and equipment assignment.                 |
| Phase 7     | **Equipment & Inventory**<br>Equipment slots, switching items, grenades, bandages, <br>ammunition supplies and utility equipment.           |
| Phase 8     | **Damage, Suppression & Medical Systems**<br>Hit locations, damage types, suppression, bleeding, bandaging, <br>downed states and reviving. |
| Phase 9     | **Infantry Animations**<br>Locomotion, stance transitions, weapon animations, <br>equipment animations and multiplayer presentation.        |
| Phase 10    | **Combat Audio & Visual Feedback**<br>Weapon sounds, impacts, muzzle effects, suppression feedback <br>and combat presentation.             |

## Gameplay Architecture

![[Pasted image 20261208122201.png]]


#### Proposed C++ classes

| Class                            | Responsibility                               | Status   |
| -------------------------------- | -------------------------------------------- | -------- |
| `AIP1Character`                  | Character coordination                       | Existing |
| `UIP1CharacterMovementComponent` | Movement, stances and movement modifiers     | New      |
| `UIP1WeaponComponent`            | Equipped weapon management                   | Extend   |
| `AIP1Weapon`                     | Individual weapon behavior and runtime state | Proposed |
| `UIP1WeaponDataAsset`            | Weapon configuration data                    | Proposed |
| `UIP1HealthComponent`            | Health, damage and life states               | Extend   |
| `UIP1InventoryComponent`         | Equipment and inventory                      | New      |
| `UIP1StaminaComponent`           | Stamina and physical exertion                | Proposed |
| `UIP1SuppressionComponent`       | Suppression state and effects                | Proposed |
| `UIP1LoadoutDataAsset`           | Role-specific loadout definitions            | Proposed |
| `UIP1AnimInstance`               | Infantry animation state                     | Proposed |

## **Prototype 05 — Definition of done**

By the completion of Prototype 05, we should be able to conduct an infantry multiplayer playtest with the following complete gameplay loop.

![[Pasted image 20261208124342.png]]

We do not need final production-quality animations, weapon models, audio, or effects at this stage. The priority is establishing robust gameplay systems that we can expand and polish throughout production.

Full-scale 100-player performance validation will remain part of Prototype 07.