# Indra’s Pearls native rendering review

The [December 9 postmortem](indras-pearls-postmortem-2026-12-09.md) distinguishes the original WebGPU demonstration, the native Schottky experiment and the CPU raster port. The [pixel comparison](comparison/README.md) includes the original WebAssembly reference, C probe, captured emulator screens and [offline viewer](comparison/Indra-pixels.html). Open the downloaded HTML in a browser.

## December 11 GLES review

The [older C67 path](https://github.com/isomorphismes/indras-pearls/issues/19) uploaded a CPU raster using the wrong rectangular layout. The [correction](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/android/app/src/main/cpp/original_android_raster.c#L28-L43) is on a branch. Belmonte’s [Maskit](https://github.com/isomorphismes/indras-pearls/blob/387eb072e325c89f1fd1b88dcf9cbf47a842c4f5/android/app/src/main/cpp/maskit_renderer.c#L65-L102) and [feedback](https://github.com/isomorphismes/indras-pearls/blob/f5930bd9f10ceebd1df69775b25f6fea7dbded92/android/app/src/main/cpp/schottky_feedback.c#L255-L337) ports use GLSL embedded in C. These paths do not establish an Idriç failure.

The [passing session](https://github.com/isomorphismes/indras-pearls/actions/runs/48728658600/artifacts/16495882716) began with a completely black 320 × 320 math region. The 100,752 changed pixels exactly count the final white background. The [test](https://github.com/isomorphismes/indras-pearls/blob/387eb072e325c89f1fd1b88dcf9cbf47a842c4f5/tests/qemu-continuous-session.sh#L27-L43) needs a presented baseline. The [failed session](https://github.com/isomorphismes/indras-pearls/actions/runs/48728700807/artifacts/16495654129) showed a launcher error dialog across 24 samples. A [separate Maskit test](https://github.com/isomorphismes/indras-pearls/actions/runs/48728658600/artifacts/16495772974) did show reversible movement on SwiftShader, with about 903 and 1,389 ms from input to swap. The [worker](https://github.com/isomorphismes/indras-pearls/blob/387eb072e325c89f1fd1b88dcf9cbf47a842c4f5/android/app/src/main/cpp/maskit_view.c#L35-L61) can publish an already superseded texture. Measure that during a rapid drag.

## Historical assignments

[Three independent comparisons](comparison/Indra-Sun.md), [Maskit](indra-maskit-sun.md) and [the remaining scenes](indra-scenes-sun.md) record the proposed investigations. They describe the scope at the time of writing. Later branches may already implement some of that work.
