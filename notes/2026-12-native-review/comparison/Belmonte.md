# Which Indra’s Pearls was Phil’s?

Nicolas Belmonte, **philogb**, linked the [interactive page](https://philogb.github.io/page/indraspearls/) from his [April 20, 2024 article](https://medium.com/@philogb/exploring-indras-pearls-with-webgpu-e0f4a745c2f6). I recovered the published HTML and compiled JavaScript with embedded WGSL from the deployment repository. I chose the article-day build for the first fidelity test because its HTML links the article and the commit explicitly pairs them. Keep the first upload and the later draggable version available for separate comparisons.

| Version | HTML and JavaScript | Git blob of active main bundle |
| --- | --- | --- |
| First deployment, April 19 | [HTML](https://github.com/philogb/page/blob/23b79b95981a5103a3870f63ef2e0636dd0faf07/indraspearls/index.html) · [main.efe6d0d185ecaedf2f31.bundle.js](https://github.com/philogb/page/blob/23b79b95981a5103a3870f63ef2e0636dd0faf07/indraspearls/js/main.efe6d0d185ecaedf2f31.bundle.js) | `8ae3a66c0bc3c6f119eab80bc1ad30bbcd6d0da0` |
| Article release, April 20 | [HTML](https://github.com/philogb/page/blob/d29fb3ba2c7556b5e5de89507e0a33d01d88402e/indraspearls/index.html) · [main.89632874201c3af9711e.bundle.js](https://github.com/philogb/page/blob/d29fb3ba2c7556b5e5de89507e0a33d01d88402e/indraspearls/js/main.89632874201c3af9711e.bundle.js) | `31ae97a0aa07b730a6a7f9895f062096b76c1022` |
| Dragging update, May 2 Detroit time | [HTML](https://github.com/philogb/page/blob/a79569c45558de0f9313c3a8e70712c863931dbc/indraspearls/index.html) · [main.80904a20a8deb318f4a7.bundle.js](https://github.com/philogb/page/blob/a79569c45558de0f9313c3a8e70712c863931dbc/indraspearls/js/main.80904a20a8deb318f4a7.bundle.js) | `07e4ef205f9b18e5d1495c44ca3ec9167a298f42` |

The directory retains older bundles. Resolve the script tags in each index. All three reference [runtime.ec5d408aedef8253d3cb.bundle.js](https://github.com/philogb/page/blob/d29fb3ba2c7556b5e5de89507e0a33d01d88402e/indraspearls/js/runtime.ec5d408aedef8253d3cb.bundle.js). The article build also requests glslang 0.0.15 during setup. Save initialization errors separately from frame differences.

## What has to be translated

The article release provides three vertex and three fragment modules. In zero-based module 1, line 284 begins the Maskit function. The fragment loop starts at 307, samples the host-built classifier at 315, applies green and blue shifts in opposite directions, and uses red for generator choice at 368. The loop cap is 250. The same module also contains the separate texture-feedback path for circle scenes. A full-screen pass over a static CPU point texture cannot reproduce these dynamics. Host-generated matrices, classification pixels, sampling rules, precision, projection and palette choices all affect the output.

The deployed scene sizes a **square** by the shorter viewport side and uses a factor of two for the backing canvas. A 321 × 197 CSS viewport therefore predicts a 394 × 394 backing canvas displayed at 197 × 197. Verify actual size, device scale and CSS placement during capture. A rectangular control surface can retain that square. Filling a nonsquare canvas changes the projection contract and needs separate acceptance.

[The first mobile slice](https://github.com/isomorphismes/indras-pearls/blob/1cf111ddbb95f10d054bb3622ae7b31fda582210/android/README.md) used an independently specified Schottky example. The [restoration](https://github.com/isomorphismes/indras-pearls/blob/52381303eec3635d9b8bf2f064786fbe4ddb5fd9/notes/original-kleinian-restoration.md) switched references to Gulotta’s trace-driven CPU queue. This explains why correct C pixels can coexist with an unfinished Belmonte translation.

## Rechecking the deployment

Run `node <kit>/philogb.cjs <first-main.js> <article-main.js> <drag-main.js>` on the three exact files linked above, in order. It verifies bundle hashes, decodes the inline shader strings without executing the JavaScript and prints identities for all 18 modules. Compare with [philogb.tsv](evidence/philogb.tsv). Five of six WGSL modules are identical across all three deployments. Module 1 changes between each pair. The article fragment SHA-256 is `51e55192b1d63020e4f4b151abcc191815188f89751701c9d49e81b0e7c7299a`.

This recovery identifies the actual deployed code. No unbundled authoring project or WebGPU frame was recovered as execution evidence. The [project’s source-use note](https://github.com/isomorphismes/indras-pearls/blob/52381303eec3635d9b8bf2f064786fbe4ddb5fd9/philogb.md) requests independent implementation. The kit contains fingerprints and a checker, leaving Belmonte’s bundles at their original URLs.
