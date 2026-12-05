# Phase 5 spec: The fixed world and the first ports

> **Draft, 2026-12-05. Awaiting Rod's approval.** Work starts only after the Phase 4 gate passes. Built on `docs/Direction_v2.md`.

**Goal:** the first piece of the fixed open world: one region of open ocean with a continent coast, Wreckfall and the Tidewright isle offshore, and the first port towns. Players:
- start on Wreckfall, survive and build a raft;
- sail to the mainland and find the ports, with the chart drawing the coast in as they see it;
- moor at a port, walk the town, and put goods in the port warehouse;
- log out, come back the next day, and find their ships, goods and chart where they left them.

**Gate:** Rod and at least one friend play a 45-minute session on the dedicated server. Between them they must:
- play the prologue from the Wreckfall beach to the first port, each with their own objective line;
- sail between all the ports, and find each one from the chart and the coast;
- moor, walk the towns, use the warehouse and the inn;
- restart the server, rejoin, and find their ships, cargo, warehouse goods and chart as they left them.

It must feel like the start of a world worth trading across (Phase 6).

**Out of scope:**
- trade goods, markets and prices (Phase 6);
- careers, jobs, skills, quests and discoveries (Phase 7);
- life skills beyond Phase 3 gathering, workers and nodes (Phase 8);
- shipyards, new ships and upgrades (Phase 9);
- guilds and territory (Phase 10);
- NPC townsfolk beyond static service counters;
- accounts and logins (players are still known by name);
- more than one region and more than one server;
- final art.

Note ideas in `docs/Phase5_Ideas.md` and don't build them.

**Unchanged:**
- Ships stay kinematic.
- Phase 1–4 systems keep their rules and tuning, except island drift and sinking, which are switched off.
- Mutual-flag PvP stays, with a safe zone in harbours (§1.6).
- `L_SailTest` and `L_SailTest_MP` keep working.

---

## 1. Key design decisions

1. **A fixed world.** Islands and coasts never move. Drift and sinking are switched off in data (`DriftFactor` 0, `bSinks` false on every island data asset). The drift and tremor code stays but is unused. It can be deleted later if nothing needs it.
2. **One World Partition map, `L_World`.**
   - It holds the first region (§3): about **12 × 12 km** of sea, with a continent coast along one side.
   - The coast is a **Landscape**, with the Water plugin ocean and a water zone over the whole map. Small islands stay static meshes (`ATBIsland`).
   - World Partition streams it on clients. The server loads the cells around every player.
   - Large World Coordinates are already on, so later regions can extend the same map.
3. **Charting reveals a fixed map.**
   - The chart shows a pre-drawn region map (a parchment texture made from the level) that starts hidden.
   - Seeing the coast reveals it in cells of `ChartCellSize` (≈ 250 m) within sight range, or spyglass range through the spyglass.
   - Ports and islands get a marker once sighted.
   - Markers no longer go stale; there is no "last seen".
   - The course line and helm compass tick stay.
4. **Ports are places with services, not NPCs.** Each port (`DA_Port_*`) is:
   - a harbour with berths;
   - a greybox town to walk, with service counters (interact prompts);
   - in Phase 5: the **harbour master** (berth and port of call), the **warehouse** (per-player storage), and the **inn** (sets your respawn point).
   - Market, shipyard and guild-hall counters are placed but closed: "Opens soon". They mark where Phases 6, 7 and 9 plug in.
