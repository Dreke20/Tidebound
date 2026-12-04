# Phase 2 spec: Walkable decks and boarding

**Goal:** the player is a character who walks the deck of their sloop while it sails. They take the helm to sail and fight, leave it to walk around, can fall overboard and climb back, and can grapple an enemy ship, cross over and take its helm. Greybox only.

**Gate:** Rod and a friend each play for 10 minutes. They must:
- walk a moving, rolling, turning deck without jitter, sliding or falling through;
- sail and fight from the helm as in Phase 1;
- grapple the target ship, cross over, and sail it away.

It must feel solid enough to build Wreckfall on.

**Out of scope:** crew and NPCs, melee and hand weapons, enemy boarders or defenders, below-decks interiors, character animation beyond greybox, underwater swimming, survival, multiplayer, final art. Note ideas in `docs/Phase2_Ideas.md` and don't build them.

**Unchanged from Phase 1:** ships stay kinematic. Sailing, broadsides, hull damage and the Phase 1 HUD work as they do now, used from the helm.

---

## 1. Key design decisions

1. **Characters ride ships with the engine's moving-base support.** `UCharacterMovementComponent` already follows the component a character stands on ("movement base"). In UE 5.8, `UpdateBasedMovement` moves the character with the base's full transform, including roll and pitch. It keeps the character upright (pitch and roll zeroed, yaw follows the base), and it pipes the yaw change into the control rotation so the camera turns with the ship. The character's tick is made to depend on the base's tick, so it runs after the ship moves.
   - Verified in the engine source: `CharacterMovementComponent.cpp` `UpdateBasedMovement`, and `MovementBaseUtility` in `Character.h`.
   - Ship decks are movable components under the hull root, so they count as dynamic bases.
   - `APawn::CanBeBaseForCharacter` defers to the root's `CanCharacterStepUpOn`. `ATBShip` overrides it to return true explicitly.
2. **The helm swaps possession.** The player controller possesses `ATBCharacter` on foot. Taking the helm possesses the ship instead, so Phase 1's input, cameras, aim mode and HUD work unchanged. The character stays standing at the wheel, still based on the deck, with movement disabled. Leaving the helm possesses the character again. An AI-controlled ship's controller yields when a player takes its helm.
3. **A ship's sweep ignores the characters aboard.** The hull's own movement sweep would hit capsules standing on the deck and stop the ship. While a character is based on a ship, the hull calls `IgnoreActorWhenMoving(Character, true)`. This is one-way: the character still collides with the deck. The ignore is removed when the character leaves.
4. **Swimming is ours.** The UE 5.8 Water plugin has no character swimming: no water `APhysicsVolume`, and nothing in the plugin uses `MOVE_Swimming`. Overboard characters use a custom movement mode that holds them at the wave surface from `TBWater::SampleHeight`.
5. **Lashed ships move as one.** After a grapple pulls two ships together, the lashed ship's movement component stops integrating. It sets its transform from the leading ship's transform plus a fixed relative offset each tick. The leader is the ship whose helm is crewed by a player, or else the one that threw the grapple.

---

## 2. Architecture (new and changed classes)

| Class | Type | Responsibility |
|---|---|---|
| `ATBCharacter` | `ACharacter` | The player on foot. First- and third-person cameras, on-foot input, interaction tracing. Greybox mesh (capsule body + head). |
| `UTBCharacterMovementComponent` | `UCharacterMovementComponent` | Based-movement settings for ships, custom swim mode (`ETBCustomMove::Swim`), overboard detection. |
| `UTBInteractableComponent` | `USceneComponent` (abstract) | Something the player can use. `CanInteract(Character)`, `Interact(Character)`, `GetPrompt()`, `InteractRange`. |
| `UTBHelmComponent` | `UTBInteractableComponent` | The wheel. Take or leave the helm; the stand point for the character. |
| `UTBClimbPointComponent` | `UTBInteractableComponent` + box | Boarding net on the hull side: climb from the water to a deck point. |
| `UTBGrappleComponent` | `UTBInteractableComponent` on the rail | Throw grapples at a nearby ship, pull together, lash, cut free. |
| `UTBShipLashComponent` | `UActorComponent` on `ATBShip` | Lashing state: leader or follower, relative offset, pull-in blend. Drives the follower's movement. |
| `ATBShip` (changed) | `APawn` | `CanBeBaseForCharacter` → true. Tracks characters aboard (based on any of its components). Helmsman get/set. |
| `UTBShipMovementComponent` (changed) | | Rudder recentres when nobody holds the helm. Follower mode for lashing. Ignores aboard characters in sweeps. |
| `ATBShipAIController` (changed) | | Yields when a player takes the helm or the ship is lashed: sails furled, rudder centred ("struck"). |
| `ATBShipPlayerController` (changed) | | Swaps input mapping contexts on possession (`IMC_OnFoot` / `IMC_Ship`). Leave-helm action. |
| `ATBGameMode` (changed) | | Spawns the character standing on the sloop's deck at the helm, then takes the helm. The player starts sailing, as in Phase 1. |
| `UTBOnFootHUDWidget` | `UUserWidget` (`WBP_OnFootHUD`) | Crosshair dot, interaction prompt, compact hull/flood/reload strip of the ship you're aboard. |
| `UTBCharacterData` | `UPrimaryDataAsset` (`DA_Character_Player`) | All on-foot tuning (see §8). |

