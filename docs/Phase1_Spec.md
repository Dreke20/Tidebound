# Phase 1 spec — Sailing and broadsides

**Goal:** one greybox sloop (player) and one greybox target ship. Sailing and hand-aimed broadside combat must be fun for 10 minutes with no final art.

**Gate:** a friend plays for 10 minutes without explanation and wants to keep going.

**Out of scope:** walkable decks, characters, crew, boarding, multiplayer, survival, building, UI beyond the minimal HUD, final art.

---

## 1. Architecture

| Class | Type | Responsibility |
|---|---|---|
| `ATBShip` | `APawn` | Root actor of a ship. Hull mesh (root), all ship components, input binding. Blueprint child per class: `BP_Ship_Sloop`, `BP_Ship_Target`. |
| `UTBShipMovementComponent` | `UPawnMovementComponent` (or `UActorComponent` + manual transform) | Wave sampling, height/pitch/roll, speed, keel, turning. Kinematic: sets the actor transform each tick; **no physics simulation**. |
| `UTBSailComponent` | `UActorComponent` | Sail level (0 / 0.5 / 1), sail area, efficiency curve vs wind angle. Outputs drive force. |
| `UTBRudderComponent` | `UActorComponent` | Rudder input −1..1, smoothed; turn rate scaled by a speed curve. |
| `ATBWindManager` | `AActor` placed in level (or `UWorldSubsystem`) | Global wind direction + strength, slow drift, gusts. Query: `GetWindAt(Location)` → direction (unit vector, where wind blows *to*), strength 0..1. |
| `UTBBroadsideComponent` | `USceneComponent`, one per side (`PortBroadside`, `StarboardBroadside`) | Gun ports (child scene components), elevation, reload timer, staggered fire, arc prediction. |
| `ATBCannonball` | `AActor` + `USphereComponent` + `UProjectileMovementComponent` | Ballistic shot; on hit, notifies the target's hull component. |
| `UTBHullComponent` | `UActorComponent` | Hull HP, leaks, flooding, list, sinking, repair. |
| `UTBShipData` | `UPrimaryDataAsset` | All per-class tuning (see §6). `DA_Ship_Sloop`, `DA_Ship_Target`. |
| `ATBShipPlayerController` | `APlayerController` | Enhanced Input → component commands. Aim mode camera switching. |
| `ATBGameMode` | `AGameModeBase` | Spawns the player sloop; default pawn/controller classes. |
| `UTBShipHUDWidget` | `UUserWidget` (C++ base, `WBP_ShipHUD` child) | Wind arrow, sail level, reload bars, hull/flooding bars. |

**Command methods** (public, `BlueprintCallable`, authority-only writes):
`UTBSailComponent::SetSailLevel(float)`, `UTBSailComponent::StepSail(int Dir)`,
`UTBRudderComponent::SetRudder(float)`,
`UTBBroadsideComponent::SetElevation(float)`, `UTBBroadsideComponent::Fire()`,
`UTBHullComponent::RepairWorstLeak()`.

---

## 2. Ship movement (`UTBShipMovementComponent`)

Order each tick: **sample waves → settle hull → apply sail + rudder → integrate**.

### 2.1 Wave sampling
- Sample points: array of local-space offsets (default 4: bow, stern, port, starboard; editable).
- For each point, query the water surface height at its world XY.
  - Use the Water plugin's surface query on the water body component. **Look up the exact API in this engine version's source** (search the Water plugin for the surface/wave info query). Do not guess.
  - If no water body is found, use Z = 0 (flat-water fallback). Expose `bUseFlatWater` for testing.
- TargetZ = mean(sample heights) + `DraftOffset` (negative = sits lower).
- TargetPitch = atan2(BowZ − SternZ, BowStern distance). TargetRoll = atan2(StarboardZ − PortZ, beam distance).
- Interpolate actual Z/pitch/roll toward targets with `FMath::FInterpTo` (`HeightInterpSpeed` ≈ 3, `TiltInterpSpeed` ≈ 2.5).

### 2.2 Wind and sails
- WindAngle = angle in degrees (0–180) between the ship's forward vector and the direction the wind is **coming from**. 0° = heading straight into the wind.
- DriveForce = SailLevel × SailArea × WindStrength × Efficiency(WindAngle).
- Efficiency = `UCurveFloat*` asset (`C_SailEfficiency_ForeAft` for the sloop). Starting keys:

| WindAngle | Efficiency |
|---|---|
| 0 | 0 |
| 40 | 0 |
| 50 | 0.4 |
| 100 | 1.0 |
| 150 | 0.75 |
| 180 | 0.7 |

- Square-rigged ships later get `C_SailEfficiency_Square` (weaker upwind, stronger downwind). Create the asset now with keys 0→0, 60→0, 70→0.3, 110→0.9, 160→1.0, 180→1.0.
- SailLevel changes smoothly over `SailChangeTime` (≈ 1.5 s), not instantly.

