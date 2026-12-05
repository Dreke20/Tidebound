# Tidebound: new direction (v2, 2026-12-05)

**Status: approved by Rod, 2026-12-05.** This replaces the old roadmap in `CLAUDE.md` and shapes the Phase 5+ specs.

## Pitch

An open-world Age-of-Sail MMO on a fixed ocean with continents, in the spirit of Uncharted Waters Online (trade, adventure and naval careers between real ports) mixed with Black Desert Online's life skills, workers and guild warfare. It keeps Tidebound's own world, theme and mechanics: golden-hour painterly seas, the Tidewrights and the Drowned Choir, hand-aimed broadsides, walkable decks and boarding.

It is our own world and setting. Mechanics are inspired by those games; no names, maps, art, characters or content are taken from them.

## What changes

| Before | After |
|---|---|
| A drifting sea: islands move and sink, and the chart goes stale | **A fixed world**: one open ocean, continents, island chains and port towns that stay put |
| Charting re-finds moving islands | Charting **reveals** the fixed map: coastlines, ports, routes and discoveries are drawn in as you find them, and stay |
| Survival on a sinking island is the hook | Survival is the **start** (the Wreckfall prologue, on a fixed island off a continent); the long game is careers, trade and guilds |
| Phase 5: economy, guild ports, sieges, seasons | Phase 5+: ports, trade, careers, life skills, workers, shipbuilding, guild territory (roadmap below) |

## What stays

- **Combat**: real-time, hand-aimed broadsides, walkable decks and boarding. This stays a locked decision; ship stats, crew and skills add depth on top of aim, not in place of it.
- Kinematic ships, wind and currents, sail and rudder handling.
- Server-authoritative multiplayer and the dedicated server (Phase 4).
- Mutual-flag PvP, crews and lashing.
- Art direction and factions: teal for the Tidewrights, violet for the Drowned Choir.

## The world

- **Our own continents** (no real-world map), with 4–6 regions, each with its own culture, goods, waters and dangers. The Drowned Choir's waters are a dangerous region at the edge of the map.
- **Port towns** are the hubs. Each has a market, shipyard, guild halls (trade, adventure, navy), an inn (crew, rumours), a bank and storage.
- **Distances are compressed**: crossing the whole map takes about an hour of sailing, and sailing between neighbouring ports takes 3–10 minutes. Time at sea is part of the game (supplies, weather, encounters), as in UWO.
- **Wreckfall** becomes the start: a fixed island near the first continent. The prologue (survive, build a raft, chart, reach the mainland) ends in the first port town.

## Core loops

### UWO-inspired: three careers

Each player levels three tracks at once and picks a job that boosts one track. Each career has its own storyline and its own ships. More jobs and careers come later, so careers, jobs and skills are data assets, not code.

| Career | Loop | Rewards |
|---|---|---|
| **Trade** | Buy goods where they're made and cheap, and sell them far away where they're wanted. Prices move with supply. Players can invest in ports. | Money, trade fame, port influence |
| **Adventure** | Take quests from the adventure guild, follow rumours, find discoveries (ruins, relics, wildlife, sea marks) and report them. | Adventure fame, charts, rare items |
| **Navy** | Pirate hunting, escorts, fleet battles and PvP (mutual flag). | Battle fame, prize goods, ship parts |

- **Skills** are learned at guilds and raised by use (for example navigation, appraisal, bargaining, surveying, gunnery and repair). Higher skills unlock goods, discoveries and ship handling.
- **Crew** are hired at inns. Their number and skill affect sailing speed, reloading and boarding. They also eat supplies.

### BDO-inspired: life skills, workers and guilds

- **Life skills**: gathering, fishing, processing (lumber into planks, ore into iron), cooking (sea provisions), crafting (ship parts, cannon) and trading. Phase 3's resource nodes and camp building are the seed of this.
- **Trade bonuses**: goods sell for more the farther they are carried from where they were bought. A bargaining roll at sale adds a little on top.
- **Workers and nodes**: players claim production nodes (a lumber camp, a mine, a fishery) and hire workers. Workers gather on their own while the player sails, and the output collects in that port's storage. This gives offline progress.
- **Ship upgrades**: ships are built at shipyards from materials. Parts (sails, hull plating, cannon, figureheads) can be upgraded, with a chance to fail that grows at higher levels. The chance stays modest and is never a pay-to-win sink.
- **Guilds and territory**: guilds invest in or claim ports and nodes, and fight scheduled sieges for them. These are the "guild ports and sieges" already planned for Phase 5.

## Revised roadmap

0–3. Done (foundations, sailing and broadsides, decks and boarding, the Wreckfall slice).

4. **Multiplayer test** (current). Finish it: the dedicated server (T8, in progress), T9, and the gate with friends. Any MMO version of this game needs it, and nothing in it depends on drifting islands.

5. **The fixed world and the first port**:
   - turn drift and sinking off everywhere (data only: `DriftFactor` 0, `bSinks` off);
   - a continent coastline plus 2–3 port towns in a World Partition map;
   - charting becomes reveal-the-fixed-map;
   - docking, the town on foot, port storage;
   - the Wreckfall prologue ends at the first port.

6. **Trade**: goods, markets with supply and prices, the trade career and skills, cargo holds, the distance bonus and bargaining. Gate: a trade run between 3 ports is fun and pays.

7. **Adventure and careers**: guild quests, discoveries, rumours, fame, jobs, the skill tracks and crew hiring.

8. **Life skills and production**: gathering and processing, cooking and provisions, crafting ship parts, nodes and workers.

9. **Shipbuilding and fleets**: shipyards, ship classes, parts and upgrades, sailing in a fleet of 2–5 ships, NPC escorts.

10. **Guilds and territory**: guild ports, investment, node claims, scheduled sieges, seasons.

## Technical notes

- A fixed world uses **World Partition**, with continents as landscapes or large meshes, and the existing ocean and wave system.
- **Large World Coordinates** are already on in UE5, so a map hundreds of kilometres across is fine for positions.
- **One shard and many players**: one dedicated-server process can't simulate the whole world with hundreds of players. Plan for one server per sea region with handover at the borders, or a capped population per shard. That is Phase 10+ work. Phases 5–9 run on one server with the Phase 4 player cap.
- Existing systems that carry over unchanged: ships, wind and currents, combat, boarding, crews, nodes, building, the chart, the HUD and the network layer.

## Rod's decisions (2026-12-05)

1. **Careers are the backbone.** Trade, adventure and navy each have their own storyline and their own ships. More jobs and careers will come later, so the career system must take new ones from data without code changes.
2. **Workers keep working offline.**
3. **Ship upgrades can fail.**
4. **Wreckfall does not sink.** Sinking is turned off (`bSinks` off). The prologue keeps survival, the raft and charting, but not the tremors.
