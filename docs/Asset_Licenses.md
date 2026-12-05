# Tidebound — asset license log

Every sourced (not self-made from scratch) asset gets a row **before** it is imported into `Content/`. Self-made Blender work can be logged too, with source `original` and license `original`. Dates are America/New_York, `YYYY-MM-DD`.

Do not put API tokens, emails, or account credentials in this file.
| SM_Anchor (placeholder) | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | 2026-12-05 | Sloop and Free Captains bow anchor | Decimated to game LOD0/LOD1 (`GeneratedAssets/Models/GameReady`); textures downscaled to 1024 |
| SM_Chest (placeholder) | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | 2026-12-05 | `BP_Camp_Chest` | Decimated to game LOD0/LOD1 (`GeneratedAssets/Models/GameReady`); textures downscaled to 1024 |
| SM_WaterCask (placeholder) | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | 2026-12-05 | `BP_Node_WaterCask` | Decimated to game LOD0/LOD1 (`GeneratedAssets/Models/GameReady`); textures downscaled to 1024 |
| SM_FirePit (placeholder) | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | 2026-12-05 | `BP_Camp_FirePit` | Decimated to game LOD0/LOD1 (`GeneratedAssets/Models/GameReady`); textures downscaled to 1024 |
| SM_RainCatcher (placeholder) | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | 2026-12-05 | `BP_Camp_RainCatcher` | Decimated to game LOD0/LOD1 (`GeneratedAssets/Models/GameReady`); textures downscaled to 1024 |
| SM_LeanTo (placeholder) | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | 2026-12-05 | `BP_Camp_LeanTo` | Decimated to game LOD0/LOD1 (`GeneratedAssets/Models/GameReady`); textures downscaled to 1024 |
| SM_Raft (placeholder) | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | 2026-12-05 | `BP_Ship_Raft`, `BP_Build_RaftGhost` | Decimated to game LOD0/LOD1 (`GeneratedAssets/Models/GameReady`); textures downscaled to 1024 |
| SM_Ship_Sloop H3.5: SM_Sloop_Hull, _Mast, _Boom, _Bowsprit (placeholder) | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | 2026-12-05 | `BP_Ship_Sloop`, `BP_Ship_FreeCaptains` | Split into parts, decimated to LOD0 50k / LOD1 20k tris, scaled to a 12 m hull (`GeneratedAssets/Models/Ships/Sloop`) |
| SM_Sloop_Sail_Main, SM_Sloop_Sail_Jib (placeholder) | original (procedural, Blender) | — | Dreke's tools | original | 2026-12-05 | `BP_Ship_Sloop`, `BP_Ship_FreeCaptains` | — |
| T_Sailcloth v2, T_Sloop_*_FreeCaptains, T_Sailcloth_FreeCaptains (placeholder) | original (procedural, Python; Free Captains hull is a colour grade of the Tripo sloop texture) | — | Dreke's tools | original (hull grade inherits the Tripo terms above) | 2026-12-05 | sloop sails, Free Captains sloop | — |

| Asset | Source | URL | Author | License | Date | Where used | Modifications |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Sand 01 (2K diff, nor_dx, arm) | Poly Haven | https://polyhaven.com/a/sand_01 | Rob Tuytel | CC0 | 2026-12-04 | `M_Island` dry beach (`T_Island_Sand_*`) | Colour painted toward hand-painted (warmer, lower contrast, fine detail flattened); resized |
| Coast Sand 01 (2K diff, nor_dx, arm) | Poly Haven | https://polyhaven.com/a/coast_sand_01 | Rob Tuytel | CC0 | 2026-12-04 | `M_Island` wet shore and shallows floor (`T_Island_WetSand_*`) | Same colour pass |
| Aerial Grass Rock (2K diff, nor_dx, arm) | Poly Haven | https://polyhaven.com/a/aerial_grass_rock | Rob Tuytel | CC0 | 2026-12-04 | `M_Island` grass slopes (`T_Island_Grass_*`) | Same colour pass |
| Mossy Rock (2K diff, nor_dx, arm) | Poly Haven | https://polyhaven.com/a/mossy_rock | Rob Tuytel | CC0 | 2026-12-04 | `M_Island` rocky spur and hill rock (`T_Island_MossRock_*`) | Same colour pass |
| Rock Face 03 (2K diff, nor_dx, arm) | Poly Haven | https://polyhaven.com/a/rock_face_03 | Dario Barresi, Rico Cilliers | CC0 | 2026-12-04 | `M_Island` steep cliff faces (`T_Island_Cliff_*`) | Same colour pass |