### 2.3 Speed, drag, keel
- ForwardSpeed += (DriveForce − Drag × ForwardSpeed²) / Mass × DeltaTime. Clamp ≥ 0 (no reversing under sail).
- Keep a separate SidewaysSpeed: each tick multiply by `(1 − KeelGrip × DeltaTime)` so 90–95% of lateral velocity bleeds off quickly (ships carve, not slide). Add a small leeway push from wind proportional to SailLevel × WindStrength × sin(WindAngle).
- Move the actor by (Forward × ForwardSpeed + Right × SidewaysSpeed) × DeltaTime, then apply Z from §2.1.

### 2.4 Rudder and heel
- YawRate = RudderInput × MaxTurnRate × TurnBySpeed(ForwardSpeed / MaxSpeed) (curve: 0→0.1, 0.5→1.0, 1.0→0.8).
- Heel: add roll = −RudderInput × HeelPerTurn × (ForwardSpeed / MaxSpeed), on top of wave roll.
- RudderInput is smoothed toward the player's input at `RudderSpeed`.

### 2.5 Collisions
- Each tick, sweep the hull collision from old to new position (`SweepSingleByChannel` or `MoveComponent` with sweep).
- On blocking hit: stop forward motion along the normal, push back slightly, and fire `OnShipCollision(Hit, ImpactSpeed)` for later ramming damage.

---

## 3. Wind manager (`ATBWindManager`)

- `BaseDirectionDeg`, `BaseStrength` (0..1).
- Direction drifts by up to ±`DriftRangeDeg` (≈ 40°) over `DriftPeriod` (≈ 180 s) using smooth noise.
- Gusts: strength × (1 + GustAmount × noise), GustAmount ≈ 0.15, period ≈ 8 s.
- `GetWindAt(FVector)` returns the same value everywhere for now (signature allows regional wind later).
- Debug: `tb.ShowWind 1` console variable draws a wind arrow above the player ship.

---

## 4. Broadsides (`UTBBroadsideComponent`)