Commands (authority writes, same rule as Phase 1): `UTBHelmComponent::TakeHelm(Character)`, `LeaveHelm()`, `UTBGrappleComponent::ThrowGrapple(TargetShip)`, `CutLines()`, `UTBClimbPointComponent::Climb(Character)`.

---

## 3. Walkable decks (greybox)

- **`BP_Ship_Sloop`:**
  - Deck collision on top of the hull (a simple box/convex child mesh, `BlockAll`, walkable).
  - Rails about 1 m high along both sides, with a 2 m gangway gap on each side, forward of the mast (hull-local X 230; moved from X -100 after T8 because the sail and boom hung over the old gap and blocked the view across).
  - Mast and boom collision.
  - Helm (a wheel placeholder: cylinder + post) near the stern on the centreline.
  - A boarding net (climb point) on each side under the gangway gap.
  - A grapple point on each rail at the gangway.
- **`BP_Ship_Target`:** the same, plus a raised quarterdeck with stairs, to test steps and slopes while rolling.
- Deck materials are greybox: planks colour on the deck, darker rails.
- **Freeboard (changed at T2, Rod 2026-12-04):** the Phase 1 hull's deck sat only 1 m above the waterline and the sea washed over it. The greybox hull now has its deck 1.8 m up (keel unchanged), and the boom sits 2.1 m above the deck.
- **Sea hidden inside hulls:** the ocean uses `M_TBWater` (a copy of the Water plugin material) and drops water pixels that fall inside a hull. `UTBHullWaterMaskSubsystem` writes the 4 hulls nearest the camera into `MPC_TBHullMask` each frame; the shape is `UTBShipData::WaterMask`. A sinking ship is left out, so the sea floods its deck. Waves higher than the rail top (`WaterMask.TopZ`) still show.
- **Sizes:** the sloop deck is about 12 × 3.6 m and stays that size (§13.4). Keep walkways at least 1.2 m clear on both sides of the mast and around the helm; the default capsule has a radius of 35 cm. Widen the beam only if that can't be done.

---

## 4. Character on a moving ship

### 4.1 Movement settings (`UTBCharacterMovementComponent`)
- Walk about 4 m/s, sprint about 6.5 m/s, jump about 4.2 m/s up. `WalkableFloorAngle` 44° handles deck tilt: roll is now ±6° and pitch ±10°.
- `bStayBasedInAir = true`, `StayBasedInAirHeight` ≈ 300 cm, so a hop on deck stays relative to the ship instead of the ship sailing out from under you.
- `bImpartBaseVelocityX/Y/Z` and `bImpartBaseAngularVelocity` on, so jumping off a moving ship carries its velocity. The ship movement component already calls `UpdateComponentVelocity()`.
- `bIgnoreBaseRotation = false`, so the character and camera yaw with the ship.

