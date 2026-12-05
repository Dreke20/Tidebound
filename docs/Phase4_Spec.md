# Phase 4 spec: Multiplayer test

> **Approved 2026-12-04** (Phase 3 gate passed; Rod confirmed every §14 decision, marked **(decided)**).

**Goal:** 2–8 players in one world on a server they connect to, doing everything Phases 1–3 do:
- sail, aim and fire broadsides;
- walk moving decks, swim, climb, grapple and board;
- survive, gather, build, anchor and chart.

Player-versus-player fighting happens only between players who have both raised their flag.

**Gate:** Rod and at least two friends, each on their own PC over the internet, play a 30-minute session on a dedicated server. They must:
- sail separate ships, then crew one ship together (one steers, others walk the deck and fire);
- board each other's ships while flagged, and be unable to hurt each other while unflagged;
- feel that steering, walking a moving deck and firing are responsive at their real ping;
- see no rubber-banding, ships jumping, or players falling through decks.

It must be solid enough to build the MMO layers (Phase 5) on.

**Out of scope:**
- save games and persistence (a session lasts while the server runs);
- accounts, a login and matchmaking;
- a server browser beyond "join by address";
- anti-cheat beyond server-side validation of commands;
- many shards, seamless travel and hosting services;
- economy, ports, guilds and seasons;
- crew NPCs, melee and hand weapons;
- voice chat;
- final art.

Note ideas in `docs/Phase4_Ideas.md` and don't build them.

**Unchanged:**
- Ships stay kinematic.
- Every gameplay system from Phases 1–3 keeps its rules and tuning.
- Phase 4 makes them work for more than one player; it doesn't redesign them.
- The single-player maps (`L_SailTest`, `L_Wreckfall` with its prologue) must still work in standalone play.

---

## 1. Key design decisions

1. **Server-authoritative, as planned since Phase 1.** Only the server writes game state. Every input already goes through a command on a component (`SetSailLevel`, `SetRudder`, `FireSide`, `PlacePiece`, `LetGoAnchor`, ...). Phase 4 gives each command a server call from the owning client. The server checks it is allowed (range, ownership, flags, cost), runs the command, and replicates the result.
2. **Ships: server simulates, clients smooth.**
   - The server runs `UTBShipMovementComponent` exactly as now.
   - Clients don't run the integrator. They receive a compact ship state at a fixed rate and interpolate it with a short buffer (`ShipNetInterpDelay`, about 100 ms). The state is location, yaw, forward and sideways speed, sail level, rudder, anchor and grounding.
   - Waves are a function of time, so pitch, roll and heave are computed on each client from the synced server time and the same wave sampling. Only the ship's position on the sea is replicated, which keeps the bandwidth small.
   - The helmsman doesn't get client-side prediction. Sails and rudder already take time to answer, so about 100 ms of round trip is hidden inside the ship's own lag. If T2 shows it isn't hidden, predict the helmsman's own ship (§13).
3. **Characters use Unreal's character movement replication.** It predicts the local player and corrects from the server, and it replicates movement relative to a moving base. Ships (and islands) are the base. The base's transform on each client comes from the smoothed ship state, so the deck a client stands on is the same deck its prediction uses. This is the biggest risk in the phase. It gets its own checkpoint (CP1) before anything else is built on it.
4. **Per-player state moves to the player state.** A new `ATBPlayerState` holds:
   - the PvP flag;
   - the chart (islands seen and course; it is per player now);
   - display name and colour.

   The home ship and respawn point stay on the character, replicated to its owner.
5. **Mutual-flag PvP (decided, §14.3).** Each player raises or lowers a flag. Harm between two players needs both flags raised. Harm here means:
   - cannon damage to a ship someone else owns or stands on;
   - grappling and boarding another player's ship;
   - taking its helm.

   AI ships are always fair game. Your own crew can't hurt you. The flag takes `FlagRaiseTime` (10 s) to raise and `FlagLowerTime` (60 s) to lower, and can't be lowered within `FlagCombatLock` (60 s) of harming or being harmed. That stops dropping the flag mid-fight.
6. **Ships have an owner.**
   - A ship you build (the raft), or take by its helm from an AI, is yours. Its owner is a player id on the ship (`OwnerPlayer`).
   - Any player may walk aboard. Only the owner, or players the owner has added as crew, may take the helm.
   - The exception is a flagged-PvP capture: both flagged, and nobody at the helm.
   - Crew is a simple per-ship list. The owner adds crew by looking at a player and pressing a key (decided, §14.4).
