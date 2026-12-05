# Tidebound — project guide for Claude Code

Tidebound is an open-world Age-of-Sail survival MMO built in **Unreal Engine 5 (C++)** by a solo developer (Rod).
Players sail a fixed open ocean with continents and port towns, follow three careers (trade, adventure, navy), work life skills and fight in real-time ship combat.
**Direction v2 (approved 2026-12-05): `docs/Direction_v2.md`.** Inspired by Uncharted Waters Online and Black Desert Online mechanics, in our own world: no names, maps or content from them. No drifting or sinking islands.

## Current phase

**Phases 1–3: done** (Phase 3 gate passed 2026-12-04). Specs: `docs/Phase1_Spec.md`, `docs/Phase2_Spec.md`, `docs/Phase3_Spec.md`.

**Phase 4 — Multiplayer test** (spec approved 2026-12-04). Full spec: `docs/Phase4_Spec.md`. Work its task list in order.
Saves, accounts, economy, ports, crew NPCs and melee are out of scope for Phase 4 even if they seem easy.

## Roadmap (for context only)

0. Foundations — project, source control, art bible (done except project setup)
1. Sailing + broadsides — gate: 10 minutes of sailing and shooting is fun (passed)
2. Walkable decks + boarding — gate: walk a moving ship and board another (passed)
3. Wreckfall vertical slice — 30-minute prologue: survival, charting, anchoring, tier-1 camp (passed)
4. **Multiplayer test** — 2–8 players, dedicated server, mutual-flag PvP ← current
5. Fixed world + first port towns — drift and sinking off, a continent coast, docking, towns on foot, the prologue ends at a port
6. Trade — goods, markets, supply and prices, the trade career, cargo, the distance bonus, bargaining
7. Careers + adventure — the three careers' storylines and ships, guild quests, discoveries, fame, skills, crew hiring (careers come from data; more are added later)
8. Life skills + workers — gathering, processing, cooking, crafting, nodes and workers that keep working offline
9. Shipbuilding + fleets — shipyards, ship parts and upgrades (which can fail), fleets
10. Guilds + territory — guild ports, investment, node claims, sieges, seasons

## Locked design decisions

- Combat: real-time, hand-aimed broadsides (not stat-driven).
- Players will walk ship decks and board in first/third person (Phase 2) → ships must be stable moving bases.
- One large world shard; server-authoritative simulation (Phase 4).
- **Ships move kinematically**, not with rigid-body physics. A custom movement component samples wave height and integrates speed/turn from sail and rudder. Do not switch to physics-simulated ships without asking Rod.

## Code conventions

- C++ module: `Tidebound`. Class prefix `TB` (`ATBShip`, `UTBSailComponent`).
- Gameplay logic in C++; per-ship variants as Blueprint children (`BP_Ship_Sloop`) and data assets (`DA_Ship_Sloop`).
- Every tuning number is a `UPROPERTY(EditAnywhere)` on a component or in `UTBShipData` — never hard-coded.
- Input goes through **commands** on components (`SetSailLevel`, `SetRudder`, `FireSide`) so the AI and, later, network RPCs use the same path.
- Only the authority writes ship state (`HasAuthority()` checks), even though Phase 1 is single-player.
- Enhanced Input for all controls.
- Content lives under `Content/Tidebound/` (`Ships`, `Environment`, `Core`, `UI`, `Art/Concept`). Asset prefixes: `BP_`, `SM_`, `M_`, `MI_`, `T_`, `DA_`, `IA_`, `IMC_`, `NS_`, `WBP_`.

## How to work

- Check the engine version in `Tidebound.uproject` (`EngineAssociation`) before using engine APIs.
- **Never guess an engine API.** Look it up in the engine source or headers first — especially the Water plugin's surface/wave-height query, which differs between versions.
- Build after every task. Fix all compile errors and warnings you introduced before moving on.
- One git commit per task, with a clear message. Never commit `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`.
- At each **Checkpoint** in the spec, stop and ask Rod to playtest. Don't continue until he says it feels right.
- If the unreal-mcp tools are available, use them to create assets, place actors and set properties in the editor; otherwise list the editor steps for Rod.
- Keep changes small and reversible. If a spec item turns out to be wrong or impossible, say so and propose an alternative instead of silently changing the design.

## Art direction (short)

Painterly stylized realism. Golden-hour warm light, teal water and shadows. Teal glow = Tidewright magic only; violet = the Drowned Choir.
The full concept-art set (KF01–KF14) lives outside the repo at `../ConceptArt`. Before modeling, texturing, lighting, or making UI, check the relevant sheet in the **Concept art reference index** in `docs/Asset_Sourcing.md`; match `TB_KF01_master.png` as the master style, and do not copy the listed deviations.
Playable maps still use greybox meshes — no final art until Dreke says otherwise.

## Asset sourcing

Free assets or ones we create only — never paid, subscribed, or trialled. Full instructions: `docs/Asset_Sourcing.md`. Log every sourced asset in `docs/Asset_Licenses.md`. Do not let art sourcing derail the current phase; keep playable meshes greybox until Dreke says otherwise.
Concept art for style, ships, factions, materials, lighting, and HUD is indexed in `docs/Asset_Sourcing.md` under **Concept art reference index** (files at `../ConceptArt`, not in the repo).

## Art status: everything generated is placeholder

All assets in `GeneratedAssets\` and anything made with Tripo or AI image tools are placeholder or test art, not final. Do not label them final, do not lock in the art direction from them, and do not build final-art-dependent systems around them. Keep them easy to swap: use soft references or data assets where practical, and name or folder them as placeholder (for example under `/Game/Placeholder/`, or with a note on the asset). Only Dreke can promote an asset to final. Record any promotion in `docs/Asset_Licenses.md` or the list in `docs/Art_Status.md`.

## Making 3D models

When Dreke wants more props (including when Grok Bot usage has run out), follow `docs/Tripo_Pipeline.md`. Dreke generates in Tripo Studio on his paid Pro plan; Claude never uses the Tripo API, a paid key, or the tripo MCP. Claude then decimates, imports, and logs the license as in that doc. The default Image-to-3D recipe is **H3.5 Preview** at about **45 credits** (single Image mode, 2K PBR, Remove Lighting on, Ultra Mesh off, Generate in Parts off, one variant) — not the older H3.1 / 30-credit settings. See that doc for the full recipe, costs, and lessons (do not use Generate in Parts, do not bake HD textures onto Smart Mesh, use Unreal's free animations instead of Tripo Animate).