### 4.2 Aboard tracking
- When the character's movement base belongs to an `ATBShip`, that ship is the character's *current ship*. It is also its *home ship* if the player last held that ship's helm. The ship adds the character to its aboard list and makes its hull ignore the character in sweeps (§1.3).
- On leaving the base for longer than `LeaveShipGraceTime` (≈ 0.5 s, so jumps don't flicker), it is removed.

### 4.3 Cameras
- **First person** (default): camera at eye height, no body mesh visible.
- **Third person:** spring arm ≈ 3.5 m with lag, collision test on.
- `IA_ToggleView` switches between them, blending over ≈ 0.25 s.
- The horizon stays steady because the character never rolls with the deck: only its position follows the deck's roll.

---

## 5. Interaction and the helm

- **Interaction focus (changed at T4):** each tick, the usable `UTBInteractableComponent` nearest the view ray, within `InteractRange` (≈ 2.5 m) of the eyes and inside its own `FocusRadius`, becomes the *focus*, if a Visibility trace to it isn't blocked by another actor. This replaces a plain line trace so things without collision (nets, grapple posts) can be used. The HUD shows its prompt (e.g. "E  Take the helm"). `IA_Interact` calls `Interact`. `tb.ShowInteract 1` draws the candidates.
- **Take the helm:**
  - Moves the character to the helm stand point (on deck, facing forward), disables its movement and attaches it to the hull while it holds the wheel (T5).
  - Possesses the ship.
  - Blends the view to the ship's chase camera over ≈ 0.5 s (`SetViewTargetWithBlend`).
  - Swaps to `IMC_Ship`.
  - If an AI controller held the ship, it unpossesses; its target ship stays unpossessed by AI until respawn.
- **Leave the helm:** `IA_Interact` (E) at the helm possesses the character again, swaps to `IMC_OnFoot` and blends back to the character camera. Sail level and rudder stay as set.
- **Unmanned ship:**
  - Sails stay where they were.
  - The rudder recentres at `RudderSpeed`.
  - Broadsides can't fire: aiming and firing need a helmsman.
  - The ship keeps sailing, so walking away from the helm under full sail is a real choice.
- Repair stays a helm command (R) as in Phase 1. Repairing on foot at the leak is a Phase 2 idea for later.

---

## 6. Overboard

- **Entering the water:** the character falls into the water when its feet go below `TBWater::SampleHeight` + `EnterWaterDepth` (≈ −50 cm) while not based on a ship. It then enters the custom swim mode.
- **Swim mode:**
  - Z follows the wave surface minus `SwimDepth` (≈ 120 cm, head above water), smoothed.
  - Horizontal speed `SwimSpeed` ≈ 2.5 m/s, with no sprint and no jump.
  - Camera stays first or third person.
  - A splash plays on entry, reusing `NS_Splash` and `S_Splash`.
- **Climbing out:** a `UTBClimbPointComponent` on the hull side shows "E  Climb aboard" in range. Climbing moves the character to the deck point over `ClimbTime` (≈ 1.2 s, a simple lerp, no animation), then back to walking, based on the deck.
- **Stranded:** if the character is in the water more than `StrandedDistance` (≈ 60 m) from every ship for `StrandedTime` (≈ 20 s), it respawns on the home ship's deck. This is a safety net until survival systems exist.
- **Ship sinks under you:** when the hull's collision is disabled at the end of a sink, characters aboard fall into the water. A helmsman on a sinking ship is put back on foot when the sink starts.

---

## 7. Grappling and boarding

### 7.1 Throwing
- A grapple point on the rail shows "E  Throw grapples" when another ship's hull is within these limits:
  - `GrappleRange` (≈ 20 m, hull to hull, beam side facing);
  - relative speed below `GrappleMaxRelativeSpeed` (≈ 4 m/s);
  - relative heading within `GrappleMaxHeadingDeg` (≈ 35°) of parallel or anti-parallel.
- **Throwing:**
  - Draws grapple lines (greybox cables between rails).
  - Starts the pull: over `PullTime` (≈ 6 s), the lashed ship eases from its current pose to the lashed pose. The lashed pose is alongside, parallel, with the rails `BoardingGap` (≈ 1.5 m) apart and centred on the gangways.
  - AI ships strike when grappled: sails furled, rudder centred.

### 7.2 Lashed
- **Leader and follower:**
  - The follower's movement component stops integrating and sets its transform to the leader's transform times the stored relative offset.
  - Its wave sampling still adds a small relative bob (`LashedBobScale` ≈ 0.3), so the pair doesn't look welded. (Changed at T8: the follower holds XY and yaw in the leader's *heading* frame and floats on its own: own pitch and roll, and a height that follows a wave height 30% its own and 70% the leader's. Holding it in the leader's full frame levered it up and down by up to a metre when the leader heeled.)
  - The leader is the ship with a player helmsman, or else the grappling ship.
  - Lashed ships' sweeps ignore each other.
  - Decided at T10: the follower is swept too. If it fouls a rock or a third ship, the lines part and it is free again (holding it back would let the leader drag it through; snapping it into place would teleport it past the obstacle).
