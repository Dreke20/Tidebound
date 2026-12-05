# Phase 3 spec: Wreckfall vertical slice

> **Draft with Rod's answers folded in (2026-12-04).** Not approved yet. Don't start any task until Rod passes the Phase 2 gate and approves this spec. Rod's decisions are in §15.

**Goal:** a 30-minute prologue on Wreckfall, a slowly sinking island where the colony fleet came to grief:
- The player washes up on the beach with nothing.
- They survive (hunger, thirst and warmth), salvage the wreck and build a tier-1 camp.
- They build a raft, anchor it off the island and work from it.
- They chart a course to a second, drifting island and reach it.
- Optionally, they take a Free Captains sloop anchored there.

All of it uses the Phase 1 sailing and the Phase 2 on-foot systems. Greybox, plus a few free sand and rock materials on the islands (§15.10).

**Gate:** Rod and a friend each play the prologue from the beach start to the end card, with no help beyond the objective line. They must:
- finish it in roughly 25–40 minutes;
- feel that surviving, building and getting to sea is a pull, not a chore;
- find anchoring and charting clear without being told how they work.

It must feel like the opening of the game, solid enough to build multiplayer (Phase 4) on.

**Out of scope:**
- multiplayer and save games (the prologue is played in one sitting);
- crafting trees, tools and hand weapons;
- melee, crew and NPCs;
- underwater swimming and diving;
- day/night and weather changes;
- tier-2+ camp pieces and ports;
- Tidewright ruin interiors (KF04);
- the Drowned Choir;
- economy and ownership;
- final art beyond the island materials.

Note ideas in `docs/Phase3_Ideas.md` and don't build them.

**Unchanged:**
- Ships stay kinematic.
- Sailing, broadsides, hull damage and leaks (Phase 1) work as now.
- Walking, helm, swimming, climbing and grappling (Phase 2) work as now.
- Phase 3 adds to them; it does not rework them.

---

## 1. Key design decisions

1. **Islands are actors, not landscape.** Each island is an `ATBIsland`: a movable static mesh (later Nanite), with its shallows shelf as part of the mesh.
   - Characters walk on it as a movement base, the same way they ride ships. Its camp pieces, resource nodes and wreck props are attached to it.
   - Ships ground on it through their normal sweep.
   - A UE landscape can't move. Islands need to drift and sink, so landscape is ruled out.
2. **Islands move in steps, never per frame.** A huge collision mesh moving every frame is a cost; so is the shadow and lighting cache it would invalidate. Islands therefore move in two cases only:
   - **Drift (Rod: only while unwatched):** while no player is within `DriftFreezeRadius` (≈ 1.5 km), the island jumps along its drift path every `DriftStepInterval`. You never see an island move. You find it somewhere other than where your chart says (§8).
   - **Sinking (Wreckfall only):** in discrete *tremors*: a camera shake, a rumble, and the island drops `SinkStep` every `TremorInterval`. Characters standing on it ride the step because it is their base. Starting values are 25 cm every 4 minutes; Rod: tune them in playtests.
   - Check the cost in T1 with `stat unit` and a VSM/Lumen view while the island holds still and while it steps.
3. **One current field drives drift.** A world current (`ATBCurrentManager`, like `ATBWindManager`) gives a velocity at any location. Islands sample it for their drift, scaled by their `DriftFactor`. Ships add it to their velocity, scaled by `CurrentScale`, which is weak (≈ 0.4 m/s). So:
   - an unmanned ship with furled sails drifts away;
   - a ship on its anchor doesn't.
4. **An anchor holds to what it bites.** Dropping anchor traces down from the bow. If it hits an island's shelf within `AnchorMaxDepth`, the anchor point is stored relative to that island:
   - The ship then swings on its rode around that point (§7), and moves with the island if it drifts.
   - In deep water the anchor finds nothing and won't hold.
5. **Resources are counts, not items.** Wood, Rope, Cloth, Food (raw and cooked), Water. Each character and each chest holds counts per resource (`UTBInventoryComponent`). There are no slots, weight, durability or crafting tree.
6. **The raft is the way off (Rod).** You build it at the waterline from salvage. It is an `ATBShip` like any other (`BP_Ship_Raft`, `DA_Ship_Raft`), so it uses the Phase 1 sailing and the Phase 2 helm, decks and swimming unchanged:
   - small, slow and poor upwind;
   - no guns;
   - steered with a steering oar (its helm).
   - The beached sloop from the first draft is gone. A sloop can be won later in the prologue by taking the Free Captains ship (§9).
7. **Respawn moves off the ship.** On death or when stranded, the character respawns at their lean-to if they have built one, otherwise at the start beach. The Phase 2 "stranded → home ship" rule becomes "stranded → nearest of lean-to and home ship".

---

## 2. Architecture (new and changed classes)

| Class | Type | Responsibility |
|---|---|---|
| `ATBIsland` | `AActor` | Island root mesh (movable, walkable), drift steps while unwatched, sink tremors (Wreckfall), anchor target. Holds `UTBIslandData`. |
| `UTBIslandData` | `UPrimaryDataAsset` (`DA_Island_Wreckfall`, `DA_Island_Tidewright`) | `DisplayName`, `DriftFactor`, `bSinks`, `SinkStep`, `TremorInterval`, `SightRange`, chart marker info. |
| `ATBCurrentManager` | `AActor` | World current: `GetCurrentAt(Location)` → velocity. Base direction and speed plus slow noise, from data. |
| `UTBResourceData` | `UPrimaryDataAsset` (`DA_Res_Wood`, …) | `DisplayName`, HUD colour, and for consumables: `HungerRestore`, `ThirstRestore`, `CookedResult`. |
| `UTBInventoryComponent` | `UActorComponent` | Resource counts; `Add`, `Remove`, `Has`, `TransferAll`. On the character and on chests. |
| `UTBInteractableComponent` (changed) | | Hold interactions: `HoldTime` (0 = tap, as now), hold progress for the HUD, cancel on release or losing focus. Phase 2 has tap only. |
| `UTBResourceNodeComponent` | `UTBInteractableComponent` | Gather or salvage: "Hold E Gather driftwood", gives resources, `Charges`, regrows after `RegrowTime` (0 = never; salvage crates). |
| `UTBVitalsComponent` | `UActorComponent` on `ATBCharacter` | Health, Hunger, Thirst and Warmth (0–100), and the Wet state. Decay, damage when empty, death. `Eat`, `Drink` commands. |
| `UTBBuildComponent` | `UActorComponent` on `ATBCharacter` | Build mode: piece pick, ghost, placement checks, cost, `PlacePiece` command. |
| `UTBBuildableData` | `UPrimaryDataAsset` (`DA_Build_FirePit`, …, `DA_Build_Raft`) | Piece class, cost, footprint radius, placement rule (land, or waterline for the raft), `MaxSlopeDeg`, `MinHeightAboveWater`. |
| `ATBCampPiece` | `AActor` (BP children) | A placed piece, attached to the island it stands on. Children: `BP_Camp_FirePit` (cook, warmth), `BP_Camp_LeanTo` (respawn point, rest), `BP_Camp_Chest` (inventory), `BP_Camp_RainCatcher` (water over time). |
| `BP_Ship_Raft` + `DA_Ship_Raft` | `ATBShip` child + `UTBShipData` | The raft (§6). Greybox logs, a square sail, a steering-oar helm, an anchor stone, one grapple point, a `WaterMask`. |
| `UTBAnchorComponent` | `UTBInteractableComponent` on ships (bow) | "E Let go anchor" / "Too deep to anchor" / "Hold E Haul in anchor". Anchor state, rode, anchor point (island-relative). |
| `UTBCapstanComponent` | `UTBInteractableComponent` on ships that have one | "Hold E Weigh anchor", faster than hauling by hand. On `BP_Ship_Sloop` and `BP_Ship_Target` (KF09 capstan), not on the raft. |
| `UTBChartSubsystem` | `UWorldSubsystem` | Charted islands: last seen location, time, and the player-made course line. `Sight(Island)`. |
| `UTBChartWidget` | `UUserWidget` (`WBP_Chart`) | Parchment chart (KF14 style): islands as last seen, staleness, own ship, course line. |
| `UTBPrologueDirector` | `UWorldSubsystem` + `UTBPrologueData` (`DA_Prologue`) | Ordered objectives with conditions; objective line; tremor schedule; end card. |
| `ATBCharacter` (changed) | | Vitals, inventory and build components; spyglass (hold to zoom and sight); respawn point. |
| `UTBShipMovementComponent` (changed) | | Current drift; anchored mode (swing on the rode); grounding on island shelves. |
| `ATBShipAIController` (changed) | | `bHoldAtAnchor`: sails furled, no circling, still fires back (for the Free Captains sloop). |
| `ATBGameMode` (changed) | | Prologue start: the character wakes on the beach, with no ship and no home ship. `L_SailTest` keeps the Phase 2 start. |
| `UTBOnFootHUDWidget` (changed) | | Vitals gauges, Wet mark, resource counts, objective line, hold progress, build prompts, anchor line in the ship strip. |

