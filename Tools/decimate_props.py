#!/usr/bin/env python3
"""Decimate Tripo SM_*.glb props to game-ready LOD0 / LOD1 for Tidebound.

Works on Blender 4.5 LTS and Blender 5.3 (RodPc). API notes:

- Vertex merge uses ``bmesh.ops.remove_doubles`` so we do not depend on
  ``bpy.ops.mesh.remove_doubles`` (4.5) vs ``merge_by_distance`` (newer).
  The 4.5 background operator for ``merge_by_distance`` was unreliable.
- ``shade_auto_smooth``, glTF export, and FBX export kwargs are try/except
  wrapped. Blender 5.0 cleaned up some I/O flags (e.g. material ``use_nodes``
  on glTF export). The new C++ FBX *importer* (``bpy.ops.wm.fbx_import``) is
  not used; we still *export* with ``bpy.ops.export_scene.fbx``.

RodPc / Blender 5.3 (from this repo):

    "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" -b --factory-startup ^
        -P "C:\\Users\\dreke\\OneDrive\\Desktop\\Game\\Tidebound\\Tidebound\\Tools\\decimate_props.py" ^
        -- --only SM_Chest

    # defaults: GeneratedAssets\\Models  ->  GeneratedAssets\\Models\\GameReady
    # override: --models-dir PATH --out-dir PATH
    # new prop: --only SM_Spyglass --dim height --meters 0.4 --lod0 6000
    # overwrite: --force

Linux box (Blender 4.5 tarball) still works if --models-dir/--out-dir point at
/workspace/tidebound/models and .../gameready, or if those default paths exist.

GLB is the portable deliverable. FBX is the better import path for UE 5.8
static meshes (see GeneratedAssets/Models/GameReady/README.md).
"""

from __future__ import annotations

import json
import math
import sys
from collections import defaultdict
from dataclasses import asdict, dataclass, field
from pathlib import Path

import bpy
import bmesh
import mathutils

# ---------------------------------------------------------------------------
# Paths and prop targets
# ---------------------------------------------------------------------------

SCRIPT_DIR = Path(__file__).resolve().parent if "__file__" in dir() else Path.cwd()
MODELS_DIR = SCRIPT_DIR
OUT_DIR = SCRIPT_DIR / "GameReady"
TEX_DIR = OUT_DIR / "textures"
PREV_DIR = OUT_DIR / "previews"
RAW_DIR = PREV_DIR / "raw"
STATS_PATH = OUT_DIR / "decimate_stats.json"


def _guess_game_root():
    """Find the folder that contains the Tidebound repo and GeneratedAssets."""
    here = SCRIPT_DIR
    candidates = []
    # Tools/ inside the git repo: <Game>/Tidebound/Tidebound/Tools
    if here.name.lower() == "tools":
        candidates.append(here.parent.parent)
    for p in [here, *here.parents]:
        candidates.append(p)
    seen = []
    for p in candidates:
        if p in seen:
            continue
        seen.append(p)
        if (p / "GeneratedAssets" / "Models").exists():
            return p
        if (p / "Tidebound" / "Tidebound.uproject").exists():
            return p
        if (p / "Tidebound.uproject").exists():
            return p.parent
    if sys.platform == "win32":
        return Path(r"C:\Users\dreke\OneDrive\Desktop\Game\Tidebound")
    box = Path("/workspace/tidebound")
    if box.exists():
        return box
    return None


def default_model_dirs():
    """Return (models_dir, out_dir).

    RodPc:  <Game>/Tidebound/GeneratedAssets/Models
            <Game>/Tidebound/GeneratedAssets/Models/GameReady
    Box:    /workspace/tidebound/models  and  .../gameready  (legacy lowercase)
    """
    root = _guess_game_root()
    if root is not None:
        ga = root / "GeneratedAssets" / "Models"
        if ga.exists() or sys.platform == "win32":
            return ga, ga / "GameReady"
        # box layout used during the first batch
        if (root / "models").exists():
            return root / "models", root / "models" / "gameready"
    box = Path("/workspace/tidebound/models")
    if box.exists():
        return box, box / "gameready"
    return SCRIPT_DIR, SCRIPT_DIR / "GameReady"


def configure_paths(models_dir=None, out_dir=None):
    global MODELS_DIR, OUT_DIR, TEX_DIR, PREV_DIR, RAW_DIR, STATS_PATH
    d_models, d_out = default_model_dirs()
    MODELS_DIR = Path(models_dir) if models_dir else d_models
    OUT_DIR = Path(out_dir) if out_dir else d_out
    TEX_DIR = OUT_DIR / "textures"
    PREV_DIR = OUT_DIR / "previews"
    RAW_DIR = PREV_DIR / "raw"
    STATS_PATH = OUT_DIR / "decimate_stats.json"
    log(f"models-dir: {MODELS_DIR}")
    log(f"out-dir:    {OUT_DIR}")

# Target size in metres, and LOD0 triangle budget.
# dim:
#   "height"  -> scale so Z size == meters
#   "width"   -> scale so max(X, Y) size == meters
#   "footprint" -> uniform scale so the longer horizontal side == meters
#                  (optional meters_y documents the expected shorter side)
PROPS = {
    "SM_Chest":        dict(dim="width",    meters=1.0,  meters_y=None, lod0=6000, note="treasure chest, ~1 m wide"),
    "SM_WaterCask":    dict(dim="height",   meters=0.9,  meters_y=None, lod0=6000, note="barrel / water cask, ~0.9 m tall"),
    "SM_FirePit":      dict(dim="width",    meters=1.2,  meters_y=None, lod0=10000, note="stone fire ring, ~1.2 m across"),
    "SM_RainCatcher":  dict(dim="height",   meters=2.0,  meters_y=None, lod0=10000, note="cloth catcher on poles, ~2 m tall"),
    "SM_Anchor":       dict(dim="height",   meters=1.5,  meters_y=None, lod0=7000, note="admiralty anchor, ~1.5 m tall"),
    "SM_Anchor_v2":    dict(dim="height",   meters=1.5,  meters_y=None, lod0=7000, note="anchor revision, ~1.5 m tall",
                           export_stem="SM_Anchor"),  # replaces SM_Anchor in GameReady
    "SM_LeanTo":       dict(dim="height",   meters=2.5,  meters_y=None, lod0=10000, note="lean-to shelter, ~2.5 m tall"),
    "SM_Raft":         dict(dim="footprint", meters=5.0, meters_y=3.0, lod0=10000, note="log raft with sail; scale deck length to 5 m (sculpt is nearly square)",
                           protect="oar"),
}