- **Crossing:** walk through both gangway gaps and step or jump the 1.5 m gap. Decided at T8: no plank (§13.5).
- **Cutting free:** "E  Cut lines" at either grapple point, or automatically when either ship starts sinking or the lines are stretched past `GrappleBreakDistance` (≈ 30 m). A cut can happen during the pull, before the ships reach the lashed pose.

### 7.3 Taking a ship
- Taking the helm of a struck enemy ship works like your own (§5). Its AI controller is removed. That ship becomes your home ship until you take another helm.
  - Done at T9: an AI that has struck (been grappled) is destroyed when a player takes its helm, so a respawn doesn't hand the ship back. An AI that hasn't struck still only steps aside, as in §5.
  - Taking the helm while still lashed makes the taken ship the leader: you can sail off with your old ship in tow, or cut the lines first.
- No capture rules, ownership or crew. Phase 2 only proves you can board and sail it. Ownership, prize crews and contested boarding are later-phase ideas.

---

## 8. Tuning data

`UTBCharacterData` (`DA_Character_Player`):
`WalkSpeed, SprintSpeed, JumpZVelocity, AirControl, StayBasedInAirHeight, LeaveShipGraceTime, EyeHeight, ThirdPersonArmLength, ViewBlendTime, InteractRange, EnterWaterDepth, SwimDepth, SwimSpeed, SwimHeightInterpSpeed, ClimbTime, StrandedDistance, StrandedTime, HelmViewBlendTime`, plus `SwimFriction, SwimBraking, ClimbOverHeight, ClimbUpShare` (T10). `UTBShipData` also gains `DisplayName` for the HUD (T10).

Added to `UTBShipData` (boarding is per ship class):
`GrappleRange, GrappleMaxRelativeSpeed, GrappleMaxHeadingDeg, PullTime, BoardingGap, GrappleBreakDistance, LashedBobScale, UnmannedRudderReturnSpeed`, plus the hull geometry the lashed pose needs: `GangwayX` (hull-local gangway centre, 230 on both ships) and `RailHalfBeam` (hull-local half-beam outside the rails), both scaled by the ship actor's scale (added at T7).

The same rule as Phase 1 applies: every tuning number is a UPROPERTY or lives in a data asset.

---

## 9. Input

New `IMC_OnFoot` (active while possessing the character):

| Action | Keyboard/Mouse | Gamepad |
|---|---|---|
| `IA_Move` | W A S D | Left stick |
| `IA_Look` (existing) | Mouse XY | Right stick |
| `IA_Jump` | Space | A / Cross |
| `IA_Sprint` (hold) | Left Shift | Left stick click |
| `IA_Interact` | E | X / Square |
| `IA_ToggleView` | V | Right stick click |

`IMC_Ship` gains `IA_Interact` (E / X) = leave the helm. Gamepad X is free in `IMC_Ship`. Everything else in `IMC_Ship` is unchanged.

## 10. HUD

- **At the helm:** the Phase 1 ship HUD, unchanged.
- **On foot (`WBP_OnFootHUD`):**
  - a crosshair dot;
  - the interaction prompt;
  - a compact strip showing hull, flood and reload for your current ship (or your home ship when in the water);
  - "Lashed to …" when your ship is lashed ("Hauling alongside: … n%" during the pull). Added at T10: the helm HUD shows the same line.

---

## 11. Task list (do in order; one commit per task)

