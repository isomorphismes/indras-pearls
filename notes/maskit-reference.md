# Belmonte’s Maskit slider

The [reference fixture](../tests/reference/maskit.json) records an opening
state, a trip to the midpoint and back, then three other positions.
The [host replay](../tests/reference/replay-maskit.cjs) drives the upstream
input listener. It captures the parameters, packed uniforms and Canvas image
handed to the upload call. A separate calculation follows test points through
the resulting classification maps.

| State | Fraction passed to the renderer | Real and imaginary parts of μ | Canvas pixels |
|---|---|---|---|
| Initial | 0/1 | 0, 2 | 2048 × 2048 |
| 1.00 | 1/2 | 1, 1.7320508075688774 | 2048 × 1182 |
| Return to 0 | 0/50 | 0, 2 | 2048 × 2048 |
| 0.50 | 3/10 | 0.5, 1.6583123951777 | 2048 × 1358 |
| 1.50 | 7/10 | 1.5, 1.6583123951777 | 2048 × 970 |
| 2.00 | 1/1 | 2, 2 | 2048 × 1024 |

The two zero states generate identical classifier bytes. Retain both fractions
to catch a missed callback. For an intermediate slider position the real part
stays at the selected hundredth. The neighboring boundary samples can raise
the imaginary component. For example 0.99 gives 9/19 and 1.01 gives 21/40,
both with imaginary component 1.7061185162044192. The labels round these
values. Read the actual packet.

## Reproduce the host measurement

The upstream releases are [April 20](https://github.com/philogb/page/tree/d29fb3ba2c7556b5e5de89507e0a33d01d88402e/indraspearls/js)
and [May 3](https://github.com/philogb/page/tree/a79569c45558de0f9313c3a8e70712c863931dbc/indraspearls/js).
Use the runtime and main files referenced by the same revision’s HTML.
Supply these externally. The script checks both SHA-256 values before running
the selected code. No upstream source or texture assets ship with the test.

Run off-device with Node 24.24.0 and `@napi-rs/canvas` 0.1.100 on Linux x86-64.
The commands take a checkout of this app and separate read-only upstream
checkouts. The path variables below stand for absolute checkout roots.

```sh
node "$APP/tests/reference/replay-maskit.cjs" \
  "$APRIL/indraspearls/js/runtime.ec5d408aedef8253d3cb.bundle.js" \
  "$APRIL/indraspearls/js/main.89632874201c3af9711e.bundle.js"
node "$APP/tests/reference/replay-maskit.cjs" \
  "$MAY/indraspearls/js/runtime.ec5d408aedef8253d3cb.bundle.js" \
  "$MAY/indraspearls/js/main.80904a20a8deb318f4a7.bundle.js"
```

Both runs check the 201 real-part settings at the renderer input and the
six complete host states above. Append an empty directory path to write
the six raw, top-row-first RGBA8 buffers and a headerless `slider.tsv`.
Its columns are tick, numerator, denominator, real part and imaginary part.
For instance `null.rgba` is the opening frame’s classifier, `0.rgba` the
return. Append `--all` after that directory to build all 201 classifiers and
check the digest of `sweep-all.jsonl`. Allow about 70 MiB of output space.
Each record includes bounds, dimensions, classifier digest and integer
texels sampled every 64 pixels from (32, 32). Keep only binary RGBA
samples where eight surrounding probes eight texels away agree. This
gives 113,669 probes. The six pinned raw digests and the broad digest
describe this Skia implementation. A different rasterizer needs a separate
comparison of interiors and antialiased boundaries.

The replay inserts an observation point in memory before browser startup,
provides inert UI elements and a real Skia canvas, and intercepts uniform
writes and pending image uploads. The six cases execute the original host
group and polygon construction. The independent numerical check starts
with points already projected into the mathematical plane. Browser layout,
WGSL execution, final palettes, displayed frames, and physical C67 operation
remain outside this test.

## Check the calculation before comparing images

For μ = u + iv the packed trace is v − iu. The first map sends z to
μ + 1/z. Its inverse sends z to 1/(z − μ). The other generator remains
translation by 2. Within the vertical strip, subtract a multiple of 2 from
x so that x − uy/v lies in [−1, 1). Sample the classifier using its bounds.
Green adds 2 to the real coordinate. Blue subtracts 2. Exit above v or
below zero before applying a generator. Red selects the inverse.

At the midpoint, starting at i gives approximately −0.65108474 + 0.47662711i
and returns to i on the next step. At 1.50 the point −1.75 + 1.25i wraps
to a real coordinate of 0.25, then shifts to 2.25 before the inverse map.
The point −0.75 + 0.5i wraps to 1.25, then shifts to −0.75 before the
forward map. These two probes distinguish the shift signs. The replay
requires the four texels under each bilinear sample to agree, exact branch
decisions and absolute error at most 10⁻¹² for the short host calculations.
This bound applies to the double-precision probes only.

## Compare the Android calculation and shader

Build the ICK test target `build/host/maskit-scene`. Pass the generated
`sweep-all.jsonl` and the test executable to
[`compare-maskit-map.cjs`](../tests/reference/compare-maskit-map.cjs). On the
tested host, the native C core agreed on all 113,669 interior RGBA samples and
all 201 fraction choices, dimensions and float32 bounds. The maximum error
in the double-precision μ comparison was 4.45 × 10⁻¹⁶. Canvas and native
antialiasing can differ near polygon edges.

The optional `test-maskit-gles` make target runs the production shader in a
surfaceless GLES context. The pinned May WGSL comparison executed the
original shader on Dawn 0.6.2 with Mesa software Vulkan. It compared
385 × 385 diagnostic images of escape side and iteration, with counts of
14 or more grouped together. Across the opening, four slider positions
and a dragged view, 522 of 889,350 pixels disagreed with the native Mesa
GLES shader. The largest difference in any one image was 229 of 148,225.
These figures describe orbit decisions under the tested projection. Android
uses its own colors and the physical C67 still needs to be measured.

To repeat one WGSL comparison, run the built `maskit-gles` executable
with an empty capture directory argument. Pass the May main bundle, the
host replay classifier directory, the GLES capture directory and the case
name to [`compare-maskit.mjs`](../tests/reference/compare-maskit.mjs). The
cases are `opening`, `zero`, `half`, `one`, `shift`, `two` and `camera`.
The comparator expects the `webgpu` 0.6.2 Node package and a Vulkan adapter.
Use a fresh invocation per case.

## Remaining visual comparison

Run the unmodified page with a WebGPU adapter. Reach the slider through the
Limit Sets transition, wait for motion to settle, and capture the actual
rotation, phase, drag and both palette uniforms. The host test observes
palette packets [6, 0, 1, 1] and [6, 1, 1, 1] during initialization. Keep
camera state fixed between slider stops. Verify the predicted 394-square
canvas backing and 197-square CSS presentation at both 321 × 197 and
197 × 321 CSS viewports. Preserve the reference image and numeric inputs
before any comparison. Include a held-out setting, the return to zero and
a separate May camera drag that leaves the group unchanged.

Check classifier orientation, interpolation, the first divergent branch,
escape side and escape iteration before attributing RGB differences to
color. Include the 250-iteration case. Keep color or projection changes
separate from group changes. A moving slider or a changed frame digest
alone cannot establish these results.
