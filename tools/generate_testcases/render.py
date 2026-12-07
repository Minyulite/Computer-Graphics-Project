"""Preview rendering: a small z-buffer rasteriser for meshes and matplotlib heatmap figures.

Front faces (outward normal toward the camera) are blue-grey; back faces are orange, which
exposes flipped orientation or an inside view through a hole. The slice plane is drawn as a
translucent green quad.
"""
from __future__ import annotations

import io
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

HEAT_CMAP = matplotlib.colormaps["viridis"].copy()
HEAT_CMAP.set_under("#ff00ff")   # w < 0
HEAT_CMAP.set_over("#ff3b30")    # w > 1
# Small tolerance so float64 round-off (|w - 0| ~ 1e-16) is not flagged as out of range.
HEAT_RANGE = (-1e-3, 1.0 + 1e-3)


def _camera(V, az_deg, el_deg, W, H):
    az, el = np.radians(az_deg), np.radians(el_deg)
    d = np.array([np.cos(el) * np.cos(az), np.cos(el) * np.sin(az), np.sin(el)])  # toward camera
    right = np.cross([0, 0, 1.0], d)
    right /= np.linalg.norm(right)
    up = np.cross(d, right)
    c = (V.min(0) + V.max(0)) / 2
    p = (V - c) @ np.stack([right, up, d], axis=1)
    span = p[:, :2].max(0) - p[:, :2].min(0)
    scale = 0.9 * min(W / span[0], H / span[1])
    mid = (p[:, :2].max(0) + p[:, :2].min(0)) / 2
    return dict(d=d, right=right, up=up, c=c, scale=scale, mid=mid, W=W, H=H)


def _project(cam, P):
    p = (P - cam["c"]) @ np.stack([cam["right"], cam["up"], cam["d"]], axis=1)
    x = cam["W"] / 2 + (p[:, 0] - cam["mid"][0]) * cam["scale"]
    y = cam["H"] / 2 - (p[:, 1] - cam["mid"][1]) * cam["scale"]
    return x, y, p[:, 2]


def render_mesh(V, F, size=(960, 540), az=-58, el=28, plane=None, bg=(0.97, 0.97, 0.98)):
    """Return an HxWx3 float image. `plane` is a (4,3) array of slice-rectangle corners."""
    W, H = size
    cam = _camera(V if plane is None else np.concatenate([V, plane]), az, el, W, H)
    x, y, z = _project(cam, V)
    tri = V[F]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-300)
    facing = n @ cam["d"]
    light = cam["d"] * 0.7 + cam["right"] * -0.45 + cam["up"] * 0.55
    light /= np.linalg.norm(light)
    diff = np.abs(n @ light)
    shade = 0.28 + 0.72 * diff
    front = np.array([0.55, 0.68, 0.85])
    back = np.array([0.96, 0.55, 0.18])

    zbuf = np.full((H, W), -np.inf)
    img = np.empty((H, W, 3))
    img[:] = bg
    X, Y, Z = x[F], y[F], z[F]
    for t in range(len(F)):
        xs, ys, zs = X[t], Y[t], Z[t]
        x0, x1 = max(int(np.floor(xs.min())), 0), min(int(np.ceil(xs.max())), W - 1)
        y0, y1 = max(int(np.floor(ys.min())), 0), min(int(np.ceil(ys.max())), H - 1)
        if x1 < x0 or y1 < y0:
            continue
        px = np.arange(x0, x1 + 1) + 0.5
        py = (np.arange(y0, y1 + 1) + 0.5)[:, None]
        den = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
        if abs(den) < 1e-12:
            continue
        l0 = ((ys[1] - ys[2]) * (px - xs[2]) + (xs[2] - xs[1]) * (py - ys[2])) / den
        l1 = ((ys[2] - ys[0]) * (px - xs[2]) + (xs[0] - xs[2]) * (py - ys[2])) / den
        l2 = 1 - l0 - l1
        inside = (l0 >= -1e-9) & (l1 >= -1e-9) & (l2 >= -1e-9)
        if not inside.any():
            continue
        depth = l0 * zs[0] + l1 * zs[1] + l2 * zs[2]
        sub = zbuf[y0:y1 + 1, x0:x1 + 1]
        win = inside & (depth > sub)
        if not win.any():
            continue
        sub[win] = depth[win]
        col = (front if facing[t] > 0 else back) * shade[t]
        img[y0:y1 + 1, x0:x1 + 1][win] = col

    if plane is not None:
        px_, py_, pz_ = _project(cam, plane)
        green = np.array([0.10, 0.75, 0.35])
        for tri_idx in ((0, 1, 2), (0, 2, 3)):
            xs, ys, zs = px_[list(tri_idx)], py_[list(tri_idx)], pz_[list(tri_idx)]
            x0, x1 = max(int(xs.min()), 0), min(int(np.ceil(xs.max())), W - 1)
            y0, y1 = max(int(ys.min()), 0), min(int(np.ceil(ys.max())), H - 1)
            pxg = np.arange(x0, x1 + 1) + 0.5
            pyg = (np.arange(y0, y1 + 1) + 0.5)[:, None]
            den = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
            l0 = ((ys[1] - ys[2]) * (pxg - xs[2]) + (xs[2] - xs[1]) * (pyg - ys[2])) / den
            l1 = ((ys[2] - ys[0]) * (pxg - xs[2]) + (xs[0] - xs[2]) * (pyg - ys[2])) / den
            l2 = 1 - l0 - l1
            inside = (l0 >= 0) & (l1 >= 0) & (l2 >= 0)
            depth = l0 * zs[0] + l1 * zs[1] + l2 * zs[2]
            vis = inside & (depth >= zbuf[y0:y1 + 1, x0:x1 + 1] - 1e-9)
            region = img[y0:y1 + 1, x0:x1 + 1]
            region[vis] = 0.62 * region[vis] + 0.38 * green
        # outline
        loop = np.append(np.arange(4), 0)
        for a, b in zip(loop[:-1], loop[1:]):
            for s in np.linspace(0, 1, 800):
                xx = int(px_[a] + (px_[b] - px_[a]) * s)
                yy = int(py_[a] + (py_[b] - py_[a]) * s)
                if 0 <= xx < W and 0 <= yy < H:
                    img[yy, xx] = green * 0.8
    return np.clip(img, 0, 1)


