# Props plan (Direction v2, Phases 5–9)

Draft, 2026-12-05. Everything here is **placeholder art** (`docs/Art_Status.md`). Greybox collision stays under every model, so swapping art never changes gameplay.

**Style:** match `TB_KF01_master.png`. Use these sheets:
- **KF05** (Port Meridian) for towns and docks: timber docks on piles, steep-roofed half-timbered houses on stone ground floors, slate-blue roofs, a stone lighthouse on a rocky point, barrels and crates on the quay;
- **KF09** for deck and cargo props;
- **KF07** for flags and colours;
- **KF11** for materials.

## How each kind of asset gets made

| Kind | How | Why |
|---|---|---|
| **Small and medium props** (barrels, crates, bollards, lamps, signs, stalls) | Tripo Image-to-3D (`docs/Tripo_Pipeline.md`, H3.5 Preview, about 45 credits each); Claude decimates and imports | One object per generation is what Tripo does well |
| **Whole buildings** (a house, the inn, the lighthouse) | Tripo, one building per generation, used as a shell; the walk-in interior is a greybox room behind the door | Fast and on-style; interiors stay simple until final art |
| **Dock and quay kit** (plank sections, piles, stairs) | Tripo pieces cut to a 4 m grid, or built in Blender by Claude from simple boxes with KF11 planks | Pieces must snap together along a quay |
| **Ground materials** (cobbles, dirt path, cliff rock, timber planks) | Free CC0 textures (Poly Haven, AmbientCG), painted toward KF11, as in Phase 3 | Tileable surfaces, not models |
| **Trees and bushes** | Tripo (a few variants), or free CC0 foliage, scattered with the landscape foliage tool | Rod to choose; see the questions at the end |
| **Flags and pennants** | Flat cloth meshes with KF07 textures painted by Claude | No model needed |

**Size rule:** 1 uu = 1 cm. Check against the sloop deck (about 12 × 3.6 m) and the character (1.8 m).

---

## Tier 1: Phase 5 (ports and the coast). Needed from Phase 5 T3.

### Docks and harbour (all three ports)

| # | Prop | Size (m) | Reference | Notes |
|---|---|---|---|---|
| 1 | Dock section (planks on piles) | 4 × 4 × 2.5 | KF05 foreground | Snaps on a 4 m grid. Weathered planks. |
| 2 | Dock pile (single, tall) | 0.4 × 0.4 × 5 | KF05 | Under docks and as mooring posts at berths. |
| 3 | Dock stairs to water | 1.2 × 3 × 2.5 | KF05 (centre ladder) | Swimmers climb out here. |
| 4 | Mooring bollard | 0.5 × 0.5 × 0.8 | KF05 left front post | Marks each berth; the mooring line ends here. |
| 5 | Gangway | 1 × 4 × 0.3 | none (simple) | Placed between a moored ship and the quay. |
| 6 | Quay wall (stone, 4 m piece) | 4 × 1.5 × 3 | KF05 harbour edge | Port A's stone quay; Ports B and C are timber. |
| 7 | Dock crane (wooden treadwheel) | 4 × 4 × 8 | none (period) | Port A landmark for the cargo trade to come (Phase 6). |
| 8 | Lighthouse | 6 × 6 × 22 | KF05 lighthouse | Port A's point. Seen from far at sea; it helps charting. |
| 9 | Harbour buoy | 1 × 1 × 2 | none | Marks the harbour entrance (safe-harbour edge). |

### Town buildings (shells; interiors are greybox)

| # | Building | Size (m) | Used for | Notes |
|---|---|---|---|---|
| 10 | Harbour master's office | 8 × 6 × 9 | Harbour master counter | On the quay, with a flag pole. |
| 11 | Warehouse | 14 × 8 × 10 | Warehouse counter | Big doors, a hoist beam on the gable. |
| 12 | Inn | 12 × 9 × 11 | Inn counter (respawn) | Hanging tankard sign, warm windows. |
| 13 | Market hall | 12 × 10 × 8 | Market (Phase 6) | Open arcade on the ground floor. |
| 14 | Shipyard shed and slipway | 20 × 10 × 10 | Shipyard (Phase 9) | Open-sided shed over a ramp into the water. |
| 15 | Trade guild hall | 10 × 10 × 12 | Trade career (Phase 7) | Grander; scales and coin motif. |
| 16 | Adventure guild hall | 10 × 10 × 12 | Adventure career | Globe or compass motif. |
| 17 | Navy hall (admiralty office) | 10 × 10 × 12 | Navy career | Stone, cannon at the door. |
| 18 | House A, narrow (2 floors) | 6 × 8 × 10 | Filler | KF05 half-timber, slate-blue roof. |
| 19 | House B, wide (3 floors, jettied) | 9 × 8 × 13 | Filler | KF05 right-hand houses. |
| 20 | House C, fisher's cottage | 6 × 5 × 6 | Port C filler | Single storey, nets on the wall. |
| 21 | Stone town wall section and gate | 8 × 2 × 6 | KF05 upper town | Port A only. |
| 22 | Stone steps (town slope) | 3 × 6 × 3 | KF05 | Port A climbs a hill. |