- [x] T1 `ATBCharacter` + `UTBCharacterMovementComponent` + `UTBCharacterData`. On-foot input (`IMC_OnFoot`). First and third person cameras. Test on a static greybox pier in `L_SailTest`.
- [x] T2 Greybox walkable decks on `BP_Ship_Sloop` and `BP_Ship_Target`: deck collision, rails, gangway gaps, helm placeholder, boarding nets, grapple points, quarterdeck + stairs on the target.
- [x] T3 Riding ships: based-movement settings, `CanBeBaseForCharacter`, aboard tracking, hull ignores aboard characters, jumping on deck. Debug `tb.ShowBase` (draws the character's movement base and current ship). Test with the character placed on the deck of a sailing ship (`tb.SpawnTarget` + spawn the character aboard).
- [x] **CHECKPOINT 1: Rod walks around a moving, rolling, turning deck.** (passed 2026-12-04) It must feel solid. If it jitters or slides, fix it here before building on it (see §12 fallback).
- [x] T4 Interaction system: `UTBInteractableComponent`, focus trace, prompt in `WBP_OnFootHUD`, `tb.ShowInteract`.
- [x] T5 Helm: take and leave (possession swap, view blend, input context swap); unmanned-ship behaviour; game mode spawns the player on deck at the helm; AI yields to a player at its helm.
- [x] T6 Overboard: water entry, custom swim mode, splash, boarding nets, stranded respawn. A helmsman is put on foot when the ship starts sinking.
- [x] **CHECKPOINT 2: full own-ship loop.** Sail and fight from the helm, leave it under way, walk the deck, fall overboard, swim back and climb aboard.
- [x] T7 Grappling: throw conditions, lines, pull-in, `UTBShipLashComponent` follower mode, cut free (manual, sinking, stretch). AI strikes when grappled.
- [x] T8 Crossing between lashed decks; decide on the plank.
- [x] T9 Taking a ship: take the enemy helm, remove its AI, sail it away, home-ship switch. `tb.Grapple` debug (instantly lash to the nearest ship; run it again to cut the lines).
- [x] T10 Edge cases: sinking while lashed or with people aboard; leaving the helm while aiming; ships colliding while lashed. On-foot HUD strip and "Lashed" line. Move remaining magic numbers into data. Console: `tb.TeleportAboard` (put the character on the nearest ship's deck, by its wheel).
- [ ] **GATE: stop. Rod and a friend play for 10 minutes.**

---

## 12. Risks

| Risk | Check | Fallback |
|---|---|---|
| Character jitters or lags on the moving deck (tick order, camera) | T3: walk while the ship turns at full speed in a seaway; watch the deck edge against the camera | Make the ship tick in `TG_PrePhysics` before the character (verify the auto tick dependency); camera lag off on foot; as a last resort, simulate on-foot movement in ship-local space (a stationary "deck space" copy) and render it in the ship's transform |
| Based-movement sweep pins the character against rails when the ship turns | T3: stand against a rail during a hard turn | Larger rail gaps; nudge the capsule out; stop the based sweep from stopping at rails |
| Ship sweep stops on characters aboard | T3 | `IgnoreActorWhenMoving` (§1.3); if not enough, give hulls their own object channel |
| Jumping off a ship at speed feels wrong (no impart, or too much) | T3/T8 | Tune `bImpartBaseVelocity*`, `bStayBasedInAir` |
| Lashed ships fight each other's sweeps or jitter | T7 | Disable the follower's sweep while lashed; follower ticks after the leader |
| Possession swap loses camera or input state | T5 | Keep the character view target until the blend ends; restore contexts in `OnPossess` |
| Phase 4 networking: based movement and possession must replicate | Note only | CMC replicates based movement relative to the base; possession swap is server-side. Keep every change a command on the authority |
| Scope creep (crew, melee, interiors) | — | Note in `docs/Phase2_Ideas.md` |

---

## 13. Decisions

1. **View on foot: first person by default**, V toggles third person.
   - Phase 2 has no character animation. In third person, a greybox capsule sliding across the deck shows that most; in first person you never see your own body.
   - First person also sells the scale of the deck and the gap you jump while boarding.
   - Third person stays for checking footing and for screenshots.
2. **Grappling needs only range, low relative speed and a matching heading.** The gate is about boarding working and feeling good. Making the target earn it (crippled hull, shot sails) is a combat-balance question for later and goes in `docs/Phase2_Ideas.md`.
3. **The rudder recentres when you leave the helm.** Releasing A/D already centres the rudder (`ATBShipPlayerController::OnRudderReleased`). Holding the last setting would almost always mean "centred" anyway, while recentring is simple and predictable. Lashing the wheel to hold a turn is a Phase 2 idea for later.
4. **Keep the 12 m sloop.** It is meant to be the smallest hull in the ship lineup (`TB_KF06_ship_lineup.png`). T2 has to leave a clear walkway at least 1.2 m wide on both sides of the mast and around the helm. Widen the greybox beam only if that fails; the walk test in T3 is the judge.
5. **No boarding plank (T8).** The target's deck sits about 65 cm above the sloop's (the target hull is 1.4x). Tested lashed and sailing at about 10 m/s, at 60 fps: a running (sprint) jump crossed 8 of 8 times both ways; a walking jump crossed down to the sloop every time but up to the target only about half the time (once into the sea, once back onto the sloop). Falling in has a way back (the boarding nets), and the leap is part of the fun. If walking jumps up feel bad in the gate playtest, add the plank (see `docs/Phase2_Ideas.md`).
