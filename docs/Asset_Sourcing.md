# Tidebound — asset sourcing (for Claude)

Instructions for finding, licensing, adapting and importing 3D assets and textures into the Tidebound Unreal Engine 5.8 project on RodPc.

**Project root:** `C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\Tidebound`  
**Concept art (visual targets):** the complete set lives **outside this repo** at `C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\ConceptArt\` (from the project root: `..\ConceptArt`). That folder has KF01–KF14 plus `Tidebound_concept_prompts.txt`. Do not copy those PNGs into the repo or commit them unless Dreke asks — they are large binaries. `Content/Tidebound/Art/Concept/` currently has copies of KF01–KF08 only. Treat `..\ConceptArt` as the source of truth. See the Concept art reference index below.  
**License log:** `docs/Asset_Licenses.md` — add a row for every sourced asset before it is imported into `Content/`.

## Scope vs. the current phase

Phase 1 (sailing and broadsides) is **done** (gate passed 2026-12-04). Current work is **Phase 2 — walkable decks and boarding**, which is still **greybox only, no final art** (`docs/Phase2_Spec.md`).

- Do not let asset hunting, downloads, or remakes derail the Phase 2 task list or its playtest gate.
- Keep greybox meshes on the playable ships and in the playtest maps until Dreke says to start replacing them.
- Sourcing, Blender adaptation, and a clean import into `Content/Tidebound/` may happen in parallel. Do not swap new art into the playable levels without asking.
- Characters, crew, and final clothing are out of scope for Phase 2 gameplay. You may still shortlist and prototype character assets offline.

## Hard license rules

**Free assets or ones we create only.**

- Never buy, subscribe, start a trial, or use anything with a price tag.
- Prefer **CC0**. **CC-BY** is allowed only if the author's credit is written into `docs/Asset_Licenses.md`.
- Reject **NC**, **ND**, editorial-only, "free for personal use only", and any license that forbids commercial games or required modifications.
- **CC-BY-SA** (share-alike): do not use without Dreke's approval.
- If a listing is unclear, paid, or "free for a limited time" with strings attached, skip it and say so.
- Dreke must approve before anything is purchased. Nothing should be purchased.
- Never print, log, or commit API tokens. Read `SKETCHFAB_API_TOKEN` from the user environment on RodPc only.

## Art direction (match these)

Painterly stylized realism, Age-of-Sail fantasy, 17th century. Bold readable silhouettes, slightly exaggerated proportions, broad hand-painted textures, weathered sea-worn materials. Golden-hour warm key light, cool teal shadows, light sea haze.

**Palette:** oak brown, brass, sailcloth cream, shallow teal sea, deep sea blue-green, weathered / verdigris stone, navy and gold.

**Magic light (do not mix):** teal glow = Tidewright only (tide-glass crystals, verdigris spiral ruins). Violet bioluminescence = Drowned Choir (whale graveyard). No other glow.

**Factions (flags and trim):**

1. Gilded Charter — deep navy, gold merchant's scale, gold border
2. Ironcrown Admiralty — crimson, iron-grey crown over crossed anchors
3. Ashen Pilgrims — ash-white, ochre spiral sun
4. Free Captains — tar-black, faded orange broken chain, ragged edges

**Canonical references:**

- World / lighting: `TB_KF01_master.png`
- Port Meridian: `TB_KF05_port_meridian.png`
- Ships: `TB_KF06_ship_lineup.png` and `TB_KF06b_ship_of_the_line.png` (hero ships must match these sheets)
- Flags: `TB_KF07_faction_flags.png`
- Tidewright ruins: `TB_KF04_tidewright_ruin_v3.png` (lighting ref: `TB_KF04_lighting_ref.png`)
- Drowned Choir: `TB_KF08_drowned_choir.png`

No text, logos, or modern objects on in-game meshes.

## Concept art reference index

The complete keyframe set is **outside this repo**. Do not copy these PNGs into `Content/` or commit them unless Dreke asks.

- Absolute: `C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\ConceptArt\`
- From the project root: `..\ConceptArt\` (this path resolves)

**Rule:** before modeling, texturing, lighting, or making UI, open the relevant sheet below and work from it. Match `TB_KF01_master.png` as the master style (painterly stylized realism, golden-hour warm key light, cool teal shadows, light sea haze). Do not copy the deviations listed after the file table.

### Files

| File | What it defines |
|---|---|
| `TB_KF01_master.png` | Master style and world/lighting key: a weathered sloop at golden hour sailing past a drifting island of spiral-carved Tidewright ruins with teal tide-glass glow. Bold readable silhouettes, slightly exaggerated proportions, broad hand-painted textures. Use this for overall look. |
| `TB_KF02_meridian_wall.png` | Meridian Wall location and storm mood: a colony fleet on open ocean sailing toward an endless ring of storm clouds and lightning, high-contrast storm light with gold breaking under the squall. Canonical Wall shot. |
| `TB_KF02_meridian_wall_prev_close.png` | Earlier, closer take of the Wall. Not the canonical composition — use `TB_KF02_meridian_wall.png` instead. |
| `TB_KF03_wreckfall.png` | Wreckfall location mood: a castaway camp built from ship wreckage on the beach of a slowly sinking island (lean-to, fire pit, salvaged crates, broken mast). |
| `TB_KF04_lighting_ref.png` | Tidewright ruin lighting study: medium-dark teal interior, not pitch black. Use for how ruin light should read; the canonical space is `TB_KF04_tidewright_ruin_v3.png`. |
| `TB_KF04_tidewright_ruin_v3.png` | Canonical Tidewright ruin interior: spiral-carved verdigris stone, shallow water on the floor, a glowing teal tide-glass crystal as the only magical light. |
| `TB_KF05_port_meridian.png` | Port Meridian location mood: colonial harbor with timber docks on piles, warehouses and steep-roof timber houses, moored ships, and a stone lighthouse on a rocky point, warm late-day light. |
| `TB_KF06_ship_lineup.png` | Ship class design sheet: sloop, brig, frigate, and ship of the line in side profile on parchment, same scale. Use for class silhouettes and relative size. |
| `TB_KF06b_ship_of_the_line.png` | Close design sheet for the ship of the line: three gun-port rows and a tall gilded stern. |
| `TB_KF07_faction_flags.png` | Faction flags and colors: Gilded Charter (deep navy, gold scale, gold border), Ironcrown Admiralty (crimson, iron-grey crown over crossed anchors), Ashen Pilgrims (ash-white, ochre spiral sun), Free Captains (tar-black, faded orange broken chain, ragged edges). Use for flags, sail trim, and clothing accent colors. |
| `TB_KF08_drowned_choir.png` | Drowned Choir location mood: a whale graveyard of barnacled bones in dark water, violet bioluminescence from below, a lone ship with a warm lantern. Violet replaces golden light here; no teal magic. |
| `TB_KF09_deck_props.png` | Deck props sheet: carriage cannon, small bronze swivel cannon on a pintle mount, powder barrels, crates, coiled tarred rope and rigging blocks, lanterns hanging from brackets, ship's wheel, anchor, and a vertical capstan with walk-around bars. Neutral parchment ground, clear silhouettes. |
| `TB_KF10_faction_crew_lineup.png` | Faction crew lineup: a captain and a crew member for each of the four factions, full body, front view, with matching flags and period 17th-century clothing. |
| `TB_KF11_material_swatches.png` | Material swatches: weathered ship planks, painted navy hull wood with gold trim, tarred rope, iron and bronze, clean and worn sailcloth, Tidewright stone with moss and a current spiral, sand, open-sea water, and clear turquoise shallows over a sandy bottom. |
| `TB_KF12_palette_lighting_key.png` | Color palette and lighting key: a thumbnail plus color chips for open sea, Port Meridian, Meridian Wall, Tidewright ruin, and Drowned Choir. Use for per-location palettes and lighting mood. |
| `TB_KF13_weather_time_strip.png` | Weather and time-of-day strip: the same sloop and sea at dawn, noon, golden hour, storm, fog, and night. Use for lighting and sky moods (see deviations for the storm sea). |
| `TB_KF14_hud_ui_mockup.png` | In-game sailing HUD mockup, parchment and engraved-brass style: sail level (furled / half / full), wind indicator, hull health as a period gauge, port and starboard broadside reload, a compass with a wind arrow and correct N/E/S/W, and a minimap with a separate player-ship icon plus a small WIND badge. |
| `Tidebound_concept_prompts.txt` | Source prompts used to generate KF01–KF08, including the shared style block. Useful for wording, not a substitute for the finished sheets. |

### Deviations (do not copy)

- **KF02 prev_close:** discarded closer crop. Use `TB_KF02_meridian_wall.png` for the Wall — open ocean, fleet, and the storm ring, with no invented coastline.
- **KF06 sloop:** the lineup sloop is not true gaff-rigged. Do not copy that rig. Build a correct gaff / fore-and-aft sloop consistent with Age-of-Sail practice and the KF01 sloop silhouette.
- **KF06b:** do not copy the extra bow carving. Keep the three gun-port rows and the tall gilded stern.
- **KF09:** when modeling the capstan, use long, even walk-around push bars (the nearer bars in the sheet look slightly short from perspective). The swivel gun is a small bronze cannon on a pintle/yoke, not a pistol-stock firearm.
- **KF10 faces:** too portrait-realistic. Stylize toward the KF01 world — slightly exaggerated features, bigger noses and jaws, simplified planes, painterly, not photoreal or pore-level skin. Keep the four canon factions, colors, flags, and period clothing.
- **KF11 shallows tile:** a bit more photographic than the neighboring swatches. Still use it for color and for “clear turquoise over a sandy bottom, no shoreline,” but paint toward the hand-painted look.
- **KF12:** the “cool caustic water highlights” chip reads more as a medium green than a bright caustic. Prefer pale cyan-white caustics in-engine. Trust the other chips and the five location thumbnails for lighting moods.
- **KF13 storm waves:** too calm for a squall — do not copy that sea state. The six lighting moods and the repeated sloop are the target; noon mid-sky still leans a bit gold with a faint leftover glow left of the sail (use a clear noon sky instead). Fog is a bit flat. The night lantern is a simple orb, so design a proper stern lantern.
- **KF14:** use the parchment/brass HUD layout, not a modern green-and-red health bar; the hull meter should stay a period instrument. Keep the WIND badge readable even though it is small on the sheet.

## Adaptation bar (every sourced asset)

Nothing goes into the game "as downloaded." Remake or adapt it to the theme:

- Repaint and simplify textures toward a broad hand-painted look; drop photogrammetry noise and pore-level realism.
- Shift colors to the palette above; faction colors only where they belong.
- Exaggerate silhouettes so they read at ship and harbor distances.
- Scale in meters, Unreal units (1 uu = 1 cm). Forward = +X, up = +Z after import. Check against the sloop deck (~12 × 3.6 m, Phase 2 spec).
- Reasonable poly budgets. Hero ships and near-player deck pieces can be heavier; distant buildings and kit pieces stay lighter. Add LODs, or use Nanite where it fits (static buildings, rock, ruin kits — not typically deforming sails, flags, or characters).
- Naming prefixes: `SM_`, `SK_`, `T_`, `M_`, `MI_` (and existing project prefixes `BP_`, `DA_`, `NS_`, `WBP_`, etc.).
- Folders under `Content/Tidebound/` — see layout below.
- Keep raw downloads in `SourceArt/Downloads/<source>/`. Never drop raw zip/glTF dumps into `Content/`.
- Do not commit API tokens or large raw download archives unless Dreke asks.

## Content layout

```
Content/Tidebound/
  Art/Concept/          # keyframes (already present)
  Ships/                # SM_Ship_Sloop, materials; existing data assets stay here
  Environment/          # Port Meridian, docks, lighthouse, fort, islands, ruins
  Characters/           # MetaHuman / MakeHuman exports, clothing
  Audio/
  Core/
  UI/
