# Tidebound — Tripo model pipeline (for Claude Code)

Use this when Dreke wants more 3D props, including after Grok Bot usage has run out for the month. The split of work is fixed: **Dreke clicks Generate in Tripo Studio; Claude does everything else.**

**Art status:** every generated Tidebound asset is placeholder and not final art unless Dreke explicitly says so.

## Credits and what Claude must not do

Claude **cannot** spend Dreke's Tripo Pro credits through the API. Tripo Studio (web) credits and API credits are billed **separately**. Never set up or use the Tripo API, a paid API key, or the tripo MCP — not even “just to check” or on a trial.

Dreke generates on his paid Pro plan at [Tripo Studio](https://studio.tripo3d.ai). Those models have **commercial rights**. Log them that way (see below).

## Already game-ready (do not regenerate unless Dreke asks)

These seven props are already decimated and sit **outside the repo** at
`C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\GeneratedAssets\Models\GameReady`
(sibling of this repo, not inside git):

| Output name | Source GLB | LOD0 tris | Size (m, X × Y × Z) |
|---|---|---:|---|
| SM_Anchor | SM_Anchor_v2.glb (replaces the earlier SM_Anchor.glb) | 7,000 | 1.48 × 1.32 × 1.50 |
| SM_Chest | SM_Chest.glb | 6,000 | 1.00 × 0.59 × 0.54 |
| SM_WaterCask | SM_WaterCask.glb | 6,000 | 0.71 × 0.71 × 0.90 |
| SM_FirePit | SM_FirePit.glb | 10,000 | 1.20 × 1.19 × 0.67 |
| SM_RainCatcher | SM_RainCatcher.glb | 10,000 | 1.45 × 1.44 × 2.00 |
| SM_LeanTo | SM_LeanTo.glb | 10,000 | 3.19 × 3.31 × 2.50 |
| SM_Raft | SM_Raft.glb | 10,000 | 5.00 × 4.47 × 5.63 |

The raft sculpt is nearly square (not 5 × 3). It was uniformly scaled so the longer deck side is 5 m; the mast is about 5.6 m tall. The steering oar was protected during decimation.

**SM_FirePit:** the flame is painted into the albedo only (Tripo left emission at 0). In Unreal it will look flat unless you add a light or a flame VFX. Do not expect the mesh to emit on its own.

Import notes, texture hookup, and more caveats: `GeneratedAssets\Models\GameReady\README.md`.

## Claude's part, step by step

### 1. Pick the next prop

Choose from the current phase spec and `docs/Asset_Sourcing.md` (asset needs / remaining greybox). Skip anything already in the table above unless Dreke wants a revision. Tell Dreke what you picked and why, and wait for him to generate it.

### 2. Choose a reference image

Prefer, in this order:

- `..\GeneratedAssets\Icons` (or `C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\GeneratedAssets\Icons`)
- `..\ConceptArt` keyframe sheets (KF01–KF14)

Match **`TB_KF01_master.png`** as the master style (painterly stylized realism). Do not invent a new look.

### 3. Give Dreke an exact Studio recipe

Image to 3D in Tripo Studio has **no text prompt**. If the reference needs a recolour or a cleanup, ask Dreke to run **Edit Image** first and then Image to 3D from that result.

Exact settings:

- Mode: **Image to 3D**, single **Image** (not Multi-view or Batch)
- Model: **H3.5 Preview**
- Texture: **on**, **2K PBR**
- **Remove Lighting: on**
- **Ultra Mesh: off**
- **4K: off**
- **Generate in Parts: off**
- Variants: always **1**
- Cost: about **45 credits**
- **Skip** Smart Mesh, Retopology, Auto Rig, and Animate unless Dreke explicitly OKs them (see lessons and costs below)

### Lessons learned (Studio)

- **Generate in Parts** turns texture off, so do not use it for game art. Export one mesh and split parts (mast, boom, bowsprit, and so on) in Blender instead.
- **Smart Mesh P2.0** gives about **27k clean quads** but **no texture and no UVs**. Its proportions also differ from an HD generation of the same image (the sloop Smart Mesh was about 1 m beamier after both were scaled to a 12 m hull). Do not bake an HD texture onto a Smart Mesh of the same reference, and do not treat Smart Mesh as a drop-in retopo of the HD model.
- **Retopology** (standard) is about **10 credits**. Smart Mesh retopo is about **40 credits**.
- **Auto Rig** is **20 credits**. Use the **UE5 Mannequin** preset when rigging a character for Unreal. If the HD mesh is very dense, retopologize first.
- **Animate** is **20 credits**. Do not use it — use Unreal's free animations (and retarget to a UE5 Mannequin rig) instead.
- Always set the **variant count to 1**. Extra variants spend credits for nothing we need.

### 3b. Or: Text to 3D (no reference image needed)

Dreke's Studio has no Edit Image option, so when there's no clean single-object reference (most buildings and town props), use **Text to 3D** with a prompt Claude writes. Every prompt:
- names one object only, with its rough size in metres;
- describes materials from KF11 and the shape from the concept sheet (KF05 for the town, KF09 for deck props);
- ends with the shared style line: *"painterly stylized realism, hand-painted textures, slightly exaggerated proportions, 17th-century Age of Sail, isolated object, no ground, no people"*.

**Preferred: Text to Image first, then Image to 3D.** Run the prompt through Studio's **Text to Image**. Dreke saves the picture to `GeneratedAssets\References\<Group>\REF_<Name>.png`, and Claude checks it against the concept sheet (style, shape, one object, nothing cut off) before any 3D credits are spent. If it's right, use it for Image to 3D (§3). If not, adjust the prompt and generate the image again: a cheap retry instead of a 45-credit one.

Keep the same settings as Image to 3D wherever Studio offers them: H3.5 Preview, texture on with 2K PBR, Ultra Mesh, 4K and Generate in Parts off, 1 variant.

### 4. Dreke saves the raw GLB

Ask him to save the export as:

`C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\GeneratedAssets\Models\SM_<Name>.glb`

Use the `SM_` prefix and a PascalCase name (example: `SM_Spyglass.glb`). Do not save into the git repo.

### 5. Decimate to game-ready LODs (Claude, on RodPc)

Use the copy of the pipeline script in this repo: `Tools/decimate_props.py`. It takes `--models-dir` and `--out-dir` (and defaults to `GeneratedAssets\Models` and `GeneratedAssets\Models\GameReady` when run from this repo on Windows).

**Do not use the Tripo API.** Do not run this against Higgsfield or any paid cloud mesher.

Blender 5.3, background mode:

```text
"C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --factory-startup -P "C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\Tidebound\Tools\decimate_props.py" -- --only SM_<Name>
```

Add `--force` to overwrite an existing GameReady export. For a new prop with no entry in the script's `PROPS` table, pass size and budget, for example:

```text
... -- --only SM_Spyglass --dim height --meters 0.4 --lod0 6000
```

You may instead drive the same script through **Blenderwright** if that is how you are already talking to Blender on RodPc. The operator is still “run `Tools/decimate_props.py` in Blender 5.3, background / factory-startup, with the args above.”

Budgets (LOD0, then LOD1 at **40%** of LOD0):

- Small props (cask, chest, anchor, handheld): about **3,000–8,000** tris
- Medium props (fire pit, rain catcher, lean-to, raft): up to about **10,000** tris
- Metres, **+Z up**, origin at **bottom-centre** (mesh sits on Z = 0)

The script keeps the Tripo UVs and textures (downscaled to 1024), writes `SM_<Name>_LOD0/LOD1.glb` and `.fbx`, sidecar textures, and a source-vs-LOD0 preview under `GameReady\previews`.

Blender 4.5 vs 5.3: the script is written to run on both (the first batch was done with 4.5.17 LTS on a Linux box). Vertex merge uses `bmesh` so it does not depend on `bpy.ops.mesh.remove_doubles` vs `merge_by_distance`. Shade-auto-smooth, glTF, and FBX export kwargs are try/except wrapped because 5.0 cleaned up some I/O flags (`use_nodes` on export, new C++ FBX *importer* — the Python `export_scene.fbx` path is still what we use).

### 6. Check the preview

Open `GeneratedAssets\Models\GameReady\previews\SM_<Name>_compare.png` (and the turntable if present). Confirm the silhouette and textures held up, UVs are not shredded, and thin bits (oars, poles, rings) survived. If the mesh broke, adjust `--lod0` or add a protect rule in the script and rerun with `--force`. Do not import a broken mesh.

### 7. Import the FBX into Unreal

Prefer the **FBX** (not the GLB) for UE 5.8. Follow the import notes in
`GeneratedAssets\Models\GameReady\README.md`:

- Import LOD0 as a Static Mesh, uniform scale **1.0**, import normals, do **not** flip the green channel.
- Generate lightmap UVs in Unreal; leave UV0 (the Tripo unwrap) alone.
- Add LOD1 as a second LOD (or a separate mesh).
- Base Color ← `T_<Name>_BaseColor.jpg` (sRGB **on**)
- Normal ← `T_<Name>_Normal.png` (sRGB **off**, compression = Normalmap)
- **Roughness from the RM texture's green channel** (sRGB **off**)
- **Metallic from the RM texture's blue channel** (sRGB **off**)

Keep playable maps greybox until Dreke says otherwise; do not drop new meshes into the committed `Content/` tree unless he asked for that.

### 8. Log the license

Add a row to `docs/Asset_Licenses.md` **before** the mesh is imported into `Content/`. Source / license wording:

**Tripo AI, generated on Dreke's paid Pro plan, commercial rights**

Example row:

| SM_Spyglass | Tripo AI, generated on Dreke's paid Pro plan, commercial rights | https://studio.tripo3d.ai | Dreke | commercial rights (Tripo Pro) | YYYY-MM-DD | `GeneratedAssets/Models/GameReady` | Decimated to game LOD0/LOD1; textures downscaled to 1024 |

Do not put API tokens, emails, or account credentials in that file.

## Folder map (outside this repo)

```text
C:\Users\dreke\OneDrive\Desktop\Game\Tidebound\
  Tidebound\                 ← this git repo (Claude Code)
    Tools\decimate_props.py
    docs\Tripo_Pipeline.md
  GeneratedAssets\
    Icons\                   ← HUD / item reference images
    Models\                  ← raw Tripo SM_<Name>.glb
    Models\GameReady\        ← LOD meshes, textures, previews, README
  ConceptArt\                ← KF01–KF14 style sheets (TB_KF01_master.png)
```