def slice_corners(sl: dict) -> np.ndarray:
    o, u, v = (np.asarray(sl[k], float) for k in ("origin", "axis_u", "axis_v"))
    ex, ey = sl["extent"]
    return np.array([o + sx * ex / 2 * u + sy * ey / 2 * v for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))])


def heat_rgb(w: np.ndarray) -> np.ndarray:
    """Colour-map a [rows(v), cols(u)] winding grid; row 0 = smallest v. Returns uint8 RGB."""
    norm = matplotlib.colors.Normalize(*HEAT_RANGE, clip=False)
    return (HEAT_CMAP(norm(w))[..., :3] * 255).astype(np.uint8)


def png_bytes(rgb: np.ndarray) -> bytes:
    buf = io.BytesIO()
    plt.imsave(buf, rgb, format="png")
    return buf.getvalue()


def colorbar_png() -> bytes:
    g = np.linspace(0, 1, 256)[None, :].repeat(14, 0)
    return png_bytes(heat_rgb(g))


def case_figure(title: str, subtitle: str, V, F, sl, wgrid, out_png: Path, view=(-58, 28)) -> None:
    img = render_mesh(V, F, plane=slice_corners(sl), az=view[0], el=view[1])
    ex, ey = sl["extent"]
    o, u, v = (np.asarray(sl[k], float) for k in ("origin", "axis_u", "axis_v"))
    fig, ax = plt.subplots(1, 2, figsize=(15, 5.4), gridspec_kw={"width_ratios": [1.0, 1.0]})
    ax[0].imshow(img)
    ax[0].set_title("mesh (blue = outward face, orange = back face) + slice plane", fontsize=9)
    ax[0].axis("off")
    im = ax[1].imshow(wgrid, origin="lower", cmap=HEAT_CMAP, vmin=HEAT_RANGE[0], vmax=HEAT_RANGE[1],
                      extent=[-ex / 2, ex / 2, -ey / 2, ey / 2], interpolation="nearest")
    ax[1].set_title("CPU float64 brute-force winding number on slice", fontsize=9)
    ax[1].set_xlabel("along axis_u"); ax[1].set_ylabel("along axis_v")
    cb = fig.colorbar(im, ax=ax[1], extend="both", fraction=0.04, pad=0.02)
    cb.set_label("w(q)   (0 outside, 1 inside)")
    fig.suptitle(f"{title}\n{subtitle}", fontsize=11)
    fig.tight_layout()
    out_png.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(out_png, dpi=110)
    plt.close(fig)


def family_montage(title: str, items: list[tuple[str, np.ndarray, dict]], out_png: Path, ncols: int = 3) -> None:
    """items: (label, wgrid, sl). Heatmaps share one colour scale."""
    n = len(items)
    nrows = (n + ncols - 1) // ncols
    fig, axes = plt.subplots(nrows, ncols, figsize=(5.2 * ncols, 3.2 * nrows + 0.6), squeeze=False)
    im = None
    for ax in axes.ravel():
        ax.axis("off")
    for ax, (label, w, sl) in zip(axes.ravel(), items):
        ex, ey = sl["extent"]
        im = ax.imshow(w, origin="lower", cmap=HEAT_CMAP, vmin=HEAT_RANGE[0], vmax=HEAT_RANGE[1],
                       extent=[-ex / 2, ex / 2, -ey / 2, ey / 2], interpolation="nearest")
        ax.set_title(label, fontsize=9)
        ax.axis("on"); ax.tick_params(labelsize=7)
    fig.suptitle(title, fontsize=12)
    fig.tight_layout(rect=(0, 0, 0.93, 0.95))
    cax = fig.add_axes([0.94, 0.15, 0.012, 0.7])
    fig.colorbar(im, cax=cax, extend="both").set_label("w(q)")
    out_png.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(out_png, dpi=100)
    plt.close(fig)