DEFAULT_PROP = dict(dim="height", meters=1.0, meters_y=None, lod0=8000, note="unknown prop; heuristic scale")

LOD1_FRACTION = 0.40
TEXTURE_SIZE = 1024
MERGE_DIST_M = 0.0005          # 0.5 mm after scale-to-metres
ISLAND_MIN_FACES = 80
ISLAND_MIN_DIAG = 0.02         # 2 cm — only delete tiny loose fragments
DECIMATE_RATIO_FLOOR = 0.001


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def log(msg: str) -> None:
    print(msg, flush=True)


def parse_args(argv: list[str]) -> dict:
    only = []
    force = False
    models_dir = None
    out_dir = None
    dim = None
    meters = None
    lod0 = None
    i = 0
    while i < len(argv):
        a = argv[i]

        def take_value():
            nonlocal i
            i += 1
            if i >= len(argv):
                raise SystemExit(f"missing value for {a}")
            return argv[i]

        if a == "--force":
            force = True
        elif a == "--only":
            i += 1
            while i < len(argv) and not argv[i].startswith("--"):
                only.append(argv[i].removeprefix("SM_").removesuffix(".glb"))
                i += 1
            i -= 1
        elif a.startswith("--only="):
            only.extend(a.split("=", 1)[1].split(","))
        elif a == "--models-dir":
            models_dir = take_value()
        elif a.startswith("--models-dir="):
            models_dir = a.split("=", 1)[1]
        elif a == "--out-dir":
            out_dir = take_value()
        elif a.startswith("--out-dir="):
            out_dir = a.split("=", 1)[1]
        elif a == "--dim":
            dim = take_value()
        elif a.startswith("--dim="):
            dim = a.split("=", 1)[1]
        elif a == "--meters":
            meters = float(take_value())
        elif a.startswith("--meters="):
            meters = float(a.split("=", 1)[1])
        elif a == "--lod0":
            lod0 = int(take_value())
        elif a.startswith("--lod0="):
            lod0 = int(a.split("=", 1)[1])
        i += 1
    if dim is not None and dim not in ("height", "width", "footprint"):
        raise SystemExit(f"--dim must be height, width, or footprint (got {dim!r})")
    stems = []
    for n in only:
        n = n.strip()
        if not n:
            continue
        if not n.startswith("SM_"):
            n = "SM_" + n
        stems.append(n)
    return {
        "only": stems,
        "force": force,
        "models_dir": models_dir,
        "out_dir": out_dir,
        "dim": dim,
        "meters": meters,
        "lod0": lod0,
    }


def merge_by_distance(obj, dist: float = MERGE_DIST_M) -> None:
    """Weld nearby verts with bmesh (works in Blender 4.5 and 5.3 background)."""
    was_edit = (obj.mode == "EDIT")
    if was_edit:
        bpy.ops.object.mode_set(mode="OBJECT")
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=dist)
    bm.to_mesh(me)
    bm.free()
    me.update()
    if was_edit:
        bpy.ops.object.mode_set(mode="EDIT")



def reset_scene() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)


def mesh_objects():
    return [o for o in bpy.data.objects if o.type == "MESH"]


def triangle_count(obj) -> int:
    me = obj.data
    return sum(len(p.vertices) - 2 for p in me.polygons)


def world_bounds(obj):
    corners = [obj.matrix_world @ mathutils.Vector(c) for c in obj.bound_box]
    xs, ys, zs = zip(*corners)
    mn = mathutils.Vector((min(xs), min(ys), min(zs)))
    mx = mathutils.Vector((max(xs), max(ys), max(zs)))
    return mn, mx, mx - mn


def select_only(obj) -> None:
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def apply_transforms(obj, location=False, rotation=True, scale=True) -> None:
    select_only(obj)
    bpy.ops.object.transform_apply(location=location, rotation=rotation, scale=scale)


def join_meshes() -> bpy.types.Object:
    meshes = mesh_objects()
    if not meshes:
        raise RuntimeError("No mesh objects after import")
    if len(meshes) == 1:
        return meshes[0]
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    bpy.ops.object.join()
    return bpy.context.view_layer.objects.active


def ensure_z_up(obj) -> str:
    """Source Tripo GLBs already import Z-up with min Z on the ground.

    If a future export comes in Y-up (taller on Y than Z and roughly flat on Z),
    rotate +90 deg around X so Z is up. Returns a note.
    """
    _, _, size = world_bounds(obj)
    note = "already +Z up"
    # If the object is clearly lying on its side (Y much taller than Z, and Z is thin)
    if size.y > size.z * 1.35 and size.z < size.x * 0.55 and size.z < size.y * 0.55:
        select_only(obj)
        obj.rotation_euler[0] += math.radians(90)
        apply_transforms(obj)
        note = "rotated +90 X to make +Z up"
    return note


def scale_to_target(obj, cfg: dict) -> float:
    _, _, size = world_bounds(obj)
    dim = cfg["dim"]
    target = float(cfg["meters"])
    if dim == "height":
        current = size.z
    elif dim == "width":
        current = max(size.x, size.y)
    elif dim == "footprint":
        current = max(size.x, size.y)
    else:
        current = max(size.x, size.y, size.z)
    if current <= 1e-8:
        raise RuntimeError(f"Degenerate bounds {size[:]}")
    factor = target / current
    obj.scale = obj.scale * factor
    apply_transforms(obj)
    return factor