### Town props

| # | Prop | Size (m) | Notes |
|---|---|---|---|
| 23 | Service counter (wooden) | 2.5 × 0.8 × 1.1 | Inside each service building, where the interact prompt sits. |
| 24 | Hanging shop signs (set of 8 icons on one sheet) | 0.8 × 0.1 × 0.8 each | Anchor (harbour master), crate (warehouse), tankard (inn), scales (market and trade guild), hammer (shipyard), compass (adventure), crossed cannon (navy), fish (Port C). Painted flat boards; one model and 8 textures. |
| 25 | Street lamp post | 0.5 × 0.5 × 3.5 | Lantern on a post; a warm light added in engine. |
| 26 | Market stall (closed, canvas) | 3 × 2 × 2.5 | Phase 6 opens them. |
| 27 | Handcart | 2.5 × 1.2 × 1.2 | Quay dressing. |
| 28 | Notice board | 1.5 × 0.3 × 2.2 | Rumours and quests later (Phase 7). |
| 29 | Barrel stack (3 barrels) | 1.6 × 1 × 1.5 | KF05 quay. A single barrel is the existing water cask. |
| 30 | Cargo crate (plain, stackable) | 1 × 1 × 1 | The existing `SM_Chest` is a chest, not a crate. |
| 31 | Sacks pile (grain/spice) | 1.5 × 1 × 0.8 | Trade goods dressing. |
| 32 | Coiled rope and fishing nets | 1 × 1 × 0.4 | Docks and Port C. |
| 33 | Fish-drying rack | 3 × 1 × 2 | Port C. |
| 34 | Fishing boat (rowing, static) | 5 × 1.6 × 1 | Dressing at Port C; not sailable in Phase 5. |
| 35 | Flag pole with a port flag | 0.3 × 0.3 × 8 | Each port flies its flag (cloth, as in the table above). |

### Ship props still greybox (KF09)

| # | Prop | Size (m) | Notes |
|---|---|---|---|
| 36 | Ship's wheel (helm) on a stand | 1.4 × 0.6 × 1.6 | The sloop's helm is still greybox. |
| 37 | Capstan with walk-around bars | 2.5 × 2.5 × 1.1 | KF09, long even bars (deviation note). |
| 38 | Hanging lantern on a bracket | 0.3 × 0.4 × 0.6 | Deck and stern; a proper stern lantern (KF13 note). |
| 39 | Rigging blocks and belaying pins (set) | small | Deck dressing. |

### Coast and landscape

| # | Item | How | Notes |
|---|---|---|---|
| 40 | Cliff rock set (3 big, 3 small) | Tripo or CC0 scans painted down | The continent coast and headlands. |
| 41 | Trees: coastal pine, broadleaf, palm (2 each) | Tripo or CC0 | Rod to choose (see the questions). |
| 42 | Bushes and grass clumps | CC0 | Foliage tool scatter. |
| 43 | Ground materials: cobbles, dirt path, cliff rock, planks | CC0 textures | Painted toward KF11. Sand, rock and grass from Phase 3 are reused. |

**Tier 1 total:** about **35 Tripo generations** (props 1–39, less the gangway, sign boards and flags done by Claude), about **1,600 credits**. Buildings can share one shell with recolours to save credits (for example, the three guild halls from one building with different signs and trims: about 3 fewer).

---

## Tier 2: Phase 6 (trade)

| # | Prop | Notes |
|---|---|---|
| 44 | Trade goods icons (about 20) | 2D icons for the market and cargo (spice, cloth, wine, timber, iron, fish, salt, sugar, tea, porcelain, furs, ...). Made as icons, not models. |
| 45 | Cargo props per goods family (6) | Bale of cloth, wine cask, timber bundle, ore crate, spice chest, salt sacks: for quays and the ship's hold. |
| 46 | Ship's hold dressing | Stacks that fill as cargo goes in (later). |
| 47 | Market stall (open, with goods) | Stall 26 with its goods showing. |
| 48 | Scales and a coin chest | Market counter dressing. |