SourceArt/
  Greybox/              # existing greybox meshes
  Downloads/sketchfab/
  Downloads/fab/
  Downloads/polyhaven/
  Downloads/ambientcg/
  Blender/              # our .blend sources
```

## Source priority

Work down this list. Create it ourselves when that will match the concept art better or faster than adapting a free scan.

### 1. Blender 5.3 — first choice, especially hero ships

- Executable: `C:\Program Files\Blender Foundation\Blender 5.3\blender.exe`
- **Blenderwright MCP:** in Blender, N-panel → blenderwright tab → **Start Server** (port **9876**). Use it to build and export from this machine.
- Model what we can: ships, props, buildings, modular kit pieces, flags.
- Hero ships (sloop, brig, frigate, ship of the line) should be built or heavily rebuilt here so they match `TB_KF06` / `TB_KF06b`.
- Export FBX (or the project's existing pipeline) with applied scale, applied transforms, and sensible origins (keel / waterline for ships, ground contact for buildings).
- **MPFB (MakeHuman)** is the character fallback add-on in this same Blender. If it is missing, tell Dreke rather than guessing an install path mid-task.

### 2. Sketchfab — free downloadable models, CC0 or CC-BY only

Search needs no key. Downloads need the user env var `SKETCHFAB_API_TOKEN` on RodPc. Read it from the environment. Never print or commit it.

```
# Search (no auth required)
GET https://api.sketchfab.com/v3/search?type=models&downloadable=true&license=cc0&q=...
GET https://api.sketchfab.com/v3/search?type=models&downloadable=true&license=by&q=...

