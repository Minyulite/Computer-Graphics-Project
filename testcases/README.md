# Testcase format

Each completed testcase is a directory containing `mesh.obj` and `case.json`.
The three initial case directories contain draft manifests only; their meshes,
slice settings, and evaluation parameters have not been generated or finalized.
`case.template.json` illustrates the complete shape of a manifest.

Pending validation and benchmark concerns are recorded in
[review notes](REVIEW_NOTES.md). Implementation can proceed with the current
input contract while these testcase refinements are deferred.

## Triangle mesh: OBJ

Use a simple text subset of Wavefront OBJ:

- `v x y z` records contain finite vertex positions in world units.
- `f i j k` records contain exactly three positive, one-based vertex indices.
- Blank lines and `#` comments are allowed.
- Materials, textures, normals, negative indices, and polygon triangulation are
  outside this initial input contract. Generators must write triangles directly.
- Preserve face order and vertex order within each face: winding controls sign.
- Preserve connectivity; do not automatically weld vertices, repair holes,
  reorient faces, or normalize the mesh during loading.

For example, a single triangle can be represented as:

```obj
v 0 0 0
v 1 0 0
v 0 1 0
f 1 2 3
```

Use shared indices for intended topological connections. Duplicating indices
while retaining identical positions does not create a geometric opening.
Triangle-soup generators must make their intended connectivity and actual gaps
explicit. For non-manifold inputs, report oriented edge multiplicities rather
than assuming that every boundary is described by a simple edge-use count.

## Experiment definition: JSON

JSON contains the inputs that both compared algorithms must share. Paths are
relative to the directory containing `case.json`, not the current shell folder.

| Field | Meaning |
| --- | --- |
| `schema_version` | Input-contract version, initially `1` |
| `id` | Stable testcase identifier |
| `status` | `draft` until all necessary inputs are defined; then `ready` |
| `purpose` | The question this case investigates |
| `comparison` | Two method IDs: `brute_force`, `paper_robust`, or `ray_retry` |
| `mesh` | Relative path to the OBJ input |
| `slice` | Shared slice center, basis, extent, and pixel resolution |
| `ray_direction` | Initial unit ray direction for ray-based methods |
| `retry` | Retry threshold, alternative directions, retry cap, and fallback |
| `evaluation` | Reference precision, surface exclusion, classification, and optional known values |

Draft manifests may use `null` for unresolved fields. A future runner must reject
a draft rather than silently interpret missing inputs as benchmark defaults.
The template's numerical choices are examples, not tuned experimental settings.

### Slice and query points

`origin` is the center of the slice. `axis_u` and `axis_v` are orthogonal unit
vectors in mesh/world coordinates. `extent` is the full width and height in
world units, and `resolution` is `[width, height]` in pixels.

Sample pixel centers deterministically. For zero-based pixel `(i, j)`:

```text
q = origin
  + (((i + 0.5) / width)  - 0.5) * extent[0] * axis_u
  + (((j + 0.5) / height) - 0.5) * extent[1] * axis_v
```

Increasing image columns follows `axis_u`; increasing image rows follows
`axis_v`. Use these same points in both methods and the reference; do not move
the query point to avoid a difficult intersection. Queries exactly on the mesh
surface need separate handling and must not be treated as ordinary interior or
exterior reference samples.

### Retry parameters

`barycentric_epsilon` is a dimensionless warning threshold for the smallest
triangle barycentric weight. `max_retries` excludes the initial attempt.
`directions` lists deterministic alternative unit directions; it must contain
at least `max_retries` entries. `fallback` is initially `brute_force`.

Changing direction requires a matching boundary-cone calculation. An unflagged
attempt is not a proof that no intersection was missed. Report fallback cost
within the retry method's total measured cost.

For comparisons without `ray_retry`, `retry` may be `null`.

### Numerical validation

`reference_precision` is initially `float64`, subject to device feature checks.
`surface_exclusion_distance` is an absolute distance in mesh/world units and
must be chosen explicitly before final evaluation. `classification_threshold`
is initially `0.5` for consistently outward-oriented inputs.

To compare algorithms rather than input rounding, the reference must evaluate
the same effective vertex and query coordinates as the GPU method being tested.
For an FP32 experiment, promote those FP32 values to FP64 for the reference.

Optional small sets of known values may be recorded in a relative CSV path
under `expected_samples`, with header `x,y,z,w_expected`. Such values can come
from analytic examples or a separately validated reference. Do not infer the
expected winding number from whether a rendered image looks plausible.

## Three testcase families

| Directory | Methods | Intended construction |
| --- | --- | --- |
| `01-typical` | Brute force vs paper with robustness | A closed mesh or a mesh with a small, controlled boundary |
| `02-edge-vertex` | Paper with robustness vs ray retries | Align rays with shared triangle edges/vertices; vary small offsets and alternate-direction difficulty |
| `03-high-boundary` | Brute force vs ray retries | Increase fragmentation and actual gaps toward disconnected triangle soup |

Record generator parameters and random seeds when procedural meshes are added.
Use parameter variants within each family rather than relying on a single image
to establish a general performance or correctness claim.

### Generated cases

All meshes, manifests and previews come from one deterministic script
(numpy + matplotlib only):

