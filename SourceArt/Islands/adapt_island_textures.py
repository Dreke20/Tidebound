"""Adapt the Poly Haven CC0 island textures toward the Tidebound hand-painted look (Phase 3 T1).

Reads SourceArt/Downloads/polyhaven/<id>/<id>_{diff,nor_dx,arm}_2k.jpg and writes SourceArt/Islands/T_Island_<Name>_{D,N,ARM}.png:
- Colour (D): a median filter drops photoscan grain; each channel is pulled toward a target mean taken from
  TB_KF11_material_swatches.png (warm golden sand, grey-green stone) with its contrast reduced.
- Normal (N, DirectX green): blurred and flattened so only the broad forms remain.
- ARM (AO, roughness, metal): copied unchanged.
Run: python -P adapt_island_textures.py   (needs Pillow and numpy)
"""
import os
import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "Downloads", "polyhaven")

# id -> (output name, target mean sRGB, contrast kept, median size, normal strength, colour variation kept)
SETS = {
    "sand_01": ("Sand", (168, 136, 92), 0.75, 5, 0.6, 0.5),
    "coast_sand_01": ("WetSand", (116, 94, 66), 0.75, 5, 0.6, 0.5),
    "aerial_grass_rock": ("Grass", (84, 96, 58), 0.8, 3, 0.7, 1.0),
    "mossy_rock": ("MossRock", (90, 88, 68), 0.8, 3, 0.8, 0.6),
    "rock_face_03": ("Cliff", (128, 108, 82), 0.8, 3, 0.8, 0.5),
}


def colour(src, dst, target, keep, median, chroma):
    im = Image.open(src).convert("RGB").filter(ImageFilter.MedianFilter(median))
    a = np.asarray(im).astype(np.float32)
    mean = a.reshape(-1, 3).mean(0)
    lum = a.mean(2, keepdims=True)
    # Keep most of the light/dark pattern, less of the per-pixel colour noise.
    detail = (lum - lum.mean()) * keep + (a - lum - (mean - mean.mean())) * chroma
    out = np.clip(np.array(target, np.float32) + detail, 0, 255).astype(np.uint8)
    Image.fromarray(out).save(dst)


def normal(src, dst, strength):
    im = Image.open(src).convert("RGB").filter(ImageFilter.GaussianBlur(1.5))
    n = np.asarray(im).astype(np.float32) / 127.5 - 1.0
    n[..., :2] *= strength
    n[..., 2] = np.sqrt(np.clip(1.0 - n[..., 0] ** 2 - n[..., 1] ** 2, 0.0, 1.0))
    Image.fromarray(np.clip((n + 1.0) * 127.5, 0, 255).astype(np.uint8)).save(dst)


if __name__ == "__main__":
    for pid, (name, target, keep, median, strength, chroma) in SETS.items():
        base = os.path.join(SRC, pid, pid)
        out = os.path.join(HERE, "T_Island_" + name)
        colour(base + "_diff_2k.jpg", out + "_D.png", target, keep, median, chroma)
        normal(base + "_nor_dx_2k.jpg", out + "_N.png", strength)
        Image.open(base + "_arm_2k.jpg").convert("RGB").save(out + "_ARM.png")
        print(pid, "->", out)