- Gun ports = child `USceneComponent`s placed along each side in `BP_Ship_Sloop` (4 per side on the sloop), forward vector pointing out from the hull.
- **Aim mode** (hold right mouse / left trigger): camera swings to the side the player is looking toward (decide side by the camera's yaw relative to the ship). Mouse Y / right stick Y adjusts elevation within [`MinElevation` −5°, `MaxElevation` +15°].
- **Arc preview** while aiming: `UGameplayStatics::PredictProjectilePath` from the middle gun port using the shot's start velocity; draw with a spline mesh or a few small markers. Include the ship's current roll in the elevation, so firing on the up-roll visibly reaches farther.
- **Fire** (left mouse / right trigger, only in aim mode, only if that side is loaded): guns fire in sequence, `FireStagger` ≈ 0.12 s apart, each with random spread (`SpreadDeg` ≈ 1.5). Then the side reloads for `ReloadTime` (sloop ≈ 8 s). Each side has its own reload.
- Shot start velocity = gun forward × `MuzzleSpeed` + ship velocity.
- Events: `OnSideFired`, `OnSideReloaded` (for HUD and sound).

## 5. Cannonball and hull damage

### 5.1 `ATBCannonball`
- Sphere collision (radius ≈ 10 cm), `UProjectileMovementComponent` with gravity, no bounce. Lifespan 10 s.
- On hit with an actor that has `UTBHullComponent`: call `ApplyHit(HitLocation, HitNormal, Damage)`. Ignore the firing ship.
- On hit with water (below Z of water surface) → spawn splash, destroy.

### 5.2 `UTBHullComponent`
- `MaxHullHP`, `HullHP`.
- `ApplyHit`: subtract damage from HullHP. If the hit is within `LeakHeight` (≈ 1 m) of the waterline or below, add a leak at that local position with `LeakRate` (water/s).
- Flooding (0..1) increases by sum of leak rates / `FloodCapacity` per second.
- Effects of flooding (read by the movement component):
  - extra draft (ship sits lower) = Flooding × `MaxFloodSink`,
  - speed multiplier = 1 − Flooding × 0.6,
  - list: roll toward the side with more leaks, up to `MaxListDeg` (≈ 12°) × Flooding.
- **Sinking** when Flooding ≥ 1 or HullHP ≤ 0: disable control, play a 20–30 s sink (pitch toward the more-flooded end, roll, sink below the surface), then destroy or respawn (target ship respawns after 10 s).
- `RepairWorstLeak()`: removes the largest leak over `RepairTime` (≈ 4 s). Bound to R in Phase 1.

### 5.3 Target ship
- `BP_Ship_Target`: same components, larger greybox hull, `DA_Ship_Target`.
- Simple AI controller: circles a point at a set radius with half sail; optional "fire back" toggle (fires when the player is within its broadside arc and range).

---

## 6. Tuning data (`UTBShipData`)

All in a data asset per ship class:
`Mass, SailArea, MaxSpeed, Drag, KeelGrip, MaxTurnRate, TurnBySpeedCurve, RudderSpeed, HeelPerTurn, SailEfficiencyCurve, SailChangeTime, DraftOffset, SamplePoints, HeightInterpSpeed, TiltInterpSpeed, GunsPerSide, MuzzleSpeed, ReloadTime, FireStagger, SpreadDeg, MinElevation, MaxElevation, CannonDamage, MaxHullHP, LeakHeight, LeakRate, FloodCapacity, MaxFloodSink, MaxListDeg, RepairTime`.

Starting values are placeholders; Rod tunes them in the editor. Pick values that give the sloop a top speed of roughly 10–12 m/s on a beam reach and a full 180° turn in about 12–15 s at mid speed.

---

## 7. Camera and feel

- **Chase camera:** spring arm behind/above (arm length ≈ 18 m for the sloop), camera lag on. Arm length +20% and FOV +5° at top speed.
- **Steady horizon:** the camera does not inherit the ship's roll (and only ~30% of pitch).
- **Aim camera:** blend (≈ 0.4 s) to a low over-the-rail view on the aimed side.
- **Effects (Niagara):** bow wave and wake scaled by speed; spray on large pitch changes; muzzle smoke and flash; wood splinters on hit; water splash on miss.
- **Sail visual:** scale or morph the sail mesh by SailLevel × Efficiency, so it visibly fills or luffs.
- **Sound (placeholder assets fine):** hull creaks, wind loop scaled by speed, sail flap when Efficiency < 0.1 with sails up, cannon boom, hit crunch, splash.
- **Hit feel:** short camera shake when hit and when firing.

## 8. Input (Enhanced Input, `IMC_Ship`)

| Action | Keyboard/Mouse | Gamepad |
|---|---|---|
| `IA_Rudder` | A / D | Left stick X |
| `IA_SailUp` / `IA_SailDown` | W / S | Right / left bumper |
| `IA_Aim` (hold) | Right mouse | Left trigger |
| `IA_AimElevation` | Mouse Y | Right stick Y |
| `IA_Fire` | Left mouse | Right trigger |
| `IA_Look` | Mouse XY | Right stick |
| `IA_Repair` | R | Y / Triangle |

## 9. HUD (`WBP_ShipHUD`)

Wind arrow relative to the ship + efficiency hint (red in irons, green on a reach) · sail level (0 / ½ / full) · port and starboard reload bars · hull HP bar · flooding bar.

---

## 10. Task list (do in order; one commit per task)

- [ ] T1 Create module folders, `ATBGameMode`, `ATBShipPlayerController`, empty `ATBShip`; set as defaults. Build.
- [ ] T2 Test level `L_SailTest`: Water plugin ocean (or flat plane if `bUseFlatWater`), golden-hour sky, a few greybox rocks for scale, `ATBWindManager` placed.
- [ ] T3 `UTBShipData` + `DA_Ship_Sloop`, greybox `BP_Ship_Sloop` (box hull ≈ 12 m long, mast cylinder, sail plane).
- [ ] T4 `UTBShipMovementComponent` on flat water: speed, drag, keel, collisions sweep.
- [ ] T5 `ATBWindManager` + `UTBSailComponent` + efficiency curve assets.
- [ ] T6 `UTBRudderComponent`, heel.
- [ ] T7 Enhanced Input: rudder, sail up/down, look. Chase camera with steady horizon.
- [ ] T8 Minimal HUD: wind arrow, sail level.
- [ ] **CHECKPOINT 1 — stop. Rod playtests flat-water sailing.** Tacking, reaching and running must feel different.
- [ ] T9 Wave sampling (look up the Water plugin query first), height/pitch/roll interpolation; enable waves.
- [ ] T10 Wake, bow wave, spray, sail fill visual, wind and creak sounds.
- [ ] **CHECKPOINT 2 — stop. Is 5 minutes of sailing alone enjoyable?**
- [ ] T11 `UTBBroadsideComponent`, gun ports on the sloop, aim mode + camera, elevation.
- [ ] T12 Arc preview, staggered fire, reload, `ATBCannonball`, muzzle effects.
- [ ] T13 `UTBHullComponent`: HP, leaks, flooding effects on movement, list, sinking, repair.
- [ ] T14 `BP_Ship_Target` + circling AI (+ optional fire-back).
- [ ] T15 Hit feedback (splinters, splash, shake, sounds); HUD reload/hull/flooding bars.
- [ ] T16 Move any remaining magic numbers into `UTBShipData`. Add console commands: `tb.ShowWind`, `tb.ShowSamples` (draw wave sample points), `tb.SpawnTarget`.
- [ ] **GATE — stop. Rod and a friend play for 10 minutes.**

## 11. Risks

| Risk | Check | Fallback |
|---|---|---|
| Water surface query slow/unavailable from C++ | Profile 4 samples × 20 ships in T9 | Compute waves from the same Gerstner/sine settings in C++ |
| Ship visibly out of sync with rendered waves | Watch the bow at high waves | More sample points; lower wave height |
| Kinematic ships clip through rocks/ships | Sail into them in T4 | Sweep + push-back impulse (already in §2.5) |
| Sailing not fun yet | Checkpoint 1 | Tune curves and numbers before adding features |
| Scope creep into Phase 2 | — | Note ideas in `docs/Phase2_Ideas.md`, don't build them |