## Tier 3: Phases 7–9 (careers, life skills, workers, ships)

| Phase | Props |
|---|---|
| 7 Careers and adventure | Discovery props (ruin markers, relic objects, a few wildlife), guild hall interiors, career NPC captains (characters: the Gilded Charter pipeline) |
| 8 Life skills and workers | Node camps (lumber camp, mine entrance, fishery hut, farm plot), processing stations (sawpit, forge, smokehouse, kitchen), worker characters |
| 9 Shipbuilding and fleets | **Ships**: brig and frigate (KF06 lineup; the biggest jobs), career starting ships, upgrade parts (sail sets, figureheads, plating), the slipway with a hull under construction |

---

## Suggested order

1. **The docks kit** (1–5): mooring is the first Phase 5 port feature.
2. **The three Phase 5 service buildings** (10–12) and the counter and signs (23, 24).
3. **Two or three houses** (18–20) and the lighthouse (8): enough for Port A to read as a town.
4. **Quay dressing** (25, 27, 29–32).
5. **The remaining buildings** (13–17, 21–22) and Port C dressing (33–34).
6. **Ship props** (36–39) whenever there are spare credits.

## Budget (Rod, 2026-12-05)

- **About 1,600 Tripo credits** for Phase 5 props (about 35 generations).
- To fit: the guild halls (15–17) share building shells with different signs and trims, and trees, rocks and foliage (40–42) use free CC0 assets painted toward KF11, not credits. Rod can change either.

- **Real cost (2026-12-05):** about **60 credits** per 3D model (the dock section cost 70; the harbour master and warehouse 60 each). **Spent: 610. Left: about 990, about 16 models.** So Tripo is kept for what needs to look rich: buildings 8, 10–14, 18–19 (one shared hall shell for 15–17), and props 7, 25–27, 29, 31, 36–37. Claude builds the simple ones in Blender with the dock-section wood texture, at no credit cost: 2–6, 21–24, 28, 30, 32–35, 38–39.
- **Done:** #1 dock section (70 credits): `GeneratedAssets/Models/GameReady/SM_DockSection_LOD0/1`, 4 m square, 12k tris. Before import: trim the corner posts flush with the deck.
- **Done:** #10 harbour master's office: `SM_Bld_HarbourMaster_LOD0/1`, 9 m tall, about 6 × 6 m, 20k / 8k tris. It's a solid shell: its counter goes at the front door (outside), or a greybox room is cut in behind the door.
- **Done:** #11 warehouse: `SM_Bld_Warehouse_LOD0/1`, 14 m long, 20k / 8k tris, with its paved apron, barrels and crates. Solid shell, as the harbour master.
- **Done:** #12 inn: `SM_Bld_Inn_LOD0/1`, 11 m tall, 20k / 8k tris. Its sign reads "The Salty Flagon" (baked in); swap for a data-driven sign board later if each port's inn needs its own name.
- **Done:** #8 lighthouse: `SM_Bld_Lighthouse_LOD0/1`, 22 m tall, 15k / 6k tris; the railing and lantern glazing held up.
- **Done:** #13 market hall: `SM_Bld_MarketHall_LOD0/1`, 12 m long, 20k / 8k tris; the arcade stayed open (walk-through, room for Phase 6 stalls underneath).
- **Done:** #14 shipyard shed: `SM_Bld_Shipyard_LOD0/1`, 24 m long, 20k / 8k tris; open-sided with a timber slipway out of the front (about 5 m wide: widen in Blender for Phase 9's bigger hulls).
- **Done:** #18 house A (narrow): `SM_Bld_HouseA_LOD0/1`, 10 m tall, 15k / 6k tris.
- **Done:** #19 house B (wide, 3 floors): `SM_Bld_HouseB_LOD0/1`, 13 m tall, 18k / 7.2k tris.
- **Done:** #15–17 shared guild hall shell: `SM_Bld_GuildHall_LOD0/1`, 12 m tall, 20k / 8k tris. A blank shield plaque over the door takes each career's emblem (a flat sign board on top); trims recoloured per career with a material instance.
- **Text to Image tips:** say "standing directly on flat ground, no platform, no dock, no fence" for buildings; Studio's downloads are WebP, so check the extension (Claude converts them to PNG).