# Download (auth required)
GET https://api.sketchfab.com/v3/models/{uid}/download
Header: Authorization: Token <SKETCHFAB_API_TOKEN>
```

- Filter `downloadable=true` and `license=cc0` or `license=by` only. Skip NC, ND, and other variants.
- Use the download endpoint's returned URL; save into `SourceArt/Downloads/sketchfab/<uid>-<slug>/`.
- Log the author and source URL. Credit CC-BY authors in the license log (and in shipping credits later).

### 3. Fab.com — free assets only (including monthly free picks)

No public download API.

1. Shortlist 3–5 **free** assets with Fab links, license note, and why they fit.
2. Dreke signs in with his Epic account and clicks **Add to My Library** himself.
3. Import through UE 5.8's built-in Fab plugin. Do not scrape or automate the website login.
4. Fab Standard License is fine for a commercial game. Still log each asset.
5. If something is paid, a bundle upsell, or only free with a subscription, skip it.

### 4. Poly Haven — CC0, public API, no key

Base: `https://api.polyhaven.com`

Useful calls:

- `GET /assets?t=textures` / `t=models` / `t=hdris`
- `GET /files/{id}` — download URLs by resolution and format
- `GET /info/{id}` — tags and author (still CC0; credit is optional but log it anyway)

Use for weathered wood, stone, rope, sand, rocks and props, and **HDRI skies** (golden hour / sunset / clear coast). Repaint textures toward the hand-painted look; do not use raw photoscans as final materials.