5. **Mooring.** At a berth, an owner (or crew) at the helm, slow enough, gets "Hold E Moor". The ship is warped smoothly into the berth and held there. It doesn't drift and can't be pushed. Unmooring puts it back under sail with sails furled. A moored ship can't be harmed while in the harbour.
6. **Harbours are safe.** Inside a port's `SafeRadius`, no player harm happens even with both flags up: cannon fire does no damage to player ships, and there's no grappling or helm-taking. The HUD shows "Safe harbour". AI ships don't enter harbours.
7. **Saving (persistence) starts here.** The direction needs it: ports, warehouses and, later, offline workers mean nothing if a server restart wipes them.
   - The dedicated server saves to disk every `AutosaveInterval` (≈ 60 s) and on shutdown, and loads on start.
   - **Per player** (keyed by name, as the Phase 4 reconnect is): position (or the inn if they were at sea in a ship that no longer exists), vitals, inventory, chart reveal, respawn point, warehouse contents per port, owned ships.
   - **Per ship:** class, owner, crew list, position or berth, hull HP, sails, anchor state, cargo.
   - **Per world:** camp pieces players built, and depleted resource nodes with their regrow timers.
   - The save format is versioned. It is a `USaveGame` per player and one for the world, under `Saved/SaveGames/World_<map>/`.
   - **Offline ships stay in the world.** A ship whose owner is offline is moored, anchored, or else left where it was. It stays solid and can't be harmed, so other players don't sink it while its owner sleeps. This rule can be revisited for open-sea PvP later.
   - Accounts and logins are still out. Anyone can join with any name, which is fine for friend tests, and the Phase 4 name rules apply.
8. **The prologue runs per player in multiplayer.**
   - The prologue director moves from one per world to one per player.
   - A new name, with no save, wakes on Wreckfall and gets the objective line. A returning player skips it.
   - Steps that depended on single-player (the end card pausing the game) become per player and don't pause.
   - The new ending: "Reach the port of <first port>". The end card shows when you moor there.
   - Wreckfall doesn't sink (Rod, 2026-12-05). The tremor steps are removed.
9. **Port names, region names and the coast's shape are placeholders.** The region is "Region 1" and the ports are "Port A/B/C" until Rod names them. Names come from data, so renaming is a data edit.

---

## 2. Architecture (new and changed classes)

| Class | Type | Responsibility |
|---|---|---|
| `UTBPortData` | `UPrimaryDataAsset` | Port name, region, `SafeRadius`, services (enum list), the chart icon. `DA_Port_A/B/C`. |
| `ATBPort` | `AActor` | Placed per port: the data, the harbour volume (safe zone), berth points, a spawn point at the inn. Replicated (name, safe zone). |
| `UTBBerthComponent` | `USceneComponent` | A berth: its size class, occupied by which ship (replicated), mooring transform. |
| `UTBMooringComponent` | `UActorComponent` on `ATBShip` | "Hold E Moor" / "Unmoor" from the helm; warps into the berth over `MooringTime`; holds the ship; replicated moored state. Server calls `ServerMoor`, `ServerUnmoor`. |
| `UTBServiceCounterComponent` | `UTBInteractableComponent` | A counter in town: its service type, its port, and what interacting does (opens the warehouse, sets the inn, or shows "Opens soon"). |
| `UTBWarehouseWidget` | UMG (C++ built, KF14) | Two columns, carried and stored. Click to move a stack. Server call `ServerMoveToWarehouse(Port, Resource, Count)` and back. |
| `ATBPlayerState` (changed) | | Chart reveal bitset (replicated to its owner); warehouse contents per port; respawn port; prologue step. |
| `UTBChartSubsystem` (changed) | | Reveals cells within sight and spyglass range; reports new cells to the server in batches; no drift or stale markers. |
| `UTBChartWidget` (changed) | | Draws the region map texture with the reveal mask, port and island markers, course line. |
| `UTBPersistenceSubsystem` | `UGameInstanceSubsystem` (server) | Loads on start, autosaves, saves on shutdown; versioned save structs; restores players by name on login (with the Phase 4 reconnect path) and the world (ships, camp pieces, nodes). |
| `UTBPlayerSave`, `UTBWorldSave` | `USaveGame` | The saved data (§1.7). |
| `ATBPrologueDirector` (changed) | | One per player, owned by their player state; runs in standalone and multiplayer; skips tremor steps; the end step is "moor at the first port". |
| `ATBGameMode` (changed) | | New players start on the Wreckfall beach; returning players are restored by the persistence subsystem; respawn at the inn if one is set. |
| `UTBPvP` (changed) | | The harm checks also refuse harm inside any port's safe zone. |
| `ATBIsland` / `UTBIslandData` (changed data only) | | `DriftFactor` 0 and `bSinks` false everywhere. |

