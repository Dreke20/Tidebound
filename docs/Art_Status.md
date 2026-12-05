# Tidebound art status

Rule as of 2026-12-05: every generated Tidebound asset is placeholder and not final art unless Dreke explicitly says so. Only Dreke can promote an asset to final. Record promotions in this list and in `docs/Asset_Licenses.md`.

## Promoted to final

None.

## Still placeholder

Everything in `GeneratedAssets\` (Icons, Textures, Models, Characters) and anything made with Tripo or AI image tools.

Named entries (all placeholder unless Dreke promotes them). Paths are outside this repo, under `C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\`:

| Asset | Path | Status |
|---|---|---|
| Gilded Charter character | `GeneratedAssets/Characters/GildedCharter` | placeholder |
| Sloop | `GeneratedAssets/Models/Ships/Sloop` | placeholder |

## In use in the game (placeholder)

Added 2026-12-05 at Dreke's request ("also have the 3d models added"). All placeholder; greybox collision is kept underneath, so swapping art never changes gameplay.

| Where | Art | Notes |
|---|---|---|
| `BP_Ship_Sloop` | `/Game/Tidebound/Art/Ships/Sloop` hull, mast, boom, bowsprit, main sail, jib | Greybox hull, deck, rails, mast and boom hidden, collision kept. Gun ports moved to the modelled guns (on deck, z 199). Greybox helm and capstan stay visible (no modelled ones). Art rails have no gangway gap. Stowed anchor (`ArtAnchor`) hides while anchored. |
| `BP_Ship_FreeCaptains` | same meshes, `FreeCaptains/` materials (tarred hull and sails) | Greybox quarterdeck, steps and helm stay visible; quarterdeck narrowed to fit the hull. |
| `BP_Ship_Raft`, `BP_Build_RaftGhost` | `SM_Raft` | Art sail is fixed (no furl). Raft deck collision widened to the logs. |
| Camp pieces, water cask | `SM_Chest`, `SM_FirePit`, `SM_LeanTo`, `SM_RainCatcher`, `SM_WaterCask` | Greybox visuals hidden, collision kept. |
