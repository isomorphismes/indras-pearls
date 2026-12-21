# Indra’s Pearls · Three rasters and two Android builds

Open **Indra-pixels.html** in a browser with WebAssembly and JavaScript enabled. It works offline. The left panel executes Daniel Gulotta’s published Wasm through the original glue. The other panels replay exact C output. Choose **Four points · 3 × 2**, then **B · downward drag**. The toggle reveals both complete Android screenshots. All pixel measurements run at the original resolution before display scaling.

For a fresh run including C, see [Reproduction](#reproduction). The diagnostic does not modify the app. It uses the mathematical core shared by the two Android builds.

## What changed

| Boundary | Evidence and conclusion |
| --- | --- |
| Inherited from Gulotta | [Rust projection](https://github.com/isomorphismes/kleinian-groups/blob/117dc5f34353e98cfae2f12bf386db5862110d92/kleinian/src/window.rs) maps real to x and imaginary to y. [Rust drawing](https://github.com/isomorphismes/kleinian-groups/blob/117dc5f34353e98cfae2f12bf386db5862110d92/kleinian-web/src/lib.rs#L25-L39) uses `x * height + y` and supplies the ordinary dimensions to ImageData. The deployed example sets the same canvas width and height. This permutes a rectangle and transposes a square. Neither black counts nor a nonblank test detects it. |
| Historical C | [original_kleinian.c](https://github.com/isomorphismes/indras-pearls/blob/ca3870349994b2fa617c55a1879fb956b8f17711/android/app/src/main/cpp/original_kleinian.c#L574-L618) preserves the index. Its generator, heap, bounds and historic raster source are byte-identical between November 5 and 10. The app translates the default `oi` family. It adds finite/range checks and uses different complex arithmetic. It does not implement the web app’s other two families. |
| Android presentation | The old upload consumed the historical bytes directly. [original_android_raster.c](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/android/app/src/main/cpp/original_android_raster.c#L25-L44) writes `y * width + x` from the very same points. Keep the [existing shader Y conversion](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/android/app/src/main/cpp/original_texture_renderer.c#L72-L75). Android screenshots already start at the top. A raw bottom-up GL readback needs conversion once. |
| Android input | The web app draws on a button click. The [former native handler](https://github.com/isomorphismes/indras-pearls/blob/ca3870349994b2fa617c55a1879fb956b8f17711/android/app/src/main/cpp/native_app_glue_stub.c#L413-L489) rebuilt the raster synchronously on captured down, move and up. Debug draws could wait for the GPU and read pixels before swapping. The [recovery branch](https://github.com/isomorphismes/indras-pearls/commit/733e76624887936e916a79fc6047ebe18ffcbd81) uses a worker, reused buffers, coalescing, stable pointer IDs and opt-in readback. Device input, surface lifecycle and presentation timing require their own tests. |

## Results

The original page and its render button ran in headless Chromium with the four published assets served locally. All 13 Canvas readbacks matched their browser screenshots pixel for pixel. The [deployed binary](https://github.com/dgulotta/dgulotta.github.io/tree/c6a3a4dd3af69e11318c0265508e526f857b0bf2/kleinian) is dated August 22, 2024 UTC. The [source pin](https://github.com/isomorphismes/kleinian-groups/tree/117dc5f34353e98cfae2f12bf386db5862110d92) is from December 2024. The August [contemporary source](https://github.com/dgulotta/kleinian/commit/aee41dd47f092370646bc724b19a817490de985f) has the same draw and window code. Queue ordering derivation changed dependencies. No build receipt ties this Wasm to the December revision. Wasm SHA-256 is `b4ca900cedafdeb5c78a4665d632727b52bc34277a67a330baaf09573f4dec30`.

For **3 × 2**, four generated centers occupy historical offsets **2 and 3** in Wasm and C. The row raster occupies **1 and 4**. With 10,000 points all six pixels turn black, defeating this test. The C probe also checks fixed asymmetric landmarks in both orientations.

For **320 × 640**, all three default images have 2,806 black pixels. C reordering changes 5,600 full-frame pixels. Wasm and historical C differ at four. Interpreted in row order, two points occur in column 159 in Wasm and 160 in C, at rows 281 and 358. These two comparisons answer different questions.

The two Android runs provide **ten archived full screenshots**. We decoded them afresh and measured columns 0–319, rows 160–479, inclusive. No resizing, threshold, fuzzy matching or image registration. Entries count unequal pixels among 102,400. Capture filenames in `captures/` retain the PNG bytes. Baselines are from `display-full.png`, endpoints from `after-<case>-full.png`. The historical and corrected C candidates were both tested against every screen.

| View | Nov 5 vs historic | Nov 5 vs corrected | Nov 10 vs historic | Nov 10 vs corrected | Nov 10 vs corrected with Y reversed |
| --- | ---: | ---: | ---: | ---: | ---: |
| Default | 0 | 4,016 | 4,016 | 0 | 0 |
| A right | 0 | 3,356 | 3,356 | 0 | 352 |
| B right | 0 | 3,146 | 3,146 | 0 | 1,300 |
| A down | 0 | 4,330 | 4,330 | 0 | 1,604 |
| B down | 0 | 4,708 | 4,708 | 0 | 3,048 |

The default row image is vertically symmetric. A flipped candidate passes that one crop. The four drags reject it. Each recorded drag began after a relaunch. The [gesture test](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/tests/qemu-original-trace-controls.sh) truncates its radius to 53 and uses y = 71, whereas the control code centers at y = 72. A “real” drag also adds about 0.0075i. The probe calls the existing control functions on the original coordinates and passes 17-digit values to the web page.

### Arithmetic sensitivity

Historical C matches Wasm exactly in 9 of 13 cases. The other counts are 4 (320 × 640), 4 (640 × 320), 2 (317 × 509), 6 (800 × 800). Restoring row order on both sides preserves those counts. See [individual differing positions](evidence/differences.tsv).

An isolated C experiment changes three operations independently. The masks differ by 16 pixels summed over the suite with the original code, 4 with direct unscaled complex division, 16 with a polar square root alone and 0 with both together. Componentwise center division in place of reciprocal multiplication makes no mask difference here. [All eight combinations](arithmetic.tsv) use the same queue and trace inputs. The corrected layout is still necessary after arithmetic agreement. Unscaled division risks overflow and underflow. This experiment establishes sensitivity on these finite inputs. It does not establish general point equality, identify an exact dependency build or justify changing production arithmetic.

### Physical boundary

[Issue 19](https://github.com/isomorphismes/indras-pearls/issues/19) records the physical MIRO C67 failure. The supplied screenshot evidence here is Android emulator evidence. No fresh APK build, install, phone timing, exit trace or physical acceptance was performed. The [November 10 workflow](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310) as a whole concluded with failure. Individual archived screenshots remain inspectable.

In the [continuous-session archive](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310/artifacts/13782684490) a left pointer-down at revision 238 took 93,504 μs. The last summary reports a 13,915 μs worst value because it [retains 512 samples](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/android/app/src/main/cpp/native_app_glue_stub.c#L61-L79). The receipt collects the largest reported p95, 1,276 μs. An individual callback exceeded the 16 ms target on that emulator. The timer stops before summary logging. All 17 [periodic center crops](evidence/periodic.tsv) were identical. The [test](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/tests/qemu-continuous-session.sh#L61-L82) samples every 16 gestures in a repeating four-gesture pattern. Those captures cannot distinguish repeated phase from stuck pixels. No continuous visible-latency conclusion follows. Neither this observation nor the permutation identifies the cause of the C67 freeze or process exit.

### Source and artifact identities

- [Main 5238130](https://github.com/isomorphismes/indras-pearls/commit/52381303eec3635d9b8bf2f064786fbe4ddb5fd9) still has the historical upload. [November 5](https://github.com/isomorphismes/indras-pearls/commit/ca3870349994b2fa617c55a1879fb956b8f17711) and [November 10](https://github.com/isomorphismes/indras-pearls/commit/733e76624887936e916a79fc6047ebe18ffcbd81) are distinct revisions on the recovery line. No branch was merged or modified.
- [Run 42002586445](https://github.com/isomorphismes/indras-pearls/actions/runs/42002586445) and [run 42824297310](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310) name the screenshot and trace artifacts. The APKs in their emulator bundles hash to `c8181989e7125c430923d7cda940e453e73060ad2f333399dbfe6dd17190eb82` and `134ca5a8e59a8111cd14c733751c950658f2dfbbe8f5d0157ff5a2c053e00b38` respectively. These are archive identities, independent of any installation on the phone. [Archive links and SHA-256](evidence/archives.tsv) include the exact rerun artifacts.
- [Native masks](evidence/native.tsv) pack the original opaque black pixels into bits, least significant bit first, in storage order. White elsewhere. [Decoded RGBA SHA-256](evidence/raw-sha256.tsv) and [results](evidence/results.tsv) use the original dimensions. NA denotes missing screen evidence. All 13 native row images exactly invert the historical permutation. The baseline also agrees with both full PPMs from the prior orientation artifact.
- Separate from this comparison, see [Belmonte’s source](Belmonte.md) and the [Sun assignments](Indra-Sun.md).

## Reproduction

Open the supplied HTML for the fastest replay. For independent host work, use absolute paths below in place of the angled placeholders. No step runs on the phone.

1. Verify the kit with `sha256sum --check SHA256SUMS` in its extracted root. The included upstream assets retain [Gulotta’s MIT license](upstream/LICENSE-MIT).
2. To rerun the original page against recorded C bytes, use Node with Playwright and a Chromium executable. Run `node <kit>/compare.cjs <chromium>`. The harness intercepts all requests locally, uses the real web form, reads actual Canvas pixels and takes browser screenshots. It decodes the independent Android PNGs and compares totals, all RGBA digests and differing coordinates with the frozen receipts. Outputs go to `build/results/`. This run used Node 24.22.3, Playwright 1.62.1 and Chromium 92.0.4512.0 for the local assets only.
3. To regenerate the C bytes, use a clean [recovery checkout](https://github.com/isomorphismes/indras-pearls/tree/733e76624887936e916a79fc6047ebe18ffcbd81) and the verified [ICK x86-64 stage](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310/artifacts/13768900817). The ZIP digest is in the archive table. The stage root is the directory containing bin and libexec after extracting the inner archive. On Debian 13 x86-64, run `make -C <kit> APP=<checkout> STAGE=<stage> replay`. Then use `node <kit>/compare.cjs <chromium> build/native.tsv`. The native stage checks the compiler and six pinned source/header digests, compiles probe.c and compares every output byte. It uses ICK fbe86e23d55cfec2000c08e61deea2a407fd7175 with the host assembler, linker, libc, math library and libgcc 14 runtime objects. This host experiment uses the archived project x86-64 frontend. It is separate from the maintained c61e448 host qualification and the Android NDK link. No generic C compiler fallback is configured.
4. For the optional arithmetic experiment, run `make -C <kit> -f Makefile -f arithmetic.mk arithmetic APP=<checkout> STAGE=<stage> NODE=<node>`. Only the scratch copy in build changes. This test verifies the reconstructed web masks against full browser RGBA digests. For a fresh viewer after the browser run, use `node <kit>/viewer.cjs`. Its output is `build/Indra-pixels.html`.

Historical CI artifacts can expire. Browser replay, decoded screenshots, native masks and comparison receipts are included here. A fresh native build requires the pinned app and compiler.