New server calls: `ServerMoor`, `ServerUnmoor`, `ServerUseCounter`, `ServerMoveToWarehouse`, `ServerMoveFromWarehouse`, `ServerRevealCells`.

---

## 3. The world (`L_World`, region 1)

Rough layout (placeholder; Rod's world sketch replaces it):

- **The continent coast** along the east side of the map: about 12 km of coastline with headlands, two bays and a river mouth. It's a Landscape about 12 × 4 km, with cliffs, beaches and low hills, greybox-textured with the Phase 3 CC0 sand, rock and grass materials.
- **Port A, the first port**, in the sheltered southern bay, about 4 km from Wreckfall. It's the end of the prologue: a harbour master, a warehouse, an inn, and closed counters for the market, shipyard and three guild halls (trade, adventure, navy).
- **Port B** on the northern headland, about 6 km from A along the coast, with a harbour master, warehouse and inn.
- **Port C** on an island 3 km offshore of the bay, a smaller fishing harbour with a harbour master and warehouse.
- **Wreckfall** about 4 km west of Port A, with the wreck on its reef and the Phase 3 resource nodes. It doesn't sink.
- **The Tidewright isle** 1.2 km from Wreckfall, as in Phase 3, with the Free Captains sloop at anchor.
- **Open sea** to the west, the edge of the region, with an invisible boundary at the map's edge that turns ships ("Uncharted waters: turn back"). The boundary is a later region's border.
- **AI ships:** two patrol between the ports and Wreckfall's waters. They never enter harbours.

**Scale:** a sloop at a good reach (≈ 8–10 m/s) makes Port A to Port B in about 10–12 minutes, and Wreckfall to Port A in about 7–8 minutes. A raft takes about 2.5 times as long.

**Towns:** each is greybox. Port A has about 12–20 building blocks, a quay with 6 berths (2 large, 4 small), streets and a square, the counters inside or on the front of buildings, and a few lamp posts. Ports B and C are smaller, with 3–4 berths each. Interiors are simple boxes with a counter. Each town follows the KF sheets' palette, with no final art.

---

## 4. Ports and services

| Service | Phase 5 behaviour |
|---|---|
| Harbour master | "Hold E Talk": your port of call is set, and it lists your ships moored here. If your berth is taken, it points you to a free berth. |
| Warehouse | Per player, per port, unlimited stacks (capacity comes later). Moving goods needs you at the counter. Warehouses are separate: goods left at Port A can't be taken out at Port B. |
| Inn | Sets your respawn point (dying, or logging in when your saved spot is gone, puts you here). Rumours and crew hiring arrive in Phase 7. |
| Market, shipyard, trade/adventure/navy guilds | "Opens soon". |

- **Respawn order:** the inn if set, else your home ship, else the Wreckfall lean-to or beach (as Phase 3 had it).
- **Safe harbour:** entering the zone shows "Safe harbour - <port>". Leaving it shows "Open sea". Flags can be raised and lowered inside, but harm is refused.

---

## 5. Mooring

- **To moor:** at the helm within `MooringRange` (≈ 40 m) of a free berth of the right size, below `MooringMaxSpeed` (≈ 3 m/s): "Hold E Moor at berth n". The ship eases into the berth over `MooringTime` (≈ 4 s), with sails furled.
- **Moored:** the ship is held to the berth and stays level apart from a small wave bob, so walking on and off is easy. A gangway is placed from the ship's side to the quay.
- **To unmoor:** at the helm, "Hold E Cast off". The ship is pushed `CastOffDistance` (≈ 15 m) clear of the berth, with sails furled.
- **Berths are by size:** small (raft, sloop) and large (Phase 9 ships). A ship stays moored when its owner logs out.
- A moored ship can be boarded on foot by anyone. Only its owner and crew can take the helm, and the safe harbour covers the rest.

---

## 6. Charting

- **The region map** is a parchment texture of `L_World` (an orthographic capture from above, painted down to KF14 chart style: coast lines, hatching, depth tints). It's generated once by an editor script and regenerated when the coast changes.
- **The reveal grid:** the region is split into `ChartCellSize` (≈ 250 m) cells, about 48 × 48, stored as a bitset per player (≈ 290 bytes).
  - A cell is revealed when any part of it is within `SightRange` (≈ 800 m) in view, or `SpyglassRange` (≈ 3 km) while looking through the spyglass.
  - A port or island marker shows once its cell is revealed.
- **The chart widget:** unrevealed cells are blank parchment; revealed ones show the map. Your ship and yourself show exactly. The course line stays. The current arrow stays.
- Reveal is saved per player.

---

## 7. Saving

- **When:** every `AutosaveInterval` (60 s), on shutdown, and when a player leaves (their player save).
- **Where:** `Saved/SaveGames/World_L_World/` on the server: `World.sav`, plus `Player_<name>.sav` per player.
- **What:** see §1.7. Ships and camp pieces are saved by class and transform; positions relative to an island or berth are saved relative.
- **Restoring a player:** on login by name, after the Phase 4 grace check (an away character is resumed as now). Otherwise the save is loaded: a body is spawned at the saved position if it's still safe (on a deck that still exists, or on land), else at the inn, and the inventory and chart are restored.
- **Restoring the world:** on server start, the saved ships, camp pieces and depleted nodes are placed before players can join.
- **Version:** each save has a version number. A save from an older version is upgraded where possible, otherwise refused with a log line (never silently wiped).
- **Console:** `tb.Save` (save now), `tb.WipeSave <name|world>` (development only, server).
- **Standalone** (the editor's single-player) doesn't save, so tests start clean. A command-line switch `-tbsave` turns saving on for standalone tests.

---

## 8. The prologue in the new world

The steps follow Phase 3, with these changes:
- the tremors and the line "The island is sinking" are removed;
- step 11 becomes "Sail for the teal light", as before. Taking the Free Captains sloop still works, and so does sailing on by raft;
- the new step 12 is "Find the mainland": sight the continent coast;
- the new step 13 is "Moor at Port A", which completes the prologue. The end card ("End of prologue", time played, ship you arrived in) is per player and doesn't pause.

Each player has their own objective line in multiplayer. Two new players on the beach each see their own steps. Gathering, building and salvage are shared world state, so one player's fire pit doesn't complete another's step. The step checks look at that player's own actions and pieces.

---

## 9. Tuning data

New in `UTBPortData`, `UTBMooringComponent`, `UTBNetSettings` or `UTBWorldSettings` (a new developer settings class):
`SafeRadius`, `MooringRange`, `MooringMaxSpeed`, `MooringTime`, `CastOffDistance`, `ChartCellSize`, `AutosaveInterval`, `SaveVersion`, `RegionBoundsMargin`, `BoundaryTurnStrength`.

---

## 10. HUD (check KF14 first)

- The safe-harbour and open-sea notices in the notice line.
- The port name on entering a harbour (a brief title, as island names show today).
- Interact prompts for berths and counters.
- The warehouse plate (KF14 parchment and brass).
- The chart: the reveal mask and port markers.
- The objective line, per player.

---

## 11. Input

No new actions. Mooring, counters and the warehouse use Interact (E, hold where marked). The chart stays on M.

---

## 12. Task list (do in order; one commit per task)

- [ ] T1 Fixed islands and the world settings:
  - drift and sinking off in all island data; tremor steps out of `DA_Prologue`;
  - `UTBWorldSettings`;
  - check that L_Wreckfall and L_Wreckfall_MP still play.
- [ ] T2 `L_World`, part one:
  - a World Partition map with the Water plugin ocean, a water zone and the golden-hour lighting;
  - the continent coast Landscape (greybox shape, CC0 materials);
  - Wreckfall, the Tidewright isle and the wreck moved in; the region boundary.
  - Check: sail a sloop from Wreckfall to the coast. Ships ground on the landscape shelf, anchoring works on it, characters walk from beach to hill, and the dedicated server streams it for two clients far apart.
- [ ] **CP1: stop. Rod sails the region and walks the coast (scale, look, performance).**
- [ ] T3 Ports and mooring:
  - `UTBPortData`, `ATBPort`, berths, `UTBMooringComponent`;
  - the safe harbour in the PvP checks;
  - Port A's greybox town and quay; Ports B and C (smaller).
- [ ] T4 Services:
  - counters, harbour master, inn (respawn), warehouse (widget, server calls);
  - closed counters for later services.
- [ ] **CP2: stop. Rod moors at each port, walks the towns and uses the warehouse and inn.**
- [ ] T5 Charting:
  - the region map texture (editor script);
  - the reveal grid and the chart widget changes;
  - port and island markers.
- [ ] T6 Saving, part one: the persistence subsystem; player saves (position, vitals, inventory, chart, inn, warehouses); restore on login; console commands.
- [ ] T7 Saving, part two: the world save (ships with cargo and berth or anchor state, camp pieces, nodes); restore on server start; offline ships protected; save versioning.
- [ ] **CP3: stop. Rod plays, restarts the dedicated server, rejoins and checks everything is where he left it.**
- [ ] T8 The prologue per player: the director per player state; the new end steps; the end card per player; two new players at once.
- [ ] T9 Edge cases:
  - a ship moored when its owner's save is gone;
  - two ships wanting one berth;
  - logging out at sea in a crewmate's ship;
  - the server crashing mid-save (write to a temp file, then swap);
  - region boundary at speed;
  - a player renaming (a new name is a new player).
- [ ] **GATE: stop. Rod and at least one friend play 45 minutes on the dedicated server (§ Goal).**

---

## 13. Risks

| Risk | Where | Plan |
|---|---|---|
| World Partition with the Water plugin ocean and a dedicated server | T2 | Prove it at T2 before building ports; fall back to a single always-loaded map for region 1 if streaming fights the water |
| The kinematic ship grounding and anchoring on landscape (they were built for island meshes) | T2 | Test at T2; the grounding trace may need the landscape's collision channel |
| Ships and characters on decks across streaming-cell borders | T2 | A player's ship is a streaming source; check walking a deck across a border |
| Restoring characters onto moving decks from a save | T6/T7 | Save deck-relative positions; if the ship is gone, use the inn |
| Save corruption or version drift | T7/T9 | Temp file then swap; versioned saves; never auto-wipe |
| Scope creep into trade, careers, shipyards | all | `docs/Phase5_Ideas.md` |
| Region size feels too big or too small | CP1 | Tuning: move the ports, not the ships' speed |

---

## 14. Decisions for Rod

1. **Saving in Phase 5.** The direction needs it, and the spec puts it here.
   - **(recommended)** Yes, in Phase 5 (T6, T7).
   - Or: postpone saving to Phase 6, and the gate drops the restart check.
2. **Offline ships.** A ship left by a logged-out owner:
   - **(recommended)** stays in the world, solid and unharmable, until its owner returns;
   - or is stored away (it disappears and comes back with its owner);
   - or stays and can be sunk (risky with friends in other time zones).
3. **Region size.** About 12 × 12 km with 3 ports (§3).
   - **(recommended)** Yes; tune at CP1.
   - Or: smaller (8 × 8 km, 2 ports) to get to Phase 6 faster.
4. **The prologue in multiplayer.**
   - **(recommended)** Per player in multiplayer, as §8.
   - Or: it stays single-player only, and multiplayer new players start at Port A.
5. **Names.** Port, region and world names are placeholders until Rod sends them; send them anytime, and they're a data edit.