```powershell
python tools/generate_testcases/generate.py
```

Each family directory holds the primary case plus `variants/<name>/` cases with
the same layout (`case.json`, optional `mesh.obj`, `generator.json`). A
variant's `mesh` / `expected_samples` paths may point back to the family's files.
`generator.json` records the seed, shape parameters and measured edge
statistics (`|B|`, `|B|/|F|`, Euler characteristic, orientation consistency).

| Case | Mesh | Variants |
| --- | --- | --- |
| `01-typical` | Closed trefoil-knot tube, 19 200 faces, genus 1 | `small-hole`: one real opening (`|B|/|F|` ≈ 0.001) |
| `02-edge-vertex` | Octahedron on a 2^-4 lattice, 8 192 faces. Pixel pitch 2^-8 and the slice is a lattice plane, so +x rays hit edge interiors and (every 16th row) vertices. At 1920×1080 only about half the rows land exactly (see note below); the rest miss by about one FP32 ulp | `offset-1e-06` … `offset-1e-03`: slice nudged off the lattice in y and z |
| `03-high-boundary` | The 01 knot as a full triangle soup (private vertices, zero gap, `|B|/|F|` = 3) | `unweld-r0.001/0.01/0.1/1.0`: zero-gap boundary ratios; `soup-shrink-0.9/0.7`: soup with real gaps |

Proposal ablations (variants under `01-typical` and `02-edge-vertex`):

| Variant | Purpose | Notes |
| --- | --- | --- |
| `res-512`, `res-1024`, `res-1440p` | Ablation 2: query count 512², 1024², 2560×1440 (base is 1920×1080) | Same mesh. 01 uses a square extent for square resolutions. 02 keeps a dyadic pixel pitch (2^-7 at 512², else 2^-8). 512² and 1024² are 100 % exact; 2560×1440 is partly exact like 1920×1080 |
| `scale-100k`, `scale-1m` (01) | Scaling: 100 000 and 1 000 000 faces | Same knot curve and tube radius |
| `scale-131k`, `scale-2m` (02) | Scaling: n = 128 and 512 (131 072 and 2 097 152 faces) | Same octahedron and slice, so the field is identical; the lattice must stay a power of two, so there is no exact 1M version. At n = 512 every pixel row hits vertices |

Scaling meshes are not in git (`.gitignore`); create them with
`python tools/generate_testcases/generate.py --parts scaling` (several minutes,
runs after `base`). Their manifests are committed. Large variants have no
per-case PNG/HTML; see `overview-scaling.png`.

**Exactness note for 02.** The contract formula divides by the width/height.
That division is exact only for power-of-two sizes. At 1920×1080 about 53 % of
columns and 47 % of rows land exactly on the lattice (FP32 and FP64 alike);
the others are off by at most 2.4e-7 in FP32 (4.4e-16 in FP64). That still
leaves the rays on or within one ulp of an edge, which is the classic
inconsistent-rounding failure, but only `res-512` and `res-1024` guarantee
every ray hits an edge exactly. Each 02 variant records this in
`generator.json` under `pixel_alignment`.

Zero-gap unwelding changes topology but not geometry, so those variants have
exactly the winding field of case 01; the generator asserts this. Only
`small-hole` and `soup-shrink-*` have genuinely fractional fields. Their saved
samples come from `tools/generate_testcases/references.py` (checkpoint 16):
FP64 brute force at the 64 x 36 pixel centres of each case's own slice,
dropping points within the surface-exclusion distance (2,263 / 2,277 / 2,263
samples, 539-842 of them away from 0 and 1). The same script writes
`02-edge-vertex/variants/aligned-slice-64x36`, the base case-02 slice at
64 x 36 with analytic values. Its plane z = 1 is a lattice plane, so every +x
ray crosses the surface on a mesh edge. It shares the base mesh.

Resolution ablation: the `res-*` variants change the slice extent together
with the pixel count. For query-count scaling, use a base manifest with
`--resolution W H`, which keeps the extent fixed (see `docs/REPORT.md`).

Base expected samples: case 01/03 use points on the knot centreline (`w = 1`) and
outside the bounding box (`w = 0`); case 02 uses analytic values
(`|x|+|y|+|z| < 2`). All are checked against the float64 brute-force reference
when generated.

Previews in `docs/previews/`: `<case>.png` (mesh render with the slice plane +
reference heatmap), `overview-0N.png` (all variants on one colour scale), and
`<case>.html`, a self-contained WebGL2 viewer (drag to rotate, wheel to zoom,
shift+drag to pan, toggle the slice heatmap). Heatmap scale: viridis on
`[0, 1]`; magenta marks `w < -0.001`, red marks `w > 1.001`. Preview heatmaps
are sub-sampled (every 6th or 8th pixel) and are not the benchmark reference.

## Generated results

Write outputs under `results/<case-id>/<run-id>/`, separate from input cases:

- One PNG heatmap per compared method, using the same orientation and scale.
- CSV measurements for GPU times, numerical errors, and retry/fallback counts.
- Run metadata recording hardware/driver, input settings, and code revision.

PNG colors are presentation output. Compute numerical errors from winding
values before color mapping. The scaffold does not implement result export yet.
