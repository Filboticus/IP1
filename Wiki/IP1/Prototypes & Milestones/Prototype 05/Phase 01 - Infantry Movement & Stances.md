The first phase will establish the physical foundation of our infantry character.

Movement will influence nearly every subsequent gameplay system, including aiming, recoil, stamina, suppression, weapon handling, and animation.

## Movement Design

##### Infantry Stances

|               | Standing          | Crounching         | Prone             |
| ------------- | ----------------- | ------------------ | ----------------- |
| **Mobility**  | Maximum mobility  | Reduced mobility   | Minimum mobility  |
| **Exposure**  | Highest exposure  | Medium exposure    | Minimum exposure  |
| **Stability** | Minimum Stability | Improved Stability | Maximum Stability |
Each stance should eventually affect movement speed, capsule dimensions, camera height, weapon stability, animation, and player visibility.

##### Infantry Movement Tuning

| Action             | Speed cm/s | Speed m/s |
| ------------------ | ---------- | --------- |
| Walk               | 220 cm/ s  | 2.20 m/s  |
| Run / Default      | 380 cm/s   | 3.80 m/s  |
| Sprinit            | 550 cm/s   | 5.50 m/s  |
| Crouch             | 180 cm/s   | 1.80 m/s  |
| Prone              | 85 cm/s    | 0.85 m/s  |
| Aiming down sights | 150 cm/s   | 1.50 m/s  |
##### Movement Restrictions

Explicit rules for how movement interacts with other gameplay states. 

| Action                | Standing | Crouching | Prone | Sprinting |
| --------------------- | -------- | --------- | ----- | --------- |
| Move                  | Yes      | Yes       | Yes   | Yes       |
| Fire Weapon           | Yes      | Yes       | Yes   | No        |
| Aim Down Sights       | Yes      | Yes       | Yes   | No        |
| Reload                | Yes      | Yes       | Yes   | No        |
| Lean                  | Yes      | Yes       | No    | No        |
| Jump                  | Yes      | No        | No    | No        |
| Use Medical Equipment | Yes      | Yes       | Yes   | No        |

These are proposed initial design rules. For example, whether reloading should be interrupted by sprinting or prevent sprinting is something we can determine through gameplay testing.

## **Phase 01 — Implementation steps**

**01 - Create Infantry Movement Data Types**
Define stance enums, gait enums and movement configuration structures.

**02 - Create IP1CharacterMovementComponent**
Extend Unreal's UCharacterMovementComponent and integrate it with IP1Character.

**03 - Implement Walking and Running**
Establish base movement speeds, acceleration, deceleration and gait switching.

**04 - Implement Sprinting**
Press Left Shift once to request sprint and again to return to the previous walk or run pace. Movement restrictions still apply. While aiming down sights, hold Left Shift for steady aim.

**05 - Implement Crouching**
Press Left Ctrl once to crouch and again to stand. If overhead clearance is blocked, the character stands once there is room.

**06 - Implement Prone**
Custom stance transitions, capsule resizing, collision validation and movement restrictions.

**07 - Implement Stamina**
Stamina consumption, regeneration and exhaustion.

**08 - Implement Leaning**
Left and right leaning, camera positioning and collision restrictions.

The first-person view rolls toward the lean, with a stronger bank on the arms and weapon. Both rotations follow the smoothed, collision-limited lean and return to center with it. Tune `MaxLeanAngle` for the camera and `MaxLeanWeaponRoll` for the additional arms and weapon bank under Movement → Leaning on the character movement component.

**09 - Implement Movement State Restrictions**
Integrate movement with weapon states, health states and future equipment states.

**10 - Multiplayer Testing and Refinement**
Validate replication, prediction, simulated proxies and dedicated-server compatibility.

## **Networking considerations**

One important distinction between this prototype and our previous prototypes is the need for **client-side movement prediction**.

Our squad, role, and deployment systems can generally wait for the server to validate a request and replicate the result. Infantry movement cannot rely exclusively on that pattern without introducing noticeable input latency.

![[Pasted image 20261208124202.png]]

We should leverage Unreal's existing Character Movement Component networking architecture, including:

- `UCharacterMovementComponent`
    
- `FSavedMove_Character`
    
- `FNetworkPredictionData_Client_Character`
    
- Compressed movement flags
    
- Server movement correction
    
- Network smoothing
    

This is why I recommend creating our own `UIP1CharacterMovementComponent` early in the prototype rather than implementing all movement behavior directly inside `AIP1Character`.

For a game targeting 100 concurrent players, we should also avoid unnecessary per-frame RPCs and excessive replication of cosmetic gameplay state.