7. **Islands move only on the server.** Drift steps and tremors are replicated transforms. "Unwatched" (no player within `DriftFreezeRadius`, not in anyone's spyglass) checks every player.
8. **The prologue stays single-player.** The prologue director runs only in standalone play. The multiplayer map is a sandbox (decided, §14.5):
   - Wreckfall and Tidewright, with the current, the resource nodes, the wreck, one Free Captains sloop and two AI ships.
   - Each joining player wakes on the beach.
   - There is no objective line. The wake fade, survival, building and the rest stay.
9. **Dedicated server (decided, §14.1).**
   - Building a standalone dedicated-server package (`TideboundServer`) needs an engine built from source; the Launcher install can't make one.
   - Until that exists, all development and testing runs in the editor's play mode as clients with the editor running the server. That works with the Launcher engine.
   - The source engine build is task T8, with Rod's permission for the download.
10. **Joining is by address (decided, §14.2).** A minimal front-end:
    - Host (listen server, for quick tests), Join (an IP:port box) and Quit.
    - The dedicated server's address and port are set on its command line. The host forwards the game's UDP port on the router.
    - No Steam or Epic Online Services in Phase 4.

---

## 2. Architecture (new and changed classes)

| Class | Type | Responsibility |
|---|---|---|
| `ATBPlayerState` | `APlayerState` | PvP flag state and timers, chart (seen islands, course), display name and colour. Replicated to all (the flag) or the owner (the chart). |
| `ATBGameMode` (changed) | | Multiplayer start: each joining player wakes on the beach (`bStartOnBeach`). Player spawn points spread along the beach. No prologue unless `PrologueData` is set and the net mode is standalone. |
| `ATBGameState` | `AGameStateBase` | Replicated wind and current state (direction, strength and noise seed) and server time, so clients sample the same wind, current and waves. |
| `ATBShip` (changed) | | Replicates: owner, crew list, helmsman, ship state for smoothing, hull HP, flooding, leaks (for the HUD), sinking state. Server calls for the helm commands. |
| `UTBShipMovementComponent` (changed) | | Server: integrates as now and writes the replicated state. Client: interpolates the state buffer, computes wave pose locally, never sweeps. `ShipNetInterpDelay`, `ShipNetSendRate`. |
| `UTBShipNetState` (struct) | | Packed ship state: location (cm, quantised), yaw, forward/side speed, sail, rudder, flags (anchored, aground, sinking). |
| `ATBCharacter` (changed) | | Server calls for interact (begin/end hold), eat, drink, spyglass sighting, build placement. Replicated vitals and inventory to the owner; health and Wet to all (for nameplates). |
| `ATBShipPlayerController` (changed) | | All "first player controller" uses go (they become "this controller" or "each player"). Client-side widgets, local input only. Server calls for console test commands. |
| `UTBInteractableComponent` (changed) | | The client picks focus as now. The server re-checks range and use on `ServerBeginInteract` / `ServerEndInteract` and times holds itself. |
| `UTBInventoryComponent` (changed) | | Replicated as an array of (resource, count) pairs (a map doesn't replicate). The owner only for characters; everyone nearby for chests (the prompt shows the contents). |
| `UTBVitalsComponent` (changed) | | Decay and damage on the server; values to the owner; Wet and dead to all. |
| `UTBBuildComponent` (changed) | | The ghost is local only. `PlacePiece` becomes a server call, checked again on the server. |
| `ATBCampPiece`, `ATBResourceNode`, satchel (changed) | | Replicated actors (attached to their island). Charges, stored water, chest inventory and flooded state replicated. |
| `UTBAnchorComponent`, `UTBCapstanComponent` (changed) | | Anchor state, rode, island-relative anchor point and weigh progress replicated. |
| `UTBBroadsideComponent` (changed) | | Aim is local, sent as elevation with `ServerFireSide`. Reload state replicated to the owner and crew. |
| `ATBCannonball` (changed) | | Spawned on the server; the start position and velocity are replicated once and each client flies it itself (it's ballistic). Hits and damage only on the server. |
| `UTBChartSubsystem` (changed) | | Per player: each player's sightings and course live in their `ATBPlayerState`. The subsystem works out sightings for the local player and reports new ones to the server. |
| `ATBIsland` (changed) | | Replicated movement (drift steps, tremors). The camera shake goes through each nearby player's `ClientStartCameraShake` (already). |
| `ATBShipAIController` (changed) | | Fire back picks the nearest player ship in arc (not "player 0"). Server only. |
| `UTBFrontEndWidget` (`WBP_FrontEnd`) + `L_FrontEnd` | | Host / Join (IP:port) / Quit. KF14 parchment style. |
| `TideboundServer` target | `Source/TideboundServer.Target.cs` | The dedicated server build (T8, needs the source engine). |

Commands now have a server call:
- **ship:** `SetSailLevel`, `StepSail`, `SetRudder`, `FireSide` (+ elevation), `LetGoAnchor`, `AddWeighProgress`;
- **character:** `BeginInteract`, `EndInteract`, `Eat`, `Drink`, `SetSpyglass` (for the others' view), `PlacePiece`;
- **PvP and crew:** `RaiseFlag`, `LowerFlag`, `AddCrew`, `RemoveCrew`;
- **chart:** `ReportSighting`, `SetCourse`.

Every server call checks the caller may do it before running the command.

---

## 3. Ships over the network

- **Send:** the server writes `UTBShipNetState` each tick and replicates it at `ShipNetSendRate` (20 Hz to start). Relevancy: ships stay relevant to `ShipNetCullDistance` (3 km). That's the spyglass range, so a distant sail can be sighted and charted.
- **Receive:** clients keep a short buffer and show the ship `ShipNetInterpDelay` behind the newest state, interpolating position and yaw. Pitch, roll and heave come from the local wave sampling, which uses the synced server time. A gap longer than `ShipNetExtrapolateMax` (250 ms) holds the last state instead of extrapolating further.
- **Owner's view:** the helmsman sees the same smoothed ship. The HUD (speed, sail, rudder) reads the replicated state, so it matches what everyone sees.
- **Lashing, anchoring and grounding:** these run on the server only and arrive as state. A lashed follower is replicated like any ship.
- **Sinking and respawn:** sinking is a replicated state; each client plays the sink locally from it. A respawned hull is a teleport, with no interpolation across it.
- **Water mask:** the hull water mask (Phase 2) is per client and follows the smoothed hull, unchanged.

## 4. Characters and decks

- Character movement replication with the ship (or island) as the movement base. Its relative location is what replicates.
- **Order:** on clients the ship's smoothed transform is applied before character movement runs each frame (tick ordering, as Phase 2 set up for the server).
- **Taking the helm:** possession moves to the ship on the server, which already happens in single player. The view blend and input contexts run on the owning client after possession arrives.
- **Swimming, wading, climbing and grappling:** custom movement modes must replicate. Swimming is a custom mode, so it needs the movement component's network data extended (saved moves) for its extra state, or the state derived from the location on both sides. T3 chooses after reading the engine's custom-mode replication.
- **Grapple and boarding:** the grapple throw is a server call; the rope and lash are replicated state.
- **Others' view of a player:** their spyglass raise and carried satchel show; nameplates over the head show the name, flag and health (§10).

## 5. Combat

- **Firing:** `FireSide` is a server call with the side and elevation. The server checks the reload and, in PvP, the flags (§7). It then spawns the shot.
- **Cannonballs:** the start and velocity are replicated once; each client flies the ball itself for the visuals (it's ballistic). Only the server's ball does hits.
- **Hits:** hull hits, leaks, flooding, repair and grounding damage run on the server. The hull's HP, flooding, leak list and sinking state replicate. Splashes, splinters and muzzle blasts play on each client from replicated events (a hit or fire event with location).
- **Damage rules** (§7): a shot or grounding at an island always counts. A shot at another player's ship counts only if both flags are up, or if the ship is AI-owned.

## 6. Survival, building and the world

- **Vitals:** decay and damage on the server; the owner sees their values; death, the satchel and respawn on the server. Each player has their own lean-to respawn point.
- **Gathering:** a hold on a resource node is timed on the server. Charges and regrowth are shared: a node one player empties is empty for everyone.
- **Building:** placement is checked again on the server. Camp pieces are shared actors on the island.
  - Tier 1 is per builder (decided, §14.6): a camp counts as your tier 1 if you built its fire pit.
  - Chests are open to everyone (no locks in Phase 4).
- **Islands:** drift and tremors on the server. Anything aboard or on the island rides the replicated transform. Flooding of camp pieces is worked out on the server.
- **Charting:** per player. You chart what you see. A shared fleet chart is a Phase 5 idea.
- **Free Captains and AI ships:** they fire at the nearest player ship in arc and range, not at "player 0".

## 7. Mutual-flag PvP

- **Flag key:** `IA_Flag` (F1 / D-pad left, assumed). It starts raising (`FlagRaiseTime`, 10 s, the HUD shows "Raising flag 7 s") or lowering (`FlagLowerTime`, 60 s). Lowering is refused within `FlagCombatLock` of PvP harm ("Can't strike your colours in a fight").
- **A ship's colours:** a ship flies a flag when its owner's flag is up. A greybox pennant on the masthead goes red when the owner is flagged and white when not. Others can see it through the spyglass.
- **Harm between players needs both flags up:**
  - firing on, or ramming, a ship owned by another player or with them aboard;
  - grappling another player's ship;
  - taking the helm of a ship you don't own and aren't crew on (only if nobody is at it).
- **Unflagged players:** cannonballs from unflagged players pass through the other player's ship without harm (no hit and no splash), so there's nothing to grief with. A grapple at an unflagged ship gives "They fly no colours".
- **Crew and friendly fire:** crew share their owner's side. You can't harm your own crew's ship.
- **AI ships:** always hostile and always fair game, flags or not.
- **Data:** the times are in `UTBPvPSettings` (a data asset, `DA_PvPSettings`).

## 8. Server and joining

- **Front-end:** `L_FrontEnd` with `WBP_FrontEnd`: Host, Join (address box, remembered), Quit, and the player name.
- **Dedicated server:** `TideboundServer` (T8) loads `L_Wreckfall_MP` and listens on the port from its command line. 8 players max (`MaxPlayers`). A `docs/Server.md` page covers starting it and forwarding the port.
- **Disconnect:** the character stays in the world for `DisconnectGraceTime` (60 s). If you were at a helm, you leave it and the ship furls its sails. Reconnecting within the grace time with the same name puts you back in it. After that, it drops a satchel and is removed.
- **Join in progress:** the joining player gets the current world (ships, islands, camp pieces and nodes) and wakes on the beach.

## 9. Tuning data

New tuning lives in data, as before:
- `UTBNetSettings` (`DA_NetSettings`): `ShipNetSendRate`, `ShipNetInterpDelay`, `ShipNetExtrapolateMax`, `ShipNetCullDistance`, `DisconnectGraceTime`, `MaxPlayers`.
- `UTBPvPSettings` (`DA_PvPSettings`): `FlagRaiseTime`, `FlagLowerTime`, `FlagCombatLock`.
- Player spawn spread along the beach: tagged spawn actors in `L_Wreckfall_MP`.

## 10. HUD (check KF14 first)

- **Flag state:** a small pennant by the vitals: white (down), red (up), striped (raising or lowering) with seconds left.
- **Nameplates:** name, a flag mark and a thin health bar over other players' heads. They fade with distance (`NameplateRange`, 50 m) and show through the spyglass at any range.
- **Ship owner:** "Sloop — Rod's (crew: Sam)" in the ship strip when you're aboard someone else's ship.
- **Net notice:** "Connection lost — reconnecting" and "Waiting for server" lines.
- **Debug:** `tb.ShowNet` draws each ship's latest state and its smoothed position, plus the ping.

## 11. Input

- New: `IA_Flag` (F1 / D-pad left), `IA_AddCrew` (G while looking at a player / D-pad right, assumed), `IA_Menu` (Esc / Start: disconnect, quit).
- Every other action is unchanged and still works through commands.

---

## 12. Task list (do in order; one commit per task)

- [x] T1 Net foundations (done 2026-12-04; see the T1 notes below):
  - `ATBPlayerState`, `ATBGameState` (wind, current, server time).
  - Remove every "first player controller" / "player 0" use (12 places, listed in the T1 notes).
  - Multiple players spawn on the beach in `L_Wreckfall_MP` (a copy of `L_Wreckfall`: no prologue, AI ships, spawn points).
  - The editor's play mode with 2–3 clients and a server runs without errors.
  - Check whether the Launcher engine can build the `TideboundServer` target, and report.
- [x] T2 Ships over the network (done 2026-12-04; see the T2 notes below):
  - `UTBShipNetState`, the server send and client smoothing.
  - Server calls for the helm commands, sail, rudder and anchor state.
  - Pitch and roll from local wave sampling on server time.
  - `tb.ShowNet`.
  - Network emulation (100 ms lag, 1% loss) in all tests from here.
- [x] **CHECKPOINT 1: Rod (two editor clients, with lag on) sails two ships side by side and watches the other from the deck.** It must look smooth and feel responsive at the helm.
- [x] T3 Characters on moving decks (done 2026-12-04; see the T3 notes below):
  - movement-base replication on smoothed ships;
  - swimming, wading, climbing and grappling across the network;
  - taking and leaving the helm;
  - boarding a moving ship.
- [x] **CHECKPOINT 2 (passed 2026-12-05): two players walk the same moving ship while a third steers it hard in a seaway, then board a second ship.** No falling through, sliding or rubber-banding.
- [x] T4 Combat over the network (done 2026-12-05; see the T4 notes below):
  - server-checked firing and replicated cannonballs;
  - hits, leaks, flooding, repair, sinking and respawn;
  - effects from events;
  - AI fire back at the nearest player ship.
- [x] T5 Survival and world over the network (done 2026-12-05; see the T5 notes below):
  - inventory, vitals, death and the satchel;
  - gathering, building and camp pieces;
  - island drift and tremors, anchors and the capstan;
  - per-player charting and the spyglass.
- [x] T6 Ownership, crew and the PvP flag (done 2026-12-05; see the T6 notes below):
  - ship owner and crew list;
  - flag rules (§7), the pennant, the flag HUD and nameplates.
- [x] **CHECKPOINT 3 (passed 2026-12-05): Rod and a second player in the editor, flags down, then up.** Shots pass harmlessly while either flag is down, then the ships fight and board.
- [x] T7 Front-end and joining (done 2026-12-05; see the T7 notes below):
  - `L_FrontEnd`, Host / Join by address;
  - disconnect grace and reconnect;
  - join in progress;
  - (added at Rod's request) the Gilded Charter character model on the player.
- [ ] T8 Dedicated server:
  - With Rod's go-ahead to download it, build the UE 5.8 engine from source (§14.1).
  - The `TideboundServer` target; a packaged server and client.
  - `docs/Server.md`; a test on Rod's PC with a second PC on the LAN.
- [ ] T9 Edge cases and load:
  - 8 players (editor clients plus packaged clients): bandwidth and server frame time (`stat net`, `stat unit`);
  - 200 ms ping and 3% loss;
  - leaving while grappled or lashed; dying while at someone else's helm;
  - a ship sinking with players aboard; two players at one capstan;
  - a tremor with players on the island; any remaining tuning numbers into data.
- [ ] **GATE: stop. Rod and at least two friends play 30 minutes on the dedicated server over the internet (§ Goal).**

**T7 notes (2026-12-05):**
- **Front-end:** `L_FrontEnd` (game mode `ATBFrontEndGameMode`) shows `UTBFrontEndWidget`, built in C++ on the KF14 parchment-and-brass plate, so there is no `WBP_FrontEnd`. It has your name, the server address (both remembered in `GameUserSettings.ini`), Host, Join by address, Quit and a status line.
  - Host opens `L_Wreckfall_MP` as a listen server on port 7777. Join takes "host" or "host:port".
  - `L_FrontEnd` is now the game's default map, so the packaged game and any dropped connection land there. `L_Wreckfall_MP` is the server default map. The editor still opens `L_SailTest`.
- **Player name:** the engine always writes the local player's online nickname into the join URL as `Name=`, over the game's own. `UTBLocalPlayer` returns the name typed in the front-end instead, once one has been chosen that run. Started straight in a map (as in editor play), players keep their online nicknames, so editor clients stay distinct.
- **In-game menu:** `IA_Menu` (Esc, gamepad Start) toggles the same plate with Resume, Leave to the front-end, and Quit. The game keeps running underneath. In the editor, Esc ends play, so use a packaged or standalone game to try it.
- **Disconnect grace (`DisconnectGraceTime` 60 s):**
  - When a player drops, their character stays in the world. It keeps their player state, so their flag, colour, chart, ships and crew places, and the flag rules still apply to it. With no one at the controls it still rides the deck.
  - If they were at the helm, they let go of it and the ship furls its sails. The ship used to be destroyed with the leaving player; it no longer is.
  - Rejoining with the same name within the grace gives back that player state and character, along with the inventory. If the character died meanwhile, they wake anew.
  - When the grace runs out, the character drops a satchel with what it carried and goes. Its player state leaves its ships (owner cleared, crew removed) and goes too.
  - `tb.Away` lists the characters waiting.
  - Anyone can claim an away character by its name. That is fine for friends; real accounts are out of scope for Phase 4.
- **Joining and reconnecting:** `UTBGameInstance` runs Host, Join and Leave.
  - When a client's connection drops, the engine returns it to the front-end. There it rejoins the last address up to `ReconnectAttempts` (3) times, `ReconnectDelay` (3 s) apart, with the status line showing "Connection lost - reconnecting".
  - In game, after `ConnectionQuietNotice` (2 s) of silence from the server, the HUD notice line says "Connection lost - reconnecting".
  - A full server (`MaxPlayers`, 8) is refused at login.
  - The engine's connect timeout is 60 s (longer in the editor), so a wrong address sits at "Waiting for server" until then.
- **Join in progress:** replication already sends the current world. A late joiner wakes at a free player start on the beach.
- **Character model (placeholder):** `SK_Char_GildedCharter` with `M_Char_GildedCharter` replaces the greybox body on `BP_TBCharacter`. The greybox still shows if no skeletal mesh is set.
  - Animation comes from the UE5 mannequin's unarmed set (engine template content, copied to `/Game/Characters/Mannequins`), retargeted with auto-generated IK rigs and `RTG_Mannequin_To_GildedCharter` into `Art/Characters/GildedCharter/Anims`.
  - `UTBBodyAnimComponent` plays it with no Anim Blueprint: the idle/walk/run blend space, and the jump and fall after `MinAirTime`. It cuts between clips without blending; placeholder.
  - The capsule still does all collision; the mesh has none.
  - The supplied `_UE` FBX carried a ×100 scale on its root bone, which collapsed every animated pose to a point. It was re-exported from Blender in centimetre units (`SK_Char_GildedCharter_UE5Rig.fbx`).
- **Data:** `UTBNetSettings` gained `DisconnectGraceTime`, `MaxPlayers`, `ConnectionQuietNotice`, `ReconnectAttempts` and `ReconnectDelay`.
- **Tested in the editor:**
  - Dedicated server with 2 clients: both Gilded Charter bodies drew and animated, on each machine.
  - Disconnect and rejoin by name within the grace: same character, player state and colour, with 7 wood back on the owner only.
  - Grace expiry: the body and player state were removed, and a satchel with 7 wood dropped.
  - Late join: a new character on the beach. The joiner saw that satchel and the same island positions.
  - Leaving at a helm under full sail: the sails went to 0, the ship and its ownership stayed, the body rode the deck, and the player got it back on rejoining.
  - Two standalone front-ends: "Rod Test" hosted as Rod_Test, and "Sam" joined by address.
  - The host leaving: Sam's client returned to the front-end and retried the address.

**T6 notes (2026-12-05):**
- **Settings:** the flag timers (raise 10 s, lower 60 s, combat lock 60 s) and the add-crew range (6 m) are developer settings, *Project Settings > Game > Tidebound PvP* (`UTBPvPSettings`), like `UTBNetSettings`, instead of a `DA_PvPSettings` asset: one set of rules for the whole server.
- **Ownership:**
  - The ship replicates `OwnerPlayer`, a `Crew` list and `bAISailed` (set while an AI controller possesses it).
  - Taking the helm of an unowned or AI ship claims it; taking an owned ship's helm against its owner (allowed only when the rules allow harm) is a capture: ownership moves and the crew list clears. A raft a player builds is theirs. When the AI takes a ship back after respawn, its owner clears.
  - Owner and crew may take the helm; anyone else sees "X's helm - not your ship".
  - G adds or removes the player you look at as crew of your ship (the one you stand on, else your nearest).
- **Flag rules (§7):** all in `TBPvP` (`CheckShip`, `MayHarmPlayer`, `NoteShipHarmed`).
  - Your own or crewed ship is never harmed by you; AI ships are always fair game. Otherwise every player involved (the owner and everyone aboard, except allies) and the attacker must fly their colours.
  - F1 raises (10 s) or lowers (60 s) the flag; pressing again mid-change cancels it. Lowering is refused within 60 s of harming or being harmed ("Can't strike your colours in a fight").
  - Cannonballs: the server works out at launch which ships and characters the shot may not harm, and the shot passes through them on the server and every client. Hits, grapple throws and helm captures start the combat lock.
  - Grapples can't be thrown at a protected ship ("They fly no colours").
  - **Ramming:** ships do no damage to each other (only grounding on islands hurts), so there is no ramming rule yet.
  - The helmsman's controller possesses the ship, so the character at the wheel has no player state: the player is found through the ship (`GetCharacterPlayer`, `GetShipCommander`).
  - Hull sweeps ignore characters and cannonballs (a shot passing through a lashed ship had cut the lines as "fouled").
- **HUD (KF14 parchment and brass, `UTBPvPHUDWidget`, no WBP):** the flag plate above the vitals (white, red or striped pennant with the seconds left), nameplates over other players within 50 m, or at any range through the spyglass (name in their colour, flag mark, health bar), and a notice line. A pennant on each ship's masthead is red while its owner's flag flies.
- **Input:** `IA_Flag` (F1, on foot and at the helm) and `IA_AddCrew` (G, on foot). No gamepad buttons: the D-pad left and right are already Eat and Drink.
- **Test commands:** `tb.Flag [0|1] [all]` (instant), `tb.PvPCheck` (logs flags, locks, owners, crew, what each may harm, the helm and grapple prompts), `tb.TakeHelm` (nearest helm through the real checks), `tb.Crew` (toggle the nearest other player), `tb.As <n|other> <cmd>` (run a command as another player), `tb.TeleportAboard free` (only ships with a free helm).
- **Tested** with a dedicated server and 2 clients at 50 ms and 1% loss on `L_Wreckfall_MP`: each player took an AI ship's helm and owned it; lashed together with both flags down, then only one up, a full volley passed through (HP 600 stayed 600) and the lines held; with both up the volley hit (600 → 525) and both got the combat lock; lowering was then refused with the notice. Also checked: the raise and lower timers, the helm refusal, crew add and remove (notices, friendly both ways, "(crew: …)"), the flag plate, a nameplate and the red pennant. Not yet tried in play: a built raft's owner, the grapple prompt, nameplates through the spyglass.

**T5 notes (2026-12-05):**
- **Inventory:** replicates as a list of (resource, count) pairs. Characters send it to their own player only (`bReplicateToOwnerOnly`); chests and satchels send it to everyone, so their prompts show what is inside.
- **Vitals:** decay, damage and death run on the server. Health, Wet and dead go to everyone; Hunger, Thirst, Warmth and in-the-water go to the owner. Eat and Drink are server calls (`ServerEat`, `ServerDrink`).
- **Death:** the server drops the satchel, which everyone sees with its contents (a satchel at sea floats on every machine). The fade goes through `ClientSetCameraFade`. `ClientDied` and `ClientRespawned` close the chart, drop the ghost and the spyglass, and stop and restart the owner's movement. Each player keeps their own lean-to respawn point.
- **Gathering:** the hold is timed on the server, as in T3. A node's charges and yield replicate, so a node one player empties is empty, hidden and without collision for everyone.
- **Building:** the ghost stays local. Placing sends `ServerPlacePiece`, and the server checks the spot, range and cost again. Camp pieces are replicated actors attached to their island; the rain catcher's water and the chest's contents replicate. Tier 1 is per builder: `FindTier1Camp` takes the builder, and only a fire pit they built counts.
- **Islands:** replicated and always relevant. Each drift step or tremor is pushed at once (`ForceNetUpdate`), the tremor rumble plays on every machine, and everything attached or standing on the island follows. Drift still freezes while any player is near or has the island in sight.
- **Anchors and the capstan:** already replicated in T2. The stowed-anchor mesh (added with the 3D models) hides while anchored on every machine.
- **Chart:** per player, in `ATBPlayerState` (sent to its player only). Each client works out its own sightings, unaided or through the spyglass, and reports them (`ServerReportSighting`, at most once a second per island; the server checks the island is within sight range plus `SightingReportSlack`). The server charts the island where it is then. The course line is a server call too. `tb.ChartAll` and `tb.ChartForget` now run on the server for the player who typed them. Marker ages use the synced clock.
- **Spyglass:** `ServerSetSpyglass`, so other players see it raised (for T6 nameplates). Islands in anyone's spyglass don't drift.
- **Tested** with a dedicated server and 2 clients at 50 ms each way and 1% loss on `L_Wreckfall_MP`. Every action below was typed on one client, and its result checked on the server and both clients:
  - give and eat or drink: the owner saw the new counts and vitals, and the other client saw neither;
  - hold-gather a driftwood node to empty: 3 charges, +6 wood, and the node vanished everywhere;
  - place a fire pit and a chest: both were built and attached to Wreckfall everywhere; chest contents showed on both clients;
  - die: the satchel showed everywhere with 8 wood and 1 raw food, the other client saw the death, and the owner respawned ashore walking, with no corrections;
  - a drift step and a tremor: island positions matched on every machine;
  - each player's own chart had Wreckfall, charted through the server.
  - Standalone play (give, vitals, ChartAll) is unchanged.

**T4 notes (2026-12-05):**
- **Firing:** `ServerFireSide(side, elevation)` on the ship. The aim and elevation stay on the helmsman's machine and go with the shot; the server checks it is the helmsman and the side is loaded. Repair is `ServerRepairWorstLeak`. The controller calls `RequestFireSide` / `RequestRepairWorstLeak`, which run at once on the server.
- **Volleys on clients:** the broadside replicates a volley counter, whether it is loaded, and the elevation (to everyone but the helmsman). Clients ripple the same guns for the muzzle flash and boom, without shots, and run the reload timer themselves, snapping to loaded when the server says so. That drives the HUD's reload rows. Reload state goes to everyone, not just the owner and crew: it is two small values.
- **Cannonballs:**
  - Spawned only on the server. The launch (start, velocity, server time) is sent once. Each client flies its own copy, timed like the ships it sees (`ShipNetInterpDelay` behind), so a shot strikes the hull where it looks to. A client's copy never does damage: it stops at what it hits and splashes in the sea itself.
  - When the server's shot ends it is torn off, not destroyed, so each client's copy finishes its own flight instead of vanishing early. Shots are sent as far as ships are (`ShipNetCullDistance`).
  - A point-blank shot that hits on its first frame ends before it is ever sent; there is nothing to see in flight anyway.
- **Hull:** HP, flooding, leaks, the repair and the state (afloat, sinking, sunk) replicate. Each hit reaches clients through an unreliable multicast in hull space, so the splinters and crunch land on the hull as each client sees it. Clients raise the sinking, sunk and respawned events from the state, drop the aim when their ship starts sinking, and turn collision off while it is sunk (collision isn't replicated). The pose while flooding and sinking already came with the ship's net state (T2).
- **AI ships** fire at the nearest player ship in arc and range (done in T1), on the server.
- **Tested** with a dedicated server and 2 clients at 100 ms each way and 1% loss: a lashed pair firing both sides.
  - Every hit reached both clients (HP, leaks, flooding and the hit event within about 0.15 s).
  - Each client's shots landed within about 35 cm of the server's.
  - Each client's volley and reload followed the server's within about 0.12 s.
  - Sinking, sunk (hidden, no collision) and respawn showed on both clients.
  - Standalone firing and hits are unchanged.

**T3 notes (2026-12-04):**
- **Movement on ships:** the engine's character prediction with the ship part as the movement base. Clients send positions in the hull's frame. The server checks them with slack where the two machines can't agree exactly (`UTBCharacterMovementComponent::UseNetSlack`). Within the slack it takes the client's position; outside it, it corrects.
  - **Same ship** (`ShipDeckNetTolerance`, 25 cm): each machine works out pitch and roll itself, so the decks tilt slightly differently. Without slack there were about 1,500 corrections of 3–5 cm a minute on a deck.
  - **Leaving a ship, falling off it** (`OffShipNetTolerance` 400 cm, for `OffShipNetGraceTime` 1.5 s): clients draw ships about 0.1 s in the past, so a falling player is up to a ship's speed times that delay away in the world's frame.
  - **Boarding:** a client that lands on, or steps across onto, a ship's deck while the server still has it in the air or on another ship is taken at its spot on that deck (the same 400 cm), with the client's mode and base. Without this the server pulled a player crossing a gangway back into the sea.
  - **Swimming:** `SwimNetTolerance` 50 cm across the water (moving hulls push swimmers) and `SwimNetHeightTolerance` 100 cm in height.
  - A different movement mode is otherwise always a correction.
- **Saved moves:** sprinting is a compressed flag; the climb's progress is saved and replayed. Swimming and wading are worked out from position on both sides. Water entry uses the calm sea level, so client and server enter on the same move.
- **Climbing** is predicted: the client works out the climb, sends its start and end points (`ServerStartClimb`), and starts at once. The server checks reach and that the points are within `ClimbNetTolerance` of its own.
- **Interacting** (helm, capstan, nets, held actions): `ServerBeginInteract` / `ServerEndInteract`. The server checks reach with `InteractReachSlack` and runs the hold itself. The client shows the hold bar.
- **Replicated:** the ship's helmsman, and lashing (`FTBLashNet`: partner, thrower or follower, side). Clients draw the lines and see the leader change hands.
- **Bodies on proxies:** the body and head meshes hang off the character mesh, not the capsule, so the engine's proxy smoothing moves them (no pops seen).
- **Player starts:** `ChoosePlayerStart` picks a start with no pawn within `PlayerStartClearance` (15 m). The engine's "occupied" check didn't see ships, so two players could get the same start and the second ship failed to spawn.
- **`tb.Muster`:** puts every other player on deck beside you, in a line `MusterSpacing` apart. Use it with `tb.Grapple` to set up Checkpoint 2.
- **Tested** in the editor with a listen server and 2 clients, at 100 ms each way and 1% loss, and again at 150 ms:
  - walking fore and aft on a ship at speed in a hard turn: 0 corrections, no body pops on the walker or the other client;
  - leaving the helm, crossing the gangway to a lashed ship, going overboard, swimming, climbing a net and taking the other ship's helm: 0 corrections in the last runs, apart from the muster teleport;
  - standalone on foot is unchanged.

**T2 notes (2026-12-04):**
- **Ship state:** the movement component sends `FTBShipNetState` at `ShipNetSendRate`: position, yaw, speeds, how far the hull is lowered (flooding and sinking), list and sink pose, grounding, a teleport counter, and whether it can be controlled. The engine's movement replication is off for ships.
- **Client smoothing:**
  - Clients show each ship `ShipNetInterpDelay` behind, interpolating position and yaw. Past the newest state they carry it on for at most `ShipNetExtrapolateMax`.
  - Height, pitch and roll come from the client's own wave sampling (`SampleWaves`, shared with the server). The heel comes from the replicated rudder.
  - A teleport (respawn, refloat, an island step carrying an anchored ship) bumps the counter, so clients snap instead of gliding.
- **Replicated state:** the commanded sail level, the rudder and whether anyone is at the wheel, and the anchor state (anchored, weigh progress, island and point). Clients ease the sail and rudder themselves.
- **Helm commands** are server RPCs on the ship: `ServerSetRudder` (sent only on change), `ServerStepSail`, `ServerSetHelmWeighing` (T held; the server weighs) and `ServerLeaveHelm`. Each is accepted only from the player possessing the ship.
- **Net tuning** is in Project Settings > Game > Tidebound Net (`UTBNetSettings`) instead of a `DA_NetSettings` asset.
- **`tb.ShowNet 1`:** on clients, a red sphere marks the newest server state and a green sphere where the hull is shown, with the buffer size, how old the newest state is, interp or extrapolating, and the ping.
- **`L_SailTest_MP`:** `L_SailTest` with 4 player starts 60 m apart, so each player gets a sloop at its helm.
- **Tested** with a dedicated server and 2 clients, sailing through the RPCs:
  - At ~100 ms round trip and 1% loss, each client showed every moving ship within 1 cm of the server's position 0.1 s earlier (median 0.3 cm).
  - At ~200 ms round trip and 3% loss, the same.
  - Standalone sailing is unchanged.
- **Not yet replicated:** firing, aiming, repairs and the hull's HP and leaks (T4, done); vitals on the HUD (T5, done).

**T1 notes (2026-12-04):**
- The 12 player-0 uses are gone:
  - Test console commands (tb.Give, tb.Vitals, tb.OnFoot, tb.Grapple, tb.TeleportAboard, tb.SpawnTarget, tb.Refloat, tb.SinkStep, tb.DriftStep) now go through `TBTestCommands`. Typed on any machine, they run on the server for the player who typed them (`ATBShipPlayerController::ServerTestCommand`).
  - tb.ChartAll, tb.ChartForget and tb.Objective stay local (the chart moves to the player state in T5; the prologue is standalone only).
  - The AI fires at the nearest player ship in arc and range.
  - Debug drawing, the hull water mask and the prologue use the local player.
- `ATBGameState` keeps a synced clock (the server's time, smoothed on clients) and drives the Water plugin's wave time with it.
  - Wind and current are worked out from their level settings and that clock on every machine, so they aren't sent. This is simpler than the §2 wording ("replicated wind and current state") with the same result.
- `ATBPlayerState` holds a player colour, given on join from `ATBGameMode::PlayerColors`.
- `L_Wreckfall_MP` uses `BP_TBGameMode_MP`: the on-foot character, no prologue, 8 player starts on Wreckfall's west beach and two AI target ships.
  - The sinking island tremors on its own clock there, since no prologue holds it.
- Tested in the editor with a dedicated server and 3 clients. All joined with their own colour and beach start, and the server time and wind matched. A command typed on a client ran on the server.
- Testing gotcha: editor Python runs under the editor's script guard, which makes RPCs run locally. Test RPC paths by typing into the console instead.
- `TideboundServer.Target.cs` added. The Launcher engine refuses it: "Server targets are not currently supported from this engine distribution." The source build is T8.

---

## 13. Risks

| Risk | Check | Fallback |
|---|---|---|
| Characters on a smoothed ship rubber-band: client prediction runs on a deck that is ~100 ms behind the server's | CP1/CP2, with lag on | Predict the ship on clients from its replicated state (run the integrator forward from the last state); or simulate on-foot movement in ship-local space and only replicate that (the Phase 2 fallback) |
| The helmsman feels input lag at 150 ms+ | CP1 | Predict the helmsman's own ship locally and blend toward the server state |
| Swimming and the other custom movement modes don't replicate cleanly | T3 | Derive the mode on both sides from position (depth, base); extend the saved moves only if needed |
| Islands stepping under based characters cause a correction burst | T5 | Steps are rare; send the step as an event and teleport based characters with it |
| Bandwidth with 8 players and ~12 ships | T9 | Lower the send rate for far ships (relevancy tiers), quantise harder |
| No dedicated server from the Launcher engine | T1 | Source engine build (T8, needs Rod's OK); until then, listen server for friend tests |
| Players behind routers can't reach the server | T8 | Port forwarding doc; later (Phase 5) an online subsystem with NAT help |
| Griefing unflagged players by ramming or blocking | CP3/gate | Ramming damage counts as harm (flag rule); unflagged ships pass through each other's sweeps |
| Scope creep (accounts, persistence, server browser) | — | `docs/Phase4_Ideas.md` |

---

## 14. Decisions (Rod, 2026-12-04)

1. **Dedicated server and the source engine.** A standalone dedicated server needs UE 5.8 built from source. That means linking an Epic account to GitHub, about 100+ GB on disk and a few hours of building. Development uses the editor's play mode either way.
   - **(decided)** Yes, in T8.
   - Or: Phase 4 tests with a listen server (one player hosts), and the dedicated server waits for Phase 5.
2. **Joining.**
   - **(decided)** Join by IP:port with the host forwarding a port. Simplest, and no third-party accounts.
   - Or: Steam (needs a Steamworks app; the free test app id for development).
   - Or: Epic Online Services (free; lobbies and NAT help, more setup).
3. **PvP rules (§7).**
   - **(decided)** Mutual flags with timers and a combat lock.
   - Also to decide: should AI ships always be fair game?
   - Also to decide: should unflagged shots pass through harmlessly?
4. **Ship ownership and crew.**
   - **(decided)** The owner plus a crew list the owner sets.
   - Or: anyone can steer an unflagged ship that nobody is at.
5. **The multiplayer map.**
   - **(decided)** A sandbox copy of Wreckfall with no prologue.
   - Or: a co-op prologue with shared objectives (more work: per-player objectives and the sinking shared).
6. **Tier 1 with friends.**
   - **(decided)** Per builder.
   - Or: shared per camp (anyone near counts it).
7. **Player count for the gate.** At least 3 (Rod plus two friends) is decided; 8 is checked under load in T9 with extra clients.