Commands (authority writes, as before):
- resources and vitals: `Gather`, `Eat`, `Drink`, `Cook`, `Deposit`, `Withdraw`;
- building: `PlacePiece(Buildable, Transform)` (the raft too);
- anchors: `LetGoAnchor`, `WeighAnchor`;
- charting: `Sight(Island)`.

---

## 3. The world (`L_Wreckfall`, Rod: a new level)

- **Wreckfall** (`DA_Island_Wreckfall`):
  - about 300 × 200 m, a low hill rising to about 15 m;
  - sand beach all round, a rocky spur, and a shallows shelf 40–80 m wide;
  - sinks in tremors (§1.2), so the low beach and the reef wreck flood over the prologue. Nothing the camp needs should go under within 60 minutes at the starting values.
- **Colony ship wreck:** a big greybox hull stranded on the reef about 120 m offshore:
  - broken in two, its deck tilted about 12°, walkable;
  - salvage crates on deck, plus a few drifted ashore;
  - reached by swimming or wading, which gets you wet (§4.1). There is no underwater salvage.
  - Inspired by KF03 (broken mast, crates).
- **Tidewright isle** (`DA_Island_Tidewright`):
  - about 1.2 km away (a raft's distance), smaller, with a greybox spiral ruin and a teal tide-glass beacon (the only glow, per the art rules), visible from Wreckfall's hill;
  - on a reach from Wreckfall in the level's wind, so the raft can make it;
  - drifts while unwatched;
  - it is the destination.
- **Free Captains sloop:** `BP_Ship_Sloop` with tar-black greybox sails (KF07), at anchor off the Tidewright isle. Its AI holds at anchor and fires back (§9).
- **Materials (Rod: allowed):** two to four free CC0 materials for the islands only, from Poly Haven or AmbientCG: sand, wet sand, rock and maybe grass.
  - Each one is adapted toward the hand-painted look (KF11) and logged in `docs/Asset_Licenses.md` (`docs/Asset_Sourcing.md` workflow).
  - Ships, camp pieces, the wreck and the raft stay greybox.
- **Lighting:** fixed golden hour (KF01/KF03), as in `L_SailTest`.

---

## 4. Survival

### 4.1 Vitals (`UTBVitalsComponent`)
- **Hunger and Thirst** run 100 → 0.
  - Thirst falls in about 12 minutes, hunger in about 20 (`ThirstDecay`, `HungerDecay`, per second).
  - Sprinting and swimming multiply decay by `ExertionScale`.
- **Warmth** runs 100 → 0. There's no day/night yet, so cold comes from the sea:
  - **Wet:** in the water, and for `DryTime` (≈ 90 s) after leaving it. Also while standing awash: feet below the wave surface on a low deck such as the raft. The HUD shows a Wet mark.
  - Warmth falls at `SwimChill` in the water and at `WetChill` while wet. When dry it slowly recovers at `DryWarmRecovery`.
  - Near a fire pit (`FireWarmRadius`, ≈ 4 m), you dry `FireDryScale` times faster and warm at `FireWarmRate`. Resting in the lean-to also warms you.
- **Health:**
  - At 0 Hunger, Thirst or Warmth, Health drains at `StarveDamage`, `ThirstDamage` or `ColdDamage`.
  - When all three are at least `RegenThreshold` (60), it regenerates at `HealthRegen`.
- **Death (Rod: respawn at the lean-to, drop a satchel)** at 0 Health:
  - a short fade, then respawn at the respawn point (§1.7) with full Health and Warmth, dry, and 50 Hunger and Thirst;
  - the character's resources drop in a satchel where they died: a `UTBResourceNodeComponent` with `Charges` 1, floating at the surface if they died in the sea.
  - Ships and camp are untouched.
- **Eat and drink:** quick keys use the best food or water you carry. Cooked food restores more than raw.

### 4.2 Gathering and salvage
- **Resource nodes** are interactables (Phase 2 focus system) with a hold time (`GatherTime`, ≈ 1.5 s). The prompt shows what you'll get.
  - Driftwood: Wood; regrows slowly on the beach.
  - Shellfish beds: raw Food, in the shallows (you get wet).
  - Fruit bushes: Food; on the hill.
  - Salvage crates: mixed Wood, Rope, Cloth, Food and Water casks; once only.
- **Totals:** a careful player should find about 1.5× what the camp and the raft need, so salvage doesn't turn into a hunt.

---

## 5. Building (tier-1 camp)

- **Build mode** (`IA_Build`, B) opens a short list of pieces with their costs. Picking one shows a ghost at the look point, coloured green or red:
  - Valid on an island surface no steeper than `MaxSlopeDeg`, at least `MinHeightAboveWater` above the current sea, not overlapping another piece, and within `BuildRange`.
  - Rotate with the mouse wheel (or bumpers). Place with LMB; cancel with RMB or B.
  - Resources are taken when placed.
- **Placed pieces** attach to the island actor, so they ride its tremors and drift. There is no deconstruction in Phase 3.
- **Tier-1 pieces (Rod: these four):**

| Piece | Cost (draft) | Use |
|---|---|---|
| Fire pit | 4 Wood | "Hold E Cook" turns raw Food into cooked. Warms and dries you (§4.1). The first fire pit is the camp centre. |
| Lean-to | 6 Wood, 2 Cloth | Respawn point. "E Rest" sets it as yours and warms you while you stay. |
| Chest | 4 Wood, 1 Rope | Inventory. "E Stow all" / "E Take all". |
| Rain catcher | 3 Wood, 2 Cloth | Makes 1 Water every `RainCatchInterval` (≈ 60 s), up to a cap. "E Take water". |

- **Tier 1** is reached when a fire pit, lean-to, chest and rain catcher stand within `CampRadius` (≈ 20 m) of each other. The HUD says "Camp established". Tiers above 1 are later phases.

---

## 6. The raft

- **Building it:** "Raft" is in the build list (draft cost: 12 Wood, 4 Rope, 3 Cloth). Its ghost places at the waterline, not on land:
  - its footprint must sit on water between `RaftMinDepth` (≈ 0.8 m) and `RaftMaxDepth` (≈ 3 m) deep;
  - it must be within `RaftShoreDistance` (≈ 10 m) of the island.
  - Placing it spawns `BP_Ship_Raft` afloat **with its anchor already let go**, so it doesn't drift off before you board. Hauling the anchor in is the first anchoring lesson.
- **The raft as a ship (`DA_Ship_Raft`):**
  - About 5 × 3 m of lashed logs, deck about 0.5 m above the water. Waves wash over it, so you get wet aboard in a swell (§4.1). That's intended; it makes the fire matter.
  - One square sail, two levels (half, full). The Phase 1 sail model with raft data: top speed about 4 m/s downwind, poor upwind (`Efficiency(WindAngle)` curve).
  - A steering oar at the stern is its helm (`UTBHelmComponent`, Phase 2). At the helm you get the Phase 1 HUD without the reload row.
  - No broadsides. Low hull HP: two or three hits from the sloop sink it.
  - One grapple point, so it can board the Free Captains sloop (§9).
  - A `WaterMask` so the sea isn't drawn through the logs.
- **Taking the steering oar** makes the raft the home ship (Phase 2 rule).
- **Grounding:** a ship whose sweep is blocked by an island shelf stops there. The raft's shallow draft lets it run right up to the beach; the sloop grounds further out. Sail away from the slope to get off; `tb.Refloat` is a debug fallback.

---

## 7. Anchoring

- **Letting go** at the bow anchor point (`UTBAnchorComponent`):
  - Needs ship speed below `AnchorMaxSpeed` (≈ 2 m/s).
  - Traces down from the bow; it needs an island shelf within `AnchorMaxDepth` (≈ 15 m). Otherwise: "Too deep to anchor".
  - The anchor point is stored relative to the island it hit.
- **Anchored:**
  - The ship's movement keeps its pivot within `RodeLength` (≈ 25 m; less on the raft) of the anchor point. Past it, speed along the rode is removed.
  - The ship yaws slowly to lie bow-to-current (`AnchorSwingSpeed`).
  - Sails set while anchored do nothing but strain: the HUD warns "Anchored". No dragging in Phase 3.
- **Weighing:**
  - On the raft, haul it in by hand at the bow: "Hold E Haul in anchor" for `WeighTime`.
  - On the sloop, weigh it at the capstan: "Hold E Weigh anchor", at `CapstanWeighScale` of that time.
  - Releasing early keeps the progress. From the helm, key T weighs it at `HelmWeighScale` (slower).
- **Unmanned ships:** a ship left with furled sails and no anchor drifts on the current. That is the reason to anchor before going ashore.
- **HUD:** "Anchored off Wreckfall" / "Weighing anchor n%" in the on-foot strip and on the helm HUD.

---

## 8. Charting

- **Sighting:** an island gets charted when you see it:
  - unaided within its `SightRange` (≈ 800 m, a view-cone check, no line-of-sight trace);
  - through the spyglass within `SpyglassRange` (≈ 3 km). On foot, hold RMB: FOV zooms to `SpyglassFOV`, and holding it on an island for `SightTime` (≈ 1 s) charts it.
  - Sighting again updates the marker.
- **Chart** (`IA_Chart`, M, on foot and at the helm): a parchment map (KF14 style) showing:
  - each charted island at its *last seen* position, with the time since;
  - markers fade to a dashed outline after `StaleTime` (≈ 10 min), because islands drift while unwatched;
  - your ship and yourself, exactly (no dead reckoning in Phase 3);
  - a north arrow and the current arrow;
  - a course line: click two points to draw a bearing. The helm HUD compass shows that bearing as a tick.
- **Why it matters:** the Tidewright isle drifts while you're far away (§1.2). The prologue shows its first position from the Wreckfall hill. By the time your raft is ready, it has moved. The stale marker plus the current arrow tell you where to search, and the spyglass finds it.

---

## 9. Prologue flow (`DA_Prologue`)

The objective line shows one step at a time. Each step completes on a condition the director checks.

1. **Wake** on the beach (fade in), with nothing. "Find fresh water" → drink once.
2. "Gather driftwood" → hold 4 Wood.
3. "Build a fire pit" → fire pit placed. The camp starts.
4. "Salvage the wreck on the reef" → open 3 salvage crates. Swimming out gets you wet and cold.
5. "Warm up by the fire" → dry, and Warmth ≥ 80.
6. "Make your camp" → tier 1 reached.
7. "Climb the hill and look out to sea" → sight the Tidewright isle (the spyglass hint appears here).
8. "Build a raft" → raft placed.
9. "Haul in the anchor and take the steering oar" → raft is the home ship and under way.
10. "Anchor off Wreckfall and fetch your stores" → anchor holds, then the character carries at least X Food and Y Water while aboard.
11. "Sail for the teal light" → within 300 m of the Tidewright isle.
12. "Anchor off the Tidewright isle" → your home ship is anchored there. **End card:** "End of prologue", with the time played and the ship you arrived in.

- Tremors run on a schedule from step 4 on, with a line on the first one ("The island is sinking").
- **Optional: the Free Captains sloop (Rod: add it).**
  - It lies at anchor off the Tidewright isle with `bHoldAtAnchor` and `bFireBack` on. Its broadsides bear only as it swings, so you can slip past on the far side or work in under its bow or stern.
  - **Take it:** come alongside with the raft, throw grapples (anchored, so the relative speed is low), cross, and take its helm (Phase 2). It strikes when grappled, as every Phase 2 AI does.
  - It is already anchored, so taking it completes step 12. The end card says "arrived in a Free Captains sloop". It isn't on the objective line; the player finds it.
  - If it sinks the raft, you swim (cold) or respawn at the lean-to on Wreckfall and build another raft.

---

## 10. Tuning data

New `UTBIslandData`: `DisplayName, DriftFactor, DriftStepInterval, DriftFreezeRadius, bSinks, SinkStep, TremorInterval, TremorShakeScale, SightRange`.

New `UTBResourceData`: `DisplayName, HudColor, HungerRestore, ThirstRestore, CookedResult`.

New `UTBBuildableData`: `PieceClass, Cost (resource → count), Placement (Land / Waterline), FootprintRadius, MaxSlopeDeg, MinHeightAboveWater, RaftMinDepth, RaftMaxDepth, RaftShoreDistance`.

`UTBCharacterData` gains:
- `MaxHealth, HungerDecay, ThirstDecay, ExertionScale, StarveDamage, ThirstDamage, RegenThreshold, HealthRegen, RespawnHunger, RespawnThirst`;
- warmth: `DryTime, SwimChill, WetChill, DryWarmRecovery, FireWarmRate, FireDryScale, RestWarmRate, ColdDamage`;
- `GatherTime, BuildRange, SpyglassFOV, SpyglassRange, SightTime`.

`UTBShipData` gains:
`CurrentScale, AnchorMaxSpeed, AnchorMaxDepth, RodeLength, AnchorSwingSpeed, WeighTime, CapstanWeighScale, HelmWeighScale`.

`ATBCurrentManager`: `BaseDirectionDeg, BaseSpeed, NoiseScale, NoisePeriod`.

`ATBCampPiece` children: `CampRadius` and `FireWarmRadius` (fire pit), `RainCatchInterval`, `RainCatchCap`.

`ATBShipAIController`: `bHoldAtAnchor`.

`UTBPrologueData`: the objective list (text and condition), tremor schedule, start beach transform tag, end card text.

Same rule as before: every tuning number is a UPROPERTY or lives in a data asset.

---

## 11. Input

`IMC_OnFoot` gains:

| Action | Keyboard/Mouse | Gamepad |
|---|---|---|
| `IA_Build` | B | D-pad up |
| `IA_BuildRotate` | Mouse wheel | Bumpers |
| `IA_Place` / `IA_Cancel` (build mode only) | LMB / RMB | RT / B (Circle) |
| `IA_Spyglass` (hold) | RMB (outside build mode) | LT |
| `IA_Eat` | 1 | D-pad left |
| `IA_Drink` | 2 | D-pad right |
| `IA_Chart` | M | View / Touchpad |

Hold actions (gather, cook, haul in, weigh anchor) reuse `IA_Interact` (E / X) with a hold trigger; tap and hold are told apart by the interactable's `HoldTime`.

`IMC_Ship` gains `IA_Chart` (M) and `IA_WeighAnchor` (T / D-pad down).

## 12. HUD

- **On foot (`WBP_OnFootHUD`):**
  - Health, Hunger, Thirst and Warmth as period gauges, not modern bars (KF14 rule), plus a Wet mark;
  - resource counts in a compact row;
  - the objective line, top left;
  - hold progress for hold interactions;
  - build mode: piece list, cost, and a green/red ghost;
  - ship strip: adds the anchor line.
- **At the helm:**
  - the Phase 1 HUD plus the anchor line (the raft has no reload row);
  - a course tick on the compass;
  - vitals as a small inset (you can starve, or freeze, at the helm).
- **Chart:** full-screen `WBP_Chart` over the game; the game keeps running.
- **Tremor:** a camera shake and a rumble, with no HUD element.

---

## 13. Task list (do in order; one commit per task)

- [x] T1 `L_Wreckfall`:
  - Wreckfall and the Tidewright isle as `ATBIsland`, the reef wreck placed.
  - `ATBCurrentManager` and ship current drift.
  - The island as a movement base: walk it, aboard tracking ignores islands, ships ground on the shelf.
  - Perf check of a stepped island (§1.2).
  - Island materials: 5 Poly Haven CC0 sets (sand, wet sand, grass, moss rock, cliff), logged in `docs/Asset_Licenses.md` and colour-adapted by `SourceArt/Islands/adapt_island_textures.py`. One blended `M_Island` / `MI_Island` on every island slot: wet sand below the sea line (world Z), grass above `GrassHeight` (island-local Z), moss rock and cliff by slope, plus a macro mask against tiling. Tune in `MI_Island`.
  - Console: `tb.SinkStep`, `tb.DriftStep`.
  - *Done notes (2026-12-04):*
    - Islands are heightfield OBJs from `SourceArt/Greybox/gen_islands.py` (Wreckfall 300×200 m, peak 15 m; Tidewright peak 10 m), complex-as-simple collision.
    - Wading: depth is measured from the **calm** sea level (`TBWater::SampleCalmHeight`), not the wave surface, so crests on the beach don't flip you into swimming. `WadeDepth` 110 cm, `WadeExitMargin` 15 cm (`UTBCharacterData`).
    - `L_Wreckfall` uses its own calmer waves (`GerstnerWaves_Wreckfall`, max amplitude 40 cm): sailing here is calmer than in `L_SailTest`. Tune in playtests.
    - Ships: `MinImpactSpeed` (0.2 m/s) on the movement component: slower contacts (current drift against a shore) get no push-back, log or event. `UTBShipData::CurrentScale` scales the current per ship.
    - Grounding under sail still bumps and slides a little up the shelf: T5 (soft grounding) should settle it.
    - Tidewright's `DriftFreezeRadius` is 800 m (Wreckfall 1.5 km): it drifts 12 m every 30 s while no one is near.
    - The Tidewright ruin has a teal tide-glass beacon (`MI_TideGlass`) visible from the Wreckfall hill.
    - Tremor: `CS_Tremor` camera shake (1.4 s); no rumble sound yet.
    - Perf: ~58–59 fps, unchanged with repeated sink and drift steps.
    - `L_Wreckfall` uses the existing game mode and sloop start for now; the washed-up beach start comes in a later task.
- [x] T2 Resources:
  - hold interactions in `UTBInteractableComponent`, with HUD progress;
  - `UTBResourceData` DAs, `UTBInventoryComponent`, `UTBResourceNodeComponent` (hold to gather, charges, regrow);
  - nodes and crates placed, resource row in the HUD.
  - Console: `tb.Give <res> <n>`.
  - *Done notes (2026-12-04):*
    - Hold: `HoldTime` on every interactable (0 = tap). `ATBCharacter::BeginInteract` / `EndInteract` (IA_Interact Started / Completed, no input trigger needed). Keeping the key down gathers again each hold time until the node is empty; looking away cancels. The prompt reads "Hold [E] ..." with a progress bar under it.
    - Resources: `DA_Res_Wood`, `_Rope`, `_Cloth`, `_FoodRaw` (cooks to `_FoodCooked`), `_FoodCooked`, `_Water` in `Content/Tidebound/Core/Resources`. `UTBCharacterData::Resources` sets the HUD row order and the names `tb.Give` knows; `GatherTime` 1.5 s.
    - New `ATBResourceNode` actor (mesh + node component) with Blueprint kinds in `Environment/Nodes`: Driftwood (2 Wood ×3, regrows 4 min), Shellfish (1 raw Food ×3, 3 min, in the shallows), FruitBush (1 raw Food ×3, 4 min, on the hill), WaterCask (1 Water ×3, once), Crate on the wreck (2 Wood, 2 Rope, 2 Cloth, 1 Food, 1 Water, once) and CrateAshore (3 Wood, 1 Rope, 1 Cloth, 1 Water).
    - Placed on Wreckfall: 7 driftwood, 3 shellfish, 3 fruit bushes, 2 casks, 3 crates ashore, 5 crates on the wreck (attached to the wreck pieces). Without regrowth: 61 Wood, 13 Rope, 13 Cloth, against 29 Wood, 7 Rope, 7 Cloth for camp and raft (spec 4.2 asks about 1.5×).
    - Empty nodes hide (and lose collision) until they regrow; crates are destroyed.
    - Greybox props read very pale under this level's golden-hour exposure; left for a look pass.
- [x] T3 Vitals:
  - `UTBVitalsComponent` (hunger, thirst, warmth, wet), eat and drink;
  - death, satchel, respawn at the start beach;
  - stranded rule changed (§1.7);
  - HUD gauges and the Wet mark.
  - Console: `tb.Vitals <hunger> <thirst> <warmth>`.
  - *Done notes (2026-12-04):*
    - `UTBVitalsComponent` on `ATBCharacter` (authority only). All rates live in `UTBCharacterData` › Survival: hunger 0.083/s and thirst 0.139/s (100 → 0 in about 20 and 12 min), ×1.5 while swimming or sprinting; damage 0.5 / 0.7 / 0.8 per s for each stat at 0; health regen 0.5/s while all three are ≥ 60.
    - Warmth: −0.8/s swimming, −0.25/s wet, +0.3/s dry. `AddHeat(WarmPerSecond, DryScale)` is the hook for the T4 fire pit and lean-to (`FireWarmRate` 2, `FireDryScale` 4, `RestWarmRate` 1.5).
    - Deviation: "in the water" also covers being awash (feet below the passing wave: wading, the raft's low deck later), not only swimming. You stay wet for `DryTime` 90 s after; the HUD shows "WET" in the water and "Damp" while drying.
    - Eat [1 / D-pad left] and Drink [2 / D-pad right] use the carried item that restores most (`IA_Eat`, `IA_Drink` in `IMC_OnFoot`). Refused at 99 or more, or with nothing to use. `tb.Vitals <h> <t> <w> [health]` sets the stats.
    - Death: leaves the helm, drops a `BP_Node_Satchel` holding the whole inventory (Pick up, then it is destroyed), fades out, and wakes after `RespawnDelay` 2.5 s on the lean-to (`SetRespawnPoint`, T4), else on the `OnFootStart` actor (Beach_Log), with hunger and thirst 50 and warmth and health full. The satchel attaches to whatever the body stood on (island, ship). If the body was in the sea, the satchel floats: `ATBResourceNode::StartFloating` rides the wave height.
    - Stranded (§1.7): any afloat ship or island bounds within `StrandedDistance` 60 m resets the 20 s clock, so swimming to the wreck is safe. When it runs out you go to the nearer of the land respawn and the afloat home ship. With neither, you go to the nearest afloat ship, or keep treading water while the home ship respawns.
    - Tested in PIE: decay; eating with nothing carried is refused, eating cooked food gives +30; chill while swimming; death ashore and at sea; the satchel attached to the island and floating; respawn on Beach_Log; picking up the satchel; stranded 300 m out → aboard the nearer sloop; HUD gauges, danger needle and WET mark.
    - Not done yet: the vitals inset on the helm HUD (§12) is left for T5/T6, when the helm HUD is touched for the raft. The four gauge plates draw only on foot.
- [x] T4 Building:
  - build mode, ghost, placement checks, costs;
  - fire pit (cook, warmth, drying), lean-to (respawn, rest), chest, rain catcher;
  - pieces attached to the island; tier-1 check.
  - *Done notes (2026-12-04):*
    - `UTBBuildComponent` on the character. B (D-pad up) opens build mode on the first piece; B again picks the next piece, and after the last one it closes. The wheel or bumpers turn the ghost 15°, LMB (RT) places, RMB (B / Circle) closes. Build mode closes after placing, and also on death or at the helm. Interaction is off while building.
    - Deviation: §11 names no "next piece" key, so B cycles through the list.
    - Ghost: the piece itself spawned as a ghost: no collision or use, drawn in `M_BuildGhost` (translucent, unlit; "Color" and "Brightness" parameters), green or red. The HUD shows the build list with costs (pieces you can't pay for are dimmed), a key hint, and "Place lean-to" or the reason under the crosshair.
    - Placement checks, in order:
      - not while swimming;
      - ground straight below the look point, on a `ATBIsland`;
      - within `BuildRange` 6 m;
      - not on top of yourself ("Step back");
      - slope at most `MaxSlopeDeg` (25°, lean-to 20°);
      - at least `MinHeightAboveWater` 0.6 m above the current wave;
      - footprints of other pieces kept clear (both radii added);
      - the cost.

      `PlacePiece(Buildable, Location, Yaw)` checks all of them again on the authority, takes the cost, spawns the piece and attaches it to the island.
    - Data: `UTBBuildableData` (`DA_Build_FirePit` 4 Wood, `_LeanTo` 6 Wood 2 Cloth, `_Chest` 4 Wood 1 Rope, `_RainCatcher` 3 Wood 2 Cloth) in `Core/Building`. `UTBCharacterData` gains `Buildables`, `BuildRange` and `BuildGhostMaterial`. The waterline rule (`Placement` Waterline, raft fields) is in the data; its check comes with the raft in T5.
    - Pieces: `ATBCampPiece` with C++ children `ATBFirePit`, `ATBLeanTo`, `ATBChest`, `ATBRainCatcher`, and greybox Blueprints `BP_Camp_*` in `Environment/Camp`. Uses go through `UTBCampActionComponent` (an interactable that forwards to the piece):
      - Fire pit: "Hold E Cook raw food" (2 s, one each hold, repeats while held). Warms and dries within 4 m at the character data's `FireWarmRate` and `FireDryScale`. Flickering firelight.
      - Lean-to: "E Rest" sets your respawn point; you wake at its `RespawnSpot`. Sheltering within 2 m warms you at `RestWarmRate` and dries you 2× faster.
      - Chest: its own inventory. "E Stow all" on the front shows when you carry something; "E Take all (…)" on the lid shows when it holds something.
      - Rain catcher: 1 Water every 60 s, up to 3; "E Take water (+n)".
    - Tier 1: a fire pit with a lean-to, chest and rain catcher within its `CampRadius` 20 m. Logged, and the HUD shows "Camp established" for 6 s.
    - The resource row moved up above the vitals gauges (they overlapped on narrow screens).
    - Tested in PIE:
      - all four pieces placed, with costs taken and each attached to Wreckfall;
      - tier 1 reached;
      - red ghost reasons (open ground, step back, look at the ground);
      - cooking ×3 in one hold;
      - fire warmth +3/s;
      - chest stow and take;
      - rest, then death, then waking at the lean-to;
      - B, wheel, LMB and Eat through injected Enhanced Input.
- [x] **CHECKPOINT 1: Rod survives on Wreckfall.** Gather, swim to the wreck and salvage it, warm up, eat and drink, build the camp, die once and respawn at the lean-to. It must feel like survival, not a checklist. Tune tremor size and rate here.
- [x] T5 Raft:
  - `BP_Ship_Raft` + `DA_Ship_Raft`: logs, square sail, steering-oar helm, grapple point, `WaterMask`, no broadsides (check that the ship and its HUD work without guns);
  - the raft buildable with waterline placement; spawned afloat, anchored;
  - wet from wash on the low deck.
  - Console: `tb.Refloat`.
  - *Done notes (2026-12-04):*
    - CHECKPOINT 1: Rod moved on to T5 (2026-12-04).
    - Raft hull: `SM_Greybox_Raft` from `SourceArt/Greybox/gen_raft.py`: seven 5 m logs across a 3 m beam on two cross beams, deck 0.5 m above the waterline, about 11 cm draft. A box for simple collision, plus a hidden `Deck` box (BlockAll) so visibility traces (helm stand point, build checks) find the deck, as on the sloop.
    - `BP_Ship_Raft` (`Ships/Raft`): the sloop Blueprint with its rails, guns, wheel and boom taken off. It has a mast and yard, a square `SailMesh` hung across the beam (the effects component still furls and bellies it), a steering oar at the stern (the helm; you stand just forward of the crutch), an anchor stone at the bow (used in T6), climb points at the sides, and grapple posts amidships. Chase camera 13 m back, 3.5 m up.
    - `DA_Ship_Raft`: square-rig curve (nothing closer than 60–70° to the wind), `SailArea` 14, so about 4 m/s running before the wind at full sail and 3–3.7 m/s on a broad reach (`MaxSpeed` 4.5). `MaxHullHP` 60 (three sloop hits), no guns, `WaterMask` matching the logs with `TopZ` at the deck, so waves over the deck show. `DraftOffset` −10 cm.
    - No guns: `UTBBroadsideComponent::HasGuns()`. A ship without guns can't aim, and the helm HUD hides the empty reload rows.
    - Helm HUD: "Held fast", "Shoaling" and "Aground - sail off the slope" lines. The helmsman's vitals inset (§12, deferred from T3): Health, Hunger, Thirst and Warmth bars, red at 25 or below, with WET / Damp.
    - Waterline placement (`UTBBuildComponent::CheckWaterline`):
      - the look point is where the view meets the calm sea;
      - the centre and a ring of 8 points at `FootprintRadius` (2.7 m) must have sea bed between `RaftMinDepth` 0.6 m and `RaftMaxDepth` 3 m below calm sea level;
      - dry island ground within `RaftShoreDistance` 10 m of the footprint;
      - no ship in the way, within `BuildRange` plus the footprint, and the cost.

      Reasons: "Too shallow: build further out", "Too deep: build closer in", "Build it in the water", "Too far from the shore", "Too close to the Sloop". The ghost (`BP_Build_RaftGhost`) faces out to sea. On Wreckfall's gentle east beach that means wading in to about knee depth.
    - Deviation: `RaftMinDepth` is 0.6 m, not 0.8 m. The east shelf is so gentle that 0.8 m under the whole 5 m footprint is too far out to reach from where you can wade.
    - Anchor stand-in until T6: a placed raft is held where it was built (`UTBShipMovementComponent::SetHeld`: no way, no current drift, still floats). Taking its steering oar releases it. T6 replaces this with the real anchor, let go on placing.
    - Soft grounding (all ships, `UTBShipData` › Grounding): `KeelDepth` (raft 15 cm, sloop and target 1.5 m; 0 = off) and `GroundingSoftDepth`. Speed drains by `GroundingDrag` as the sea bed under the bow or midships comes within the soft depth. A hull that does touch slides along the shore and no longer rides up it. Tested: the raft driven at the east beach slowed from 1.2 to 0.3 m/s before touching.
    - `tb.Refloat`: moves the player's ship (sailed, stood on, or nearest) to the nearest spot with `KeelDepth` + 2 m of water and nothing in the way, within 80 m, and stops it.
    - Wet aboard: being awash now counts at the helm too (the raft's helmsman stands on the low deck). In Wreckfall's calm sea (40 cm waves) the deck stays dry at the helm about 3–95 cm above the passing wave; in a real swell the logs are awash. Tune `DraftOffset` if it should wash more.
    - Deviation: the raft has a grapple point on each side, like every ship (a grapple throws only to its own side, so one point would make the raft board from one side only).
    - Tested in PIE with injected input: B to the raft, the reasons, place, cost taken, held; board, E at the oar (released), sails up, 3.2–3.7 m/s; helm HUD without reload rows and with the vitals inset; soft grounding; `tb.Refloat`.
- [x] T6 Anchoring:
  - anchor (let go, haul in by hand) and capstan (on the sloop and target) interactables;
  - depth check, island-relative anchor point, rode constraint, swing;
  - helm weigh key, HUD lines;
  - unmanned drift tested.
  - Done 2026-12-04:
    - `UTBAnchorComponent` (every ship, at the bow; raft by the anchor stone, sloop 5.6 m forward, target 6 m). Up: "E Let go anchor", or the reason in its place ("Too fast to anchor", "Too deep to anchor"; no key shown). The depth check traces down from the bow to `AnchorMaxDepth` below the sea; the first thing that isn't a ship or a person must be an island. The point is kept in the island's frame.
    - Down: no drive (the sails only strain; the helm HUD says so), the current still pushes, the bow swings to face the current (`AnchorSwingGain`, capped at `AnchorSwingSpeed`), and the rode is a velocity clamp at `RodeLength` (outward motion removed, plus a gentle pull back: `RodePullBackRate`, `RodeMaxPullBack`). The raft's rode is 12 m; the sloop's and target's 25 m.
    - Weighing: one progress (0..1) shared by every way of weighing, kept when you let go part way. Raft: "Hold E Haul in anchor" at the bow (`WeighTime` 8 s). Sloop and target: "Hold E Weigh anchor" at the new `UTBCapstanComponent` (greybox capstan just forward of the mast; `CapstanWeighScale` 0.5 → 4 s); their bow offers nothing while the anchor is down. Helm: hold T / D-pad down (`IA_WeighAnchor` in `IMC_Ship`), `HelmWeighScale` 1.5 → 12 s.
    - Holds: `UTBInteractableComponent` gained `GetHoldStartFraction`, `OnHoldProgress` and `IsBlocked`, so a hold can resume part way and report progress as it goes.
    - HUD: helm "Anchored off Wreckfall (hold T to weigh)" / "... weighing n%", "Sails straining at the anchor"; on foot "Anchored off Wreckfall" / "Weighing anchor n%". The helm HUD's notices (lashed, anchored, aground) now stack upward above the text column, so they no longer push the vitals inset off the screen. The on-foot ship strip hides gunless broadside rows.
    - The raft is let go on placing (replaces T5's `SetHeld`, now removed). A respawned hull stows its anchor.
    - Tested in PIE: the raft spawns anchored, swings from −11° to −124° (bow into the current) and stops at 12.0 m on its rode; a bow haul let go at 71% resumed from 71% and stowed the anchor; unanchored and furled, the raft drifts with the current; the sloop out at sea is "Too deep", under drive "Too fast", then let go in 4–5 m of water; T at the helm and the capstan (about 4 s) weigh it; full sail while anchored stays put at 0 kn.
- [x] **CHECKPOINT 2: Rod builds the raft, sails round Wreckfall, anchors, goes ashore and comes back.** The raft must still be there.
    - Rod moved on to T7 (2026-12-04).
- [x] T7 Charting: sighting, spyglass, `UTBChartSubsystem`, `WBP_Chart`, stale markers, course line and compass tick, island drift while unwatched.
  - Done 2026-12-04:
    - `UTBChartSubsystem` (tickable world subsystem): each frame, from the local player's camera, an island within its `SightRange` (`UTBIslandData`, 800 m to its nearest edge) and in the view cone is charted at once; through the spyglass one within `SpyglassRange` (3 km) held in the glass for `SightTime` (1 s). Sighting again moves the marker. No line-of-sight trace. North is world +X, east +Y (the editor's top view). Console: `tb.ChartAll`, `tb.ChartForget`.
    - Spyglass (`IA_Spyglass`: RMB outside build mode, LT; on foot): zooms to `SpyglassFOV` (12°) over `SpyglassZoomTime`, looks from the eyes even in third person, slows the look in step with the zoom. The HUD draws the glass (dark surround, brass rim) and "Sighting Tidewright isle..." with a progress bar, then "... - charted". The RMB press that leaves build mode doesn't also raise it. `UTBCharacterData` › Spyglass holds the numbers.
    - Chart (`IA_Chart`: M, gamepad View, in `IMC_OnFoot` and `IMC_Ship`; `UTBChartWidget` / `WBP_Chart`): full-screen parchment (KF14 colours) over the running game; the HUDs hide and the cursor shows while it is open. Islands as last seen with "in sight" / "seen n min ago"; after `StaleTime` (10 min) the outline turns dashed and faded, "- it will have drifted". Your ship (boat mark, by heading), you, a north arrow, the current arrow with its speed, a 500 m scale bar and grid. Course: click two points (LMB), right click clears; "Course 315°" on the line.
    - Helm HUD: the course bearing is a red tick on the dial rim (relative to the bow); "Charted ..." shows in the notices. On foot a "Charted ..." toast.
    - Watching holds an island still: `ATBIsland::IsWatched` is also true while the island has been in someone's sight within the last 2 s. Without this the spyglass (3 km) could watch Tidewright step (its `DriftFreezeRadius` is 800 m), and you must never see an island move.
    - Gamepad: the spyglass and opening the chart work; drawing a course needs the mouse for now (no chart cursor on the stick yet).
    - Tested in PIE (scripted input and commands): Wreckfall charted at the start; from the hill Tidewright stays uncharted unaided, then charted through the glass; after a drift step the chart keeps the old position until it is sighted again (it re-charted at the drifted spot); a stale marker draws dashed; a 315° course shows on the chart and as the dial tick at the matching relative bearing; M opens and closes the chart at the helm. Not tested with a real mouse: clicking course points on the chart.
- [x] T8 Prologue:
  - `UTBPrologueDirector` + `DA_Prologue`, objective line, wake-up start, tremor schedule, end card;
  - the Free Captains sloop at anchor (`bHoldAtAnchor`, fire back), taking it from the raft.
  - Console: `tb.Objective <n>` (skip to a step).
  - Done 2026-12-04:
    - `UTBPrologueData` (`DA_Prologue`): the 12 objectives of section 9 as data. Each has text, a hint line and conditions met in order (each stays met once met): Drink, CarryResource, ActorExists, NodesGathered, DryAndWarm, CampEstablished, IslandCharted, HomeShipUnderWay, HomeShipAnchoredOff, CarryStores, NearIsland. Also the wake fade, the tremor start (objective 4, first tremor 20 s in, "The island is sinking") and the end card texts and times. Stores at step 10 are 3 food and 3 water (anything that restores hunger or thirst); "near" at step 11 is 300 m from Tidewright's edge.
    - `UTBPrologueDirector` (tickable world subsystem) runs when the game mode has `PrologueData`. Sinking islands hold still (`ATBIsland::SetTremorsActive`) until the tremor step, then tremor once and run on their own clock. The end card freezes the time played and "how you arrived" from the home ship's new `UTBShipData::ArrivalText` ("on a raft", "in a sloop", "in a Free Captains sloop"). Console: `tb.Objective <n>` (no argument = next; past 12 = end card).
    - `BP_TBGameMode_Prologue` is L_Wreckfall's game mode override. It spawns `BP_TBCharacter` with the new `bStartOnBeach`, which wakes the player at the beach respawn (`ATBCharacter::WakeOnBeach`) behind a 3 s fade from black.
    - `UTBPrologueWidget` / `WBP_Prologue`, drawn in NativePaint:
      - the objective on a parchment slip with a brass rim, top left (KF14), ticked for 2 s when done;
      - the message line;
      - the end card: the screen darkens, then the title, a brass rule, the time and the arrival. It holds 12 s, then fades and play carries on.
      - The chart hides it with the HUDs.
    - Supporting changes: vitals count meals and drinks; resource nodes remember being gathered.
    - Free Captains sloop:
      - Assets: `BP_Ship_FreeCaptains` (from `BP_Ship_Target`, tar-black `MI_Greybox_TarSail`), `DA_Ship_FreeCaptains` (a copy of the sloop's data) and `BP_FreeCaptainsAI` (`bHoldAtAnchor`, `bFireBack`).
      - Placement: `FreeCaptains_Sloop` sits 76 m south-west of Tidewright's centre, on the side that faces Wreckfall, bow to the isle, over its shelf. It lets go there at begin play (6.2 m below the bow).
      - With `bHoldAtAnchor` the AI furls, centres the rudder and lets go once, instead of sailing.
      - Taking its helm yields the AI and makes it your home ship, which completes step 12.
    - Tested in PIE with scripted commands:
      - The player wakes on the Wreckfall beach under a fade. The slip shows "Find fresh water".
      - Drinking ticks step 1. Holding wood ticks step 2 straight after.
      - At step 4, tremors start 20 s later with "The island is sinking" (Wreckfall sank 25 cm).
      - `tb.Objective 13` shows the end card: "Time played: 0:52 / ... by swimming".
      - At step 12, boarding the Free Captains sloop and taking its helm ended the prologue "in a Free Captains sloop".
    - Not tested:
      - a full playthrough, step by step, by hand;
      - the Free Captains sloop firing back (it uses `BP_TargetShipAI`'s fire-back, unchanged).
    - The wake-up view faces the beach log at the respawn point; its yaw comes from the `OnFootStart` log.
- [x] T9 Edge cases:
  - an anchored ship when its island steps; a tremor under a building ghost;
  - death at sea, and the satchel in the water;
  - building near the waterline after a tremor; grounding at speed;
  - the chart while at the helm;
  - the Free Captains sloop firing while you are on foot on the raft;
  - remaining magic numbers into data.
  - Done 2026-12-04 (each case tested in PIE with scripted commands):
    - **Anchored ship when its island steps:** the rode only pulled the ship back at 2 m/s, and the island steps without a sweep, so it could land on the hull. Now a drift step carries ships anchored off that island by the same offset (`ATBIsland::Step`). A tremor (straight down) leaves them afloat. Tested: `tb.DriftStep` moves the Free Captains sloop with Tidewright, still within its rode.
    - **Tremor under a build ghost:** no change needed. The ghost re-traces the ground every frame, and `PlacePiece` checks again at the dropped height.
    - **Building near the waterline after a tremor:** the placement checks were already live. The real gap was pieces already built: Wreckfall sinks 25 cm a tremor, up to 6 m.
      - New `ATBCampPiece::IsFlooded` (calm sea above the base by more than `FloodDepth`).
      - A flooded fire pit goes out (no light, warmth or cooking) and no longer counts for tier 1.
      - A flooded lean-to gives no shelter or rest and is not a respawn point. A flooded rain catcher catches nothing.
      - Tested: a fire pit built at the waterline floods after 2 m of tremors (logged once).
    - **Death at sea, and the satchel:** the beach log (`OnFootStart`) stands only 48 cm above the sea, so after two tremors you woke in the sea. `ATBCharacter::FindDryGround` now moves a respawn or wake spot that is under the sea, or within `RespawnMinAboveSea` (60 cm) of it. It searches from the spot toward the island's middle, in `RespawnSearchStep` steps, on ground no steeper than `RespawnMaxSlopeDeg`. A flooded lean-to falls back to the beach.
      - Tested: died at sea after 2 m of sinking. The satchel floated where you died; you woke 27 m inland. A swimmer can hold E on the floating satchel and gets everything back.
    - **Grounding at speed:** a hull driven onto Tidewright's steep shelf rode up it, about 2 m above the sea and climbing. A wave lifted it, the bed stopped it coming down, and pushing out of the slope lifted it further.
      - Now a frame's move may not leave the hull higher than both its start and its float height (`GroundedLiftTolerance`). It is never pushed down: pushing it down buried the raft's bow and let it plough up the beach.
      - Tested: the sloop at 1.9 m/s stops at the shelf and stays near the sea, at most sitting at crest height as a trough passes. The raft still stops on the east beach.
      - Grounding damage (Rod, 2026-12-04: "add damage when you run aground but it depends on the speed"):
        - Hitting an island's shore or shelf faster than `GroundingDamageMinSpeed` costs (speed − min) × `GroundingDamagePerSpeed` hull HP.
        - One grounding counts once (`GroundingDamageCooldown`).
        - It holes the hull (a leak below the waterline) only at `GroundingLeakMinDamage` or more.
        - All are in `UTBShipData` › Grounding: sloop, target and Free Captains 1.5 m/s, 20 HP per m/s, leak from 15; the raft, made to be beached, 2.5 m/s and 10 HP per m/s.
        - Tested: the sloop at 1.6 m/s scraped for 2 HP with no leak; at 2.8 m/s took 26 HP and a leak; at 8.3 m/s took 137. The raft run up the east beach took nothing.
    - **The chart while at the helm:** dying at the helm with the chart open now closes it (the fade would otherwise sit under it). Opening it at the helm keeps working.
    - **The Free Captains sloop firing while you are on foot on the raft:**
      - Fire back used to aim at the player's pawn, so it shot at you on its own deck or ashore.
      - Now it aims at the player's ship: the one they steer, or the deck they stand on.
      - It holds fire at swimmers, people ashore and its own deck.
      - Tested: on foot on the raft 150 m abeam, it fires at the raft. Aboard it, or swimming, it holds fire.
    - **Magic numbers into data:**
      - `UTBCharacterData::FullAbove` (eating or drinking refused when full).
      - `UTBShipMovementComponent::AnchorSwingMinCurrent`, `CurrentSearchInterval`, `GroundedLiftTolerance`.
      - `UTBBuildComponent::GroundProbeUp/Down`, `SeaBedProbeUp`, `ShoreProbeUp`.
      - The respawn search values above, and `ATBCampPiece::FloodDepth`.
      - Left as code: unit conversions, debug-draw sizes, HUD pixel layout, and `Data ? Data->X : default` fallbacks.
- [ ] **GATE: stop. Rod and a friend each play the prologue start to end.**

---

## 14. Risks

| Risk | Check | Fallback |
|---|---|---|
| A large movable island mesh is costly (collision rebuild, shadow and lighting caches) | T1: `stat unit`, VSM cache view, while still and while stepping | Steps are rare already. Split the island into a static core and a movable skin, or fake the sink by raising the local sea instead of lowering the island |
| Based movement on a big island behaves differently than on a ship (step-ups, slopes, a tremor teleport) | T1, T9 | The island is a mesh like a deck. If a tremor step shakes characters off, apply it in two or three sub-steps |
| The raft's low deck: the hull water mask and wave wash look wrong, or the character keeps sliding off | T5 | Raise the deck to about 0.7 m; tune the mask's `TopZ`; add low log rails |
| The ship and its HUD assume broadsides exist | T5 | Give the raft a broadside component with zero guns, and hide empty HUD rows |
| Kinematic ship vs shelf: grounding feels like hitting a wall | T5 | Soft grounding: speed drained by depth under the keel before the hard stop |
| The anchor constraint fights the ship's integrator (jitter at the end of the rode) | T6 | Apply it as a velocity clamp before the move, not a position snap after |
| Survival decay (now three vitals) is tedious in a 30-minute slice | CP1 | Tune decay down; it is data |
| The Free Captains sloop sinks the raft too easily, or never threatens it | T8, gate | Its `FireRange`, fire arc and the raft's HP are data |
| The player gets lost finding the drifted isle | Gate | Make the beacon visible further, or shorten `DriftStepInterval` so the stale marker sits closer |
| Phase 4 networking: inventory, vitals, building and the anchor must replicate | Note only | Every change is a command on the authority, the same rule as before |
| Scope creep (crafting tree, tools, more camp tiers, ruin interior) | — | `docs/Phase3_Ideas.md` |

---

## 15. Decisions (Rod, 2026-12-04)

1. **Survival:** Hunger and Thirst feed Health, plus **Warmth**. With no day/night yet, cold comes from being wet; the fire and lean-to warm you (§4.1).
2. **Start:** washed up on the beach with nothing.
3. **Tier-1 camp:** fire pit, lean-to, chest, rain catcher. The resource is **Cloth**, not Canvas.
4. **Way off the island:** **build a raft** (§6). The beached sloop from the first draft is dropped. A sloop can be won from the Free Captains (decision 7).
5. **Drift:** islands drift only while unwatched.
6. **Sinking:** tremors. Size and rate are tuned in playtests ("test and adjust as we go"), starting at 25 cm every 4 minutes.
7. **Combat:** one optional Free Captains sloop, at anchor off the Tidewright isle (§9).
8. **Death:** respawn at the lean-to and drop a satchel of your resources. No save game in Phase 3.
9. **Ending:** reach the second island and anchor off it. The ruin interior comes later.
10. **Art:** a few free (CC0) sand, rock and (added in T1) grass materials are allowed on the islands. Everything else stays greybox.
11. **Map:** a new `L_Wreckfall` level. `L_SailTest` stays the test map.
12. **Names:** "colony fleet", "Tidewright isle" and the Free Captains are fine.

**Follow-ups from the decisions:**
- **Repairing on foot** was going to refloat the beached sloop. With the raft it has no use in Phase 3, so it stays in `docs/Phase2_Ideas.md`.
- **Free Captains sloop at anchor, not sailing:** the Phase 2 grapple rule (low relative speed) means a raft could never grapple a sloop under sail. At anchor it can, and it shows off anchoring. If Rod wants it sailing, it needs a way to be slowed (crippled sails) first, which is the "making a grapple earn it" idea.