def origin_to_bottom_center(obj) -> None:
    mn, mx, _ = world_bounds(obj)
    cx = (mn.x + mx.x) * 0.5
    cy = (mn.y + mx.y) * 0.5
    cz = mn.z
    bpy.context.scene.cursor.location = (cx, cy, cz)
    select_only(obj)
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    obj.location = (0.0, 0.0, 0.0)
    bpy.context.view_layer.update()


def delete_loose_and_tiny_islands(obj) -> dict:
    """Merge-by-distance, delete loose verts/edges, drop tiny disconnected islands."""
    select_only(obj)
    bpy.ops.object.mode_set(mode="OBJECT")
    merge_by_distance(obj, MERGE_DIST_M)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="DESELECT")
    bpy.ops.mesh.select_loose()
    bpy.ops.mesh.delete(type="VERT")
    bpy.ops.object.mode_set(mode="OBJECT")

    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.verts.ensure_lookup_table()
    bm.faces.ensure_lookup_table()

    visited = set()
    deleted_faces = 0
    deleted_islands = 0
    island_notes = []

    for start in list(bm.verts):
        if not start.is_valid or start.index in visited or start.hide:  # removed with an earlier tiny island
            continue
        # BFS the connected component
        stack = [start]
        comp_verts = []
        seen = set()
        while stack:
            v = stack.pop()
            if v.index in seen:
                continue
            seen.add(v.index)
            visited.add(v.index)
            comp_verts.append(v)
            for e in v.link_edges:
                ov = e.other_vert(v)
                if ov.index not in seen:
                    stack.append(ov)
        faces = {f for v in comp_verts for f in v.link_faces}
        if not faces:
            # stray verts
            for v in comp_verts:
                if v.is_valid:
                    bm.verts.remove(v)
            continue
        xs = [v.co.x for v in comp_verts]
        ys = [v.co.y for v in comp_verts]
        zs = [v.co.z for v in comp_verts]
        diag = math.sqrt((max(xs) - min(xs)) ** 2 + (max(ys) - min(ys)) ** 2 + (max(zs) - min(zs)) ** 2)
        if len(faces) < ISLAND_MIN_FACES and diag < ISLAND_MIN_DIAG:
            deleted_faces += len(faces)
            deleted_islands += 1
            island_notes.append({"faces": len(faces), "diag_m": round(diag, 4)})
            for f in list(faces):
                if f.is_valid:
                    bm.faces.remove(f)
            for v in comp_verts:
                if v.is_valid:
                    bm.verts.remove(v)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()

    # consistent outward normals
    select_only(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    try:
        bpy.ops.object.shade_auto_smooth(use_auto_smooth=True, angle=math.radians(30))
    except TypeError:
        try:
            bpy.ops.object.shade_auto_smooth(angle=math.radians(30))
        except Exception:
            pass

    return {"deleted_islands": deleted_islands, "deleted_faces": deleted_faces, "islands": island_notes}


def assign_protect_oar(obj) -> dict:
    """Tag only the thin steering oar with vertex group 'Protect'.

    At mid-height the log deck has already ended, so the only mid-height
    geometry on a rim is the oar shaft (the mast/sail sit near the centre).
    We flood-fill from that shaft down to the blade, but we never walk into
    the bulky inner deck.
    """
    me = obj.data
    mw = obj.matrix_world
    n = len(me.vertices)
    coords = [mw @ v.co for v in me.vertices]
    xs, ys, zs = [c.x for c in coords], [c.y for c in coords], [c.z for c in coords]
    xmin, xmax = min(xs), max(xs)
    ymin, ymax = min(ys), max(ys)
    zmin, zmax = min(zs), max(zs)
    cx, cy = (xmin + xmax) * 0.5, (ymin + ymax) * 0.5
    dx, dy, dz = xmax - xmin, ymax - ymin, zmax - zmin
    radius = 0.5 * max(dx, dy)

    adj = [[] for _ in range(n)]
    for e in me.edges:
        a, b = e.vertices
        adj[a].append(b)
        adj[b].append(a)

    # Mid-height, away from the mast: these should be the oar shaft.
    z_lo, z_hi = zmin + 0.20 * dz, zmin + 0.48 * dz
    mid_oar = []
    for i, c in enumerate(coords):
        if not (z_lo < c.z < z_hi):
            continue
        if math.hypot(c.x - cx, c.y - cy) < 0.32 * radius:
            continue  # mast / lower sail
        mid_oar.append(i)

    # Keep the tightest mid-height cluster (the shaft), drop stray rope bits
    if mid_oar:
        # use median of mid_oar as shaft centre, keep verts within 0.35 m
        # (or 8% of deck span if the model isn't yet in metres)
        sx = sorted(coords[i].x for i in mid_oar)
        sy = sorted(coords[i].y for i in mid_oar)
        ox, oy = sx[len(sx) // 2], sy[len(sy) // 2]
        shaft_r = max(0.35, 0.08 * max(dx, dy))
        mid_oar = [i for i in mid_oar if math.hypot(coords[i].x - ox, coords[i].y - oy) <= shaft_r]
    else:
        ox = cx + 0.45 * dx
        oy = cy
        shaft_r = 0.35

    seeds = list(mid_oar)
    # also seed the blade: low verts near the shaft, at the rim / outside
    for i, c in enumerate(coords):
        if c.z > zmin + 0.22 * dz:
            continue
        if math.hypot(c.x - ox, c.y - oy) <= shaft_r * 1.4:
            seeds.append(i)

    seeds = list(dict.fromkeys(seeds))

    def in_inner_deck(c):
        # bulky logs: low, and clearly inboard of the oar shaft
        if c.z > zmin + 0.22 * dz:
            return False
        # inboard = closer to the deck centre than the shaft is, by a margin
        if math.hypot(c.x - cx, c.y - cy) < math.hypot(ox - cx, oy - cy) - 0.12 * radius:
            return True
        return False

    protect = set()
    stack = list(seeds)
    while stack:
        i = stack.pop()
        if i in protect:
            continue
        c = coords[i]
        if in_inner_deck(c) and i not in seeds:
            continue
        # don't climb the mast
        if c.z > zmin + 0.55 * dz and math.hypot(c.x - cx, c.y - cy) < 0.40 * radius:
            continue
        protect.add(i)
        stack.extend(adj[i])

    # hard cap: if we still grabbed too much, keep only verts near the shaft axis
    if len(protect) > 0.12 * n and ox is not None:
        protect = {i for i in protect if math.hypot(coords[i].x - ox, coords[i].y - oy) <= shaft_r * 1.6
                   and coords[i].z <= zmin + 0.55 * dz}

    vg = obj.vertex_groups.get("Protect") or obj.vertex_groups.new(name="Protect")
    if n:
        vg.add(list(range(n)), 0.0, "REPLACE")
    if protect:
        vg.add(list(protect), 1.0, "REPLACE")
    info = {
        "group": "Protect",
        "shaft_xy": [round(ox, 3), round(oy, 3)],
        "protected_verts": len(protect),
        "total_verts": n,
        "pct": round(100.0 * len(protect) / max(1, n), 2),
        "seeds": len(seeds),
    }
    log(f"  protect oar: {info['protected_verts']} verts ({info['pct']}%)  shaft=({ox:.2f},{oy:.2f})  seeds={info['seeds']}")
    if len(protect) < 20 or len(protect) > 0.15 * n:
        log("  WARNING: oar protect selection looks off; check the preview")
    return info


def _apply_decimate(obj, target_tris: int, protect_group: str | None = None, factor: float = 0.0) -> int:
    current = max(1, triangle_count(obj))
    if current <= target_tris:
        return current
    ratio = max(DECIMATE_RATIO_FLOOR, min(1.0, target_tris / current))
    mod = obj.modifiers.new(name="GameDecimate", type="DECIMATE")
    mod.decimate_type = "COLLAPSE"
    mod.ratio = ratio
    mod.use_collapse_triangulate = True
    if protect_group and protect_group in obj.vertex_groups and factor > 0:
        mod.vertex_group = protect_group
        # Blender collapses high-weight verts more; invert so Protect is kept.
        mod.invert_vertex_group = True
        try:
            mod.vertex_group_factor = float(factor)
        except Exception:
            pass
    select_only(obj)
    bpy.ops.object.modifier_apply(modifier=mod.name)
    merge_by_distance(obj, MERGE_DIST_M)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    return triangle_count(obj)


def decimate_to(obj, target_tris: int, protect_group: str | None = None) -> int:
    """Collapse to target_tris. If a Protect group is set, first reduce the
    whole mesh uniformly (so the oar isn't left at scan density) then finish
    with a biased pass that prefers to keep the protected verts.
    """
    current = max(1, triangle_count(obj))
    if current <= target_tris:
        return current
    if protect_group and protect_group in obj.vertex_groups:
        mid = max(target_tris * 3, min(current, max(target_tris + 8000, 28000)))
        if current > mid:
            _apply_decimate(obj, mid, protect_group=None)
            log(f"    decimate pass A (uniform) → {triangle_count(obj)} tris")
        # biased finish; moderate factor so we can still hit the budget
        out = _apply_decimate(obj, target_tris, protect_group=protect_group, factor=0.55)
        if out > target_tris * 1.15:
            # still over: one last uniform nudge
            out = _apply_decimate(obj, target_tris, protect_group=None)
            log(f"    decimate pass C (final uniform) → {out} tris")
        return out
    return _apply_decimate(obj, target_tris, protect_group=None)


def inspect_uvs(obj) -> dict:
    me = obj.data
    if not me.uv_layers:
        return {"uv_layers": 0, "error": "NO_UV"}
    bm = bmesh.new()
    bm.from_mesh(me)
    uv_layer = bm.loops.layers.uv.active
    zero_area = 0
    flipped = 0
    missing = 0
    outside = 0
    total = 0
    for face in bm.faces:
        total += 1
        uvs = []
        for loop in face.loops:
            if uv_layer is None:
                missing += 1
                break
            uv = loop[uv_layer].uv
            uvs.append(uv)
            if uv.x < -0.01 or uv.y < -0.01 or uv.x > 1.01 or uv.y > 1.01:
                outside += 1
        if len(uvs) >= 3:
            area = 0.0
            for i in range(1, len(uvs) - 1):
                a, b, c = uvs[0], uvs[i], uvs[i + 1]
                cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)
                area += 0.5 * cross
            if abs(area) < 1e-12:
                zero_area += 1
            elif area < 0:
                flipped += 1
    bm.free()
    return {
        "uv_layers": len(me.uv_layers),
        "active": me.uv_layers.active.name if me.uv_layers.active else None,
        "faces": total,
        "zero_area_faces": zero_area,
        "flipped_faces": flipped,
        "uvs_outside_unit": outside,
        "zero_area_pct": round(100.0 * zero_area / max(1, total), 3),
    }


def downscale_images(stem: str) -> list[dict]:
    """Resize packed images to TEXTURE_SIZE and write sidecars to textures/."""
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    written = []
    short = stem.removeprefix("SM_")
    for img in list(bpy.data.images):
        if img.name in {"Render Result", "Viewer Node"} or img.size[0] == 0:
            continue
        w, h = int(img.size[0]), int(img.size[1])
        lname = img.name.lower()
        if "normal" in lname or lname.endswith("_n.png") or lname.endswith("_n"):
            kind = "Normal"
            ext = ".png"
        elif "rm" in lname or "rough" in lname or "metal" in lname or "orm" in lname:
            kind = "RM"
            ext = ".jpg"
        else:
            kind = "BaseColor"
            ext = ".jpg"
        if w > TEXTURE_SIZE or h > TEXTURE_SIZE:
            img.scale(TEXTURE_SIZE, TEXTURE_SIZE)
        # channel stats (helps document RM packing)
        stats = {"mean": None}
        try:
            px = list(img.pixels)
            ch = img.channels or 4
            n = (len(px) // ch)
            if n:
                means = [sum(px[i] for i in range(c, len(px), ch)) / n for c in range(min(ch, 3))]
                stats["mean"] = [round(m, 4) for m in means]
        except Exception:
            pass
        out_name = f"T_{short}_{kind}{ext}"
        out_path = TEX_DIR / out_name
        img.filepath_raw = str(out_path)
        if ext == ".png":
            img.file_format = "PNG"
        else:
            img.file_format = "JPEG"
        # keep colorspace as already set (sRGB for color, Non-Color for N/RM)
        img.save()
        try:
            img.pack()
        except Exception:
            pass
        written.append({
            "name": img.name,
            "kind": kind,
            "file": str(out_path.name),
            "size": [int(img.size[0]), int(img.size[1])],
            "colorspace": img.colorspace_settings.name,
            "channel_means": stats["mean"],
        })
    return written


def rename_material(stem: str) -> str:
    name = f"M_{stem.removeprefix('SM_')}"
    for mat in bpy.data.materials:
        if mat.name not in {"Dots Stroke"}:
            mat.name = name
    return name


def duplicate_object(obj, name: str):
    copy = obj.copy()
    copy.data = obj.data.copy()
    copy.name = name
    bpy.context.scene.collection.objects.link(copy)
    return copy


def export_glb(obj, path: Path) -> None:
    select_only(obj)
    path.parent.mkdir(parents=True, exist_ok=True)
    kwargs = dict(
        filepath=str(path),
        export_format="GLB",
        use_selection=True,
        export_apply=True,
        export_texcoords=True,
        export_normals=True,
        export_tangents=True,
        export_materials="EXPORT",
        export_image_format="AUTO",
        export_cameras=False,
        export_lights=False,
        export_animations=False,
        export_skins=False,
        export_yup=True,  # glTF standard; importer in UE converts to Z-up
    )
    while True:
        try:
            bpy.ops.export_scene.gltf(**kwargs)
            return
        except TypeError as exc:
            dropped = None
            msg = str(exc)
            for k in list(kwargs):
                if k != "filepath" and k in msg:
                    dropped = k
                    break
            if dropped is None:
                raise
            log(f"  glTF export: dropped unsupported kwarg {dropped}")
            kwargs.pop(dropped)


def export_fbx(obj, path: Path) -> None:
    """UE 5.8-friendly FBX: Z-up, -Y forward, metres, no leaf bones."""
    select_only(obj)
    path.parent.mkdir(parents=True, exist_ok=True)
    kwargs = dict(
        filepath=str(path),
        use_selection=True,
        object_types={"MESH"},
        use_mesh_modifiers=True,
        mesh_smooth_type="FACE",
        apply_scale_options="FBX_SCALE_ALL",
        axis_forward="-Y",
        axis_up="Z",
        add_leaf_bones=False,
        bake_anim=False,
        path_mode="RELATIVE",
        embed_textures=False,
        bake_space_transform=False,
    )
    try:
        bpy.ops.export_scene.fbx(**kwargs)
    except TypeError:
        # older/newer signature drift
        kwargs.pop("bake_anim", None)
        bpy.ops.export_scene.fbx(**kwargs)


# ---------------------------------------------------------------------------
# Preview rendering
# ---------------------------------------------------------------------------

def _clear_non_prop_meshes(keep_names):
    for o in list(bpy.data.objects):
        if o.type == "MESH" and o.name not in keep_names:
            bpy.data.objects.remove(o, do_unlink=True)


def setup_preview_scene():
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 24
    try:
        scene.cycles.use_denoising = True
        scene.cycles.denoiser = "OPENIMAGEDENOISE"
    except Exception:
        pass
    scene.render.resolution_x = 768
    scene.render.resolution_y = 768
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = False
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.world = bpy.data.worlds.new("PreviewWorld") if "PreviewWorld" not in bpy.data.worlds else bpy.data.worlds["PreviewWorld"]
    world = scene.world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    bg = nt.nodes.new("ShaderNodeBackground")
    bg.inputs[0].default_value = (0.085, 0.078, 0.070, 1.0)
    bg.inputs[1].default_value = 1.0
    out = nt.nodes.new("ShaderNodeOutputWorld")
    nt.links.new(bg.outputs[0], out.inputs[0])

    # backdrop
    bpy.ops.mesh.primitive_plane_add(size=20, location=(0, 0, -0.0005))
    ground = bpy.context.active_object
    ground.name = "PreviewGround"
    mat = bpy.data.materials.new("PreviewGroundMat")
    mat.use_nodes = True
    princ = mat.node_tree.nodes.get("Principled BSDF")
    if princ:
        princ.inputs["Base Color"].default_value = (0.07, 0.065, 0.058, 1)
        if "Roughness" in princ.inputs:
            princ.inputs["Roughness"].default_value = 0.85
    ground.data.materials.append(mat)

    def add_area(name, loc, rot, watts, size=2.5):
        bpy.ops.object.light_add(type="AREA", location=loc, rotation=rot)
        lamp = bpy.context.active_object
        lamp.name = name
        lamp.data.energy = watts
        lamp.data.size = size
        lamp.data.color = (1.0, 0.97, 0.92)
        return lamp

    add_area("Key", (3.0, -3.2, 3.4), (math.radians(55), 0, math.radians(40)), 550, 2.4)
    add_area("Fill", (-3.2, -1.6, 2.2), (math.radians(65), 0, math.radians(-50)), 180, 3.0)
    add_area("Rim", (0.2, 3.4, 2.8), (math.radians(70), 0, math.radians(180)), 220, 2.0)

    cam = bpy.data.cameras.new("PreviewCam")
    cam.lens = 50
    cam_obj = bpy.data.objects.new("PreviewCam", cam)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj
    return cam_obj, ground


def frame_camera(cam_obj, obj, azimuth_deg=40.0, elev_deg=22.0, margin=1.55):
    _, _, size = world_bounds(obj)
    radius = math.sqrt(size.x ** 2 + size.y ** 2 + size.z ** 2) * 0.5
    dist = max(0.4, radius * margin / math.tan(math.radians(22)))
    az = math.radians(azimuth_deg)
    el = math.radians(elev_deg)
    target = mathutils.Vector((0.0, 0.0, size.z * 0.45))
    loc = target + mathutils.Vector((
        dist * math.cos(el) * math.sin(az),
        -dist * math.cos(el) * math.cos(az),
        dist * math.sin(el),
    ))
    cam_obj.location = loc
    direction = target - loc
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def set_wire_display(obj, wire: bool, wire_mat=None):
    if wire:
        obj.show_wire = True
        obj.display_type = "WIRE"
    else:
        obj.show_wire = False
        obj.display_type = "TEXTURED"


def render_view(cam_obj, obj, filepath: Path, azimuth=40.0, wire=False):
    frame_camera(cam_obj, obj, azimuth_deg=azimuth)
    if wire:
        # Use a simple clay/wire look: workbench is more reliable for wire,
        # but we stay on Cycles and switch to a dark clay + edge via display.
        # Prefer Workbench for the wire frame shot.
        scene = bpy.context.scene
        prev = scene.render.engine
        scene.render.engine = "BLENDER_WORKBENCH"
        sh = scene.display.shading
        sh.light = "STUDIO"
        sh.color_type = "SINGLE"
        sh.single_color = (0.22, 0.20, 0.18)
        sh.show_object_outline = True
        sh.object_outline_color = (0.95, 0.90, 0.80)
        sh.show_shadows = False
        sh.show_cavity = True
        try:
            sh.cavity_type = "BOTH"
        except Exception:
            pass
        obj.hide_render = False
        scene.render.filepath = str(filepath)
        bpy.ops.render.render(write_still=True)
        scene.render.engine = prev
    else:
        scene = bpy.context.scene
        scene.render.filepath = str(filepath)
        bpy.ops.render.render(write_still=True)


# ---------------------------------------------------------------------------
# Per-prop pipeline
# ---------------------------------------------------------------------------

def process_prop(src: Path, cfg: dict) -> dict:
    stem = src.stem
    export_stem = cfg.get("export_stem", stem)
    log(f"\n======== {stem}  →  {export_stem} ========")
    reset_scene()
    bpy.ops.import_scene.gltf(filepath=str(src))

    src_meshes = mesh_objects()
    src_tris = sum(triangle_count(o) for o in src_meshes)
    src_mesh_count = len(src_meshes)
    log(f"  imported {src_mesh_count} mesh(es), {src_tris} tris")

    obj = join_meshes()
    obj.name = export_stem
    apply_transforms(obj)
    orient_note = ensure_z_up(obj)
    scale_factor = scale_to_target(obj, cfg)
    origin_to_bottom_center(obj)
    clean = delete_loose_and_tiny_islands(obj)
    tris_after_clean = triangle_count(obj)
    log(f"  scale x{scale_factor:.4f} ({orient_note}); after clean {tris_after_clean} tris, "
        f"removed {clean['deleted_islands']} tiny islands ({clean['deleted_faces']} faces)")

    protect_info = None
    if cfg.get("protect") == "oar":
        protect_info = assign_protect_oar(obj)

    mn, mx, size = world_bounds(obj)
    # keep an un-decimated copy for the comparison render (already scaled + cleaned)
    src_copy = duplicate_object(obj, f"{export_stem}_SOURCE")
    src_copy.hide_render = True
    src_copy.hide_set(True)

    uv_before = inspect_uvs(obj)
    images = downscale_images(export_stem)
    mat_name = rename_material(export_stem)

    lod0_target = int(cfg["lod0"])
    protect_group = "Protect" if protect_info else None
    lod0 = duplicate_object(obj, f"{export_stem}_LOD0")
    lod0_tris = decimate_to(lod0, lod0_target, protect_group=protect_group)
    uv_lod0 = inspect_uvs(lod0)
    log(f"  LOD0 {lod0_tris} tris (target {lod0_target}); UV zero-area {uv_lod0.get('zero_area_pct')}%")

    lod1_target = max(400, int(round(lod0_tris * LOD1_FRACTION)))
    # Decimate from the high-res mesh (not from LOD0) so the protect group still applies.
    lod1 = duplicate_object(obj, f"{export_stem}_LOD1")
    lod1_tris = decimate_to(lod1, lod1_target, protect_group=protect_group)
    uv_lod1 = inspect_uvs(lod1)
    log(f"  LOD1 {lod1_tris} tris (target {lod1_target}); UV zero-area {uv_lod1.get('zero_area_pct')}%")

    # hide source + lod1 while we export lod0, etc.
    for o, path_glb, path_fbx in (
        (lod0, OUT_DIR / f"{export_stem}_LOD0.glb", OUT_DIR / f"{export_stem}_LOD0.fbx"),
        (lod1, OUT_DIR / f"{export_stem}_LOD1.glb", OUT_DIR / f"{export_stem}_LOD1.fbx"),
    ):
        for other in mesh_objects():
            other.select_set(False)
            other.hide_set(other is not o)
            other.hide_render = other is not o
        o.hide_set(False)
        o.hide_render = False
        export_glb(o, path_glb)
        export_fbx(o, path_fbx)
        log(f"  wrote {path_glb.name} ({path_glb.stat().st_size} bytes), {path_fbx.name} ({path_fbx.stat().st_size} bytes)")

    # ---- previews (source vs LOD0, plus a short turntable of LOD0) ----
    # Re-reveal objects we need, hide the rest
    # The current file still has all three meshes and the downscaled textures.
    for o in mesh_objects():
        o.hide_set(True)
        o.hide_render = True

    cam_obj, ground = setup_preview_scene()
    RAW_DIR.mkdir(parents=True, exist_ok=True)

    def show(o):
        for x in mesh_objects():
            vis = x is o
            if x.name == "PreviewGround":
                x.hide_set(False)
                x.hide_render = False
                continue
            x.hide_set(not vis)
            x.hide_render = not vis

    show(src_copy)
    src_copy.hide_set(False)
    src_copy.hide_render = False
    ground.hide_set(False)
    ground.hide_render = False
    render_view(cam_obj, src_copy, RAW_DIR / f"{export_stem}_src.png", azimuth=40.0, wire=False)

    show(lod0)
    lod0.hide_set(False)
    lod0.hide_render = False
    ground.hide_set(False)
    ground.hide_render = False
    render_view(cam_obj, lod0, RAW_DIR / f"{export_stem}_lod0.png", azimuth=40.0, wire=False)
    render_view(cam_obj, lod0, RAW_DIR / f"{export_stem}_lod0_wire.png", azimuth=40.0, wire=True)

    for az in (0, 45, 90, 180, 270):
        render_view(cam_obj, lod0, RAW_DIR / f"{export_stem}_lod0_{az:03d}.png", azimuth=float(az), wire=False)

    mn, mx, size = world_bounds(lod0)
    rec = {
        "name": export_stem,
        "source_stem": stem,
        "source": src.name,
        "source_bytes": src.stat().st_size,
        "source_tris": src_tris,
        "source_mesh_count": src_mesh_count,
        "tris_after_clean": tris_after_clean,
        "clean": clean,
        "orient": orient_note,
        "scale_factor": scale_factor,
        "target": cfg,
        "size_m": {"x": round(size.x, 4), "y": round(size.y, 4), "z": round(size.z, 4)},
        "bounds_min": [round(v, 4) for v in mn],
        "bounds_max": [round(v, 4) for v in mx],
        "origin": "bottom-center at world origin, +Z up (Blender / UE)",
        "lod0_tris": lod0_tris,
        "lod1_tris": lod1_tris,
        "lod0_target": lod0_target,
        "lod1_target": lod1_target,
        "uv_before": uv_before,
        "uv_lod0": uv_lod0,
        "uv_lod1": uv_lod1,
        "material": mat_name,
        "textures": images,
        "outputs": {
            "lod0_glb": f"{export_stem}_LOD0.glb",
            "lod1_glb": f"{export_stem}_LOD1.glb",
            "lod0_fbx": f"{export_stem}_LOD0.fbx",
            "lod1_fbx": f"{export_stem}_LOD1.fbx",
        },
        "protect": protect_info,
    }
    return rec


def discover(only: list[str]) -> list[Path]:
    files = sorted(MODELS_DIR.glob("SM_*.glb"))
    # do not pick up anything already in gameready/
    files = [p for p in files if p.parent.resolve() == MODELS_DIR.resolve()]
    stems = {p.stem for p in files}
    # v2 replaces the original anchor in GameReady — don't also process v1.
    if "SM_Anchor_v2" in stems and "SM_Anchor" in stems:
        files = [p for p in files if p.stem != "SM_Anchor"]
        log("Skipping SM_Anchor.glb; SM_Anchor_v2.glb will be exported as SM_Anchor")
    if only:
        want = set(only)
        files = [p for p in files if p.stem in want]
        missing = want - {p.stem for p in files}
        for m in missing:
            log(f"WARNING: --only {m} not found in {MODELS_DIR}")
    return files


def compose_previews(records: list[dict]) -> Path:
    """Build per-prop comparison images and a contact / turntable sheet. Uses PIL."""
    from PIL import Image, ImageDraw, ImageFont

    def _font(candidates, size):
        for fp in candidates:
            if Path(fp).exists():
                try:
                    return ImageFont.truetype(fp, size)
                except Exception:
                    continue
        return ImageFont.load_default()

    bold = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        r"C:\Windows\Fonts\arialbd.ttf",
        r"C:\Windows\Fonts\segoeuib.ttf",
        r"C:\Windows\Fonts\calibrib.ttf",
    ]
    regular = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        r"C:\Windows\Fonts\arial.ttf",
        r"C:\Windows\Fonts\segoeui.ttf",
        r"C:\Windows\Fonts\calibri.ttf",
    ]
    font_title = _font(bold, 28)
    font = _font(bold, 18)
    font_s = _font(regular, 14)

    def load(p, size=None):
        im = Image.open(p).convert("RGB")
        if size:
            im = im.resize(size, Image.Resampling.LANCZOS)
        return im

    def label_bar(w, text, sub=""):
        bar = Image.new("RGB", (w, 48), (24, 22, 20))
        d = ImageDraw.Draw(bar)
        d.text((12, 6), text, fill=(236, 224, 200), font=font)
        if sub:
            d.text((12, 28), sub, fill=(168, 156, 136), font=font_s)
        return bar

    contact_tiles = []
    for rec in records:
        stem = rec["name"]
        src_p = RAW_DIR / f"{stem}_src.png"
        lod_p = RAW_DIR / f"{stem}_lod0.png"
        wire_p = RAW_DIR / f"{stem}_lod0_wire.png"
        if not (src_p.exists() and lod_p.exists()):
            continue
        tile = 640
        a = load(src_p, (tile, tile))
        b = load(lod_p, (tile, tile))
        c = load(wire_p, (tile, tile)) if wire_p.exists() else Image.new("RGB", (tile, tile), (20, 18, 16))
        pad, bar_h = 12, 48
        W = pad * 4 + tile * 3
        H = bar_h * 2 + tile + pad * 2
        canvas = Image.new("RGB", (W, H), (28, 25, 22))
        d = ImageDraw.Draw(canvas)
        canvas.paste(label_bar(W, f"{stem}   ·   game-ready check",
                               f"source {rec['source_tris']:,} tris  →  LOD0 {rec['lod0_tris']:,}  ·  "
                               f"LOD1 {rec['lod1_tris']:,}  ·  "
                               f"{rec['size_m']['x']:.2f} × {rec['size_m']['y']:.2f} × {rec['size_m']['z']:.2f} m"),
                     (0, 0))
        for i, (im, cap) in enumerate(((a, "Source (scaled, pre-decimate)"),
                                       (b, "LOD0 textured"),
                                       (c, "LOD0 wire"))):
            x = pad + i * (tile + pad)
            y = bar_h + 8
            canvas.paste(im, (x, y))
            d.text((x, y + tile + 6), cap, fill=(168, 156, 136), font=font_s)
        out = PREV_DIR / f"{stem}_compare.png"
        canvas.save(out, "PNG")
        contact_tiles.append(canvas.resize((W // 2, H // 2), Image.Resampling.LANCZOS))
        log(f"  preview {out}")

        # turntable strip
        frames = []
        for az in (0, 45, 90, 180, 270):
            p = RAW_DIR / f"{stem}_lod0_{az:03d}.png"
            if p.exists():
                frames.append(load(p, (512, 512)))
        if frames:
            pad = 8
            tw = pad + len(frames) * (512 + pad)
            th = 512 + 56
            strip = Image.new("RGB", (tw, th), (28, 25, 22))
            sd = ImageDraw.Draw(strip)
            sd.text((pad, 10), f"{stem} LOD0 turntable", fill=(236, 224, 200), font=font)
            for i, fr in enumerate(frames):
                strip.paste(fr, (pad + i * (512 + pad), 44))
            strip.save(PREV_DIR / f"{stem}_turntable.png", "PNG")

    if not contact_tiles:
        return PREV_DIR / "SM_Props_GameReady.png"
    # stack all comparison half-res tiles
    W = max(t.size[0] for t in contact_tiles)
    header = 72
    H = header + sum(t.size[1] for t in contact_tiles) + 16 * (len(contact_tiles) + 1)
    sheet = Image.new("RGB", (W, H), (22, 20, 18))
    d = ImageDraw.Draw(sheet)
    d.text((20, 18), "Tidebound  —  Game-ready props (source vs LOD0)", fill=(236, 224, 200), font=font_title)
    d.text((20, 50), "Tripo source decimated with Blender (4.5 LTS or 5.3)  ·  original textures kept, resized to 1024",
           fill=(168, 156, 136), font=font_s)
    y = header
    for t in contact_tiles:
        sheet.paste(t, (0, y))
        y += t.size[1] + 16
    out = PREV_DIR / "SM_Props_GameReady.png"
    sheet.save(out, "PNG")
    log(f"  contact {out} {sheet.size}")
    return out


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    opts = parse_args(argv)
    configure_paths(opts["models_dir"], opts["out_dir"])
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    PREV_DIR.mkdir(parents=True, exist_ok=True)
    RAW_DIR.mkdir(parents=True, exist_ok=True)

    files = discover(opts["only"])
    if not files:
        log("No SM_*.glb files to process.")
        return

    records = []
    # resume: if outputs exist and not --force, skip (but still include stats if present)
    existing_stats = {}
    if STATS_PATH.exists():
        try:
            existing_stats = {r["name"]: r for r in json.loads(STATS_PATH.read_text()).get("props", [])}
        except Exception:
            existing_stats = {}

    for src in files:
        stem = src.stem
        cfg = PROPS.get(stem)
        export_stem = (cfg or {}).get("export_stem", stem)
        lod0 = OUT_DIR / f"{export_stem}_LOD0.glb"
        # Always redo when a v2 (or any export_stem alias) is replacing an older file.
        replacing = export_stem != stem
        if lod0.exists() and not opts["force"] and not replacing:
            log(f"SKIP {stem} (already in gameready/; pass --force to redo)")
            if export_stem in existing_stats:
                records.append(existing_stats[export_stem])
            continue
        if cfg is None:
            log(f"  no named config for {stem}; using default heuristic {DEFAULT_PROP}")
            cfg = dict(DEFAULT_PROP)
        else:
            cfg = dict(cfg)
        if opts["dim"]:
            cfg["dim"] = opts["dim"]
        if opts["meters"] is not None:
            cfg["meters"] = opts["meters"]
        if opts["lod0"] is not None:
            cfg["lod0"] = int(opts["lod0"])
        rec = process_prop(src, cfg)
        records.append(rec)

    # re-compose previews for everything we have stats for (plus freshly processed)
    # If we skipped, raw frames may already exist.
    names_this_run = [r["name"] for r in records]
    # keep stats for props not processed in this run
    by = {r["name"]: r for r in records}
    for name, rec in existing_stats.items():
        if name not in by:
            records.append(rec)
    records.sort(key=lambda r: r["name"])
    contact = None
    try:
        contact = compose_previews(records)
    except Exception as e:
        log(f"compose_previews skipped ({type(e).__name__}: {e}). Raw frames are in {RAW_DIR}.")
        log("Re-run compose with system Python (Pillow) if Blender lacks PIL. Raw frames are in previews/raw/.")

    payload = {
        "blender": bpy.app.version_string,
        "texture_size": TEXTURE_SIZE,
        "lod1_fraction": LOD1_FRACTION,
        "outputs": str(OUT_DIR),
        "preview": str(contact) if contact else str(PREV_DIR / "SM_Props_GameReady.png"),
        "props": records,
        "processed": names_this_run,
    }
    STATS_PATH.write_text(json.dumps(payload, indent=2))
    log(f"\nStats → {STATS_PATH}")
    log("Done.")


if __name__ == "__main__":
    main()