### 5. AmbientCG — CC0 material textures, public API, no key

- Catalog: `GET https://ambientcg.com/api/v2/full_json` (filter with query params such as `type=Material` and a search term).
- Use for planks, metals, sailcloth / fabric, ground, plaster.
- Same adaptation bar as Poly Haven. Prefer 2K or 4K; no need to pull 8K.

### 6. Characters

1. **MetaHuman first.** Free and built into UE 5.8. Build sailors, captains, and faction crews in the editor / MetaHuman Creator.
2. Stylize toward the art: slightly exaggerated proportions, hand-painted-looking materials (not pore-level skin), period 17th-century clothing, faction colors in trim and flags — not modern outfits.
3. **Fallback: MakeHuman via MPFB** in Blender 5.3. Exports are CC0. Rig in Blender and export FBX into `Content/Tidebound/Characters/`.
4. Otherwise, the best-looking free CC0 / CC-BY character models that fit the theme, then stylize them the same way.

Phase 2 gameplay still uses a greybox character. Do not replace `ATBCharacter` with a MetaHuman until Dreke asks.

## Workflow (every asset)

1. **Search** the sources in priority order, with queries tied to the concept art (e.g. "17th century sloop", "timber warehouse", "oak planks").
2. **Shortlist 3–5** options. For each: preview link, source, license, author, and a one-line fit / risk note.
3. **Pick** the one that will match the keyframes after adaptation, not the most realistic scan.
4. **Download** to `SourceArt/Downloads/<source>/...` (or, for Fab, wait until it is in Dreke's library).
5. **Adapt in Blender 5.3:** scale, silhouette, texture repaint / palette, origin, collision-minded shapes, LODs if not using Nanite.
6. **Import** into the correct `Content/Tidebound/...` folder with the naming prefixes above.
7. **Log** a row in `docs/Asset_Licenses.md` the same day.
8. **Style check:** screenshot the asset in-engine next to the relevant concept art (`TB_KFxx`) and show Dreke. Iterate if it does not read as the same world.

## First asset needs

Greybox stays in the playable maps until Dreke says otherwise. This is the order to source or model when art work is approved.

**Ships** (match `TB_KF06` / `TB_KF06b`; Blender first)

- [ ] Sloop (player hero; also used in Phase 2 deck work later)
- [ ] Brig
- [ ] Frigate (one gun deck)
- [ ] Ship of the line (three gun-port rows, tall gilded stern)

**Port Meridian** (`TB_KF05`)

- [ ] Timber docks on piles
- [ ] Warehouses and timber-frame houses with steep roofs
- [ ] Stone fort (cannons)
- [ ] Tall stone lighthouse on a rocky point

**Props**

- [ ] Cargo crates, barrels, ropes / coils, cannon / gun-port pieces

**Tidewright ruin kit** (`TB_KF04`)

- [ ] Verdigris spiral-carved stone modules, shallow-water floors, tide-glass crystal light sources (teal only)

**Flags** (`TB_KF07`)

- [ ] Gilded Charter, Ironcrown Admiralty, Ashen Pilgrims, Free Captains — cloth flags and matching sail trim

**Characters** (prototype only until Dreke asks to replace greybox)

- [ ] One sailor / captain per faction, stylized MetaHuman or MPFB, period clothing

**Sea / sky**

- [ ] Golden-hour HDRI (Poly Haven)
- [ ] Water-adjacent materials: wet wood, sea-worn stone, sand

**Drowned Choir** (`TB_KF08`, later)

- [ ] Barnacle-crusted whale ribs and skulls, coral clusters — desaturated bone, violet under-light only
