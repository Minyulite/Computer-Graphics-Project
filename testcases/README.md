# Testcase format

Each completed testcase is a directory containing `mesh.obj` and `case.json`.
The three initial case directories contain draft manifests only; their meshes,
slice settings, and evaluation parameters have not been generated or finalized.
`case.template.json` illustrates the complete shape of a manifest.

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

## Generated results

Write outputs under `results/<case-id>/<run-id>/`, separate from input cases:

- One PNG heatmap per compared method, using the same orientation and scale.
- CSV measurements for GPU times, numerical errors, and retry/fallback counts.
- Run metadata recording hardware/driver, input settings, and code revision.

PNG colors are presentation output. Compute numerical errors from winding
values before color mapping. The scaffold does not implement result export yet.
