# Circle families in the feedback renderer

The C scene supplies four circles, four Möbius matrices and the viewport half extent. The fullscreen GLES pass operates on that scene, passing the previous RGBA8 image into the next iteration. It supports the initial Schottky family through tangency, the subsequent asymmetric kissing family and the half-plane convention in the Apollonian gasket. Change a scene parameter by seeding a fresh feedback sequence. Camera and projection changes sample the existing sequence.

Bundle pin `a79569c45558de0f9313c3a8e70712c863931dbc`. Git blob `07e4ef205f9b18e5d1495c44ca3ec9167a298f42`. The live reference is the publicly deployed WebGPU program. [Source](https://github.com/philogb/page/blob/a79569c45558de0f9313c3a8e70712c863931dbc/indraspearls/js/main.80904a20a8deb318f4a7.bundle.js)

| Pose | Constructor inputs |
|---|---|
| Schottky | `sin(π/4.2)`, half extent 1.5 |
| Fuchsian limit | `sin(π/4)`, half extent 1.5 |
| Symmetric kissing | `x=y=√2`, half extent 3.75 |
| Asymmetric kissing | `x=√2−0.2, y=√2−0.1`, half extent 3.75 |
| Apollonian | deformation 0, half extent 3.75 |
| Deformed Apollonian | deformation 0.2, half extent 3.75 |

For the kissing family, round the hyperbolic sine values for each pair to three decimal places before forming the circles and matrices. The visible first-region half-plane in the Apollonian constructor folds the seed coordinates to the lower half-plane. Subsequent passes leave the positive imaginary half-plane's geometry fixed. The separate projection determines how the paired texture is displayed.

## Observations

The original deployed vertex and fragment WGSL ran through Dawn with the Mesa 26.2.0-devel Lavapipe Vulkan implementation. The comparison uses reference bind-group layouts, the source viewport and host inputs and independent GLES 3 output from Mesa llvmpipe. All dimensions were 257×243. Pass 0 is the seed and pass 19 is the last frame of a 20-pass sequence.

| Pose | Pass 0 differing pixels | Pass 1 | Pass 2 | Pass 19 |
|---|---:|---:|---:|---:|
| Schottky | 0 | 0 | 0 | 1 |
| Fuchsian limit | 0 | 0 | 7 | 85 |
| Symmetric kissing | 0 | 0 | 2 | 9 |
| Asymmetric kissing | 0 | 0 | 7 | 45 |
| Apollonian | 0 | 2 | 4 | 31 |
| Deformed Apollonian | 0 | 0 | 1 | 20 |

In every frame exactly 62,451 alpha bytes agree. The largest channel difference on pass 19 is one byte value in red or green. Two Apollonian frames have an earlier maximum red difference of two at the borders of disk labels. These comparisons use reduced-resolution offscreen feedback textures. Reference replay, native presentation and physical Android performance remain distinct.

The follow-up renderer was compiled through the pinned ICK ABI stages and the NDK r29 platform linker with Fortify level 2 for arm64-v8a, armeabi-v7a and x86_64. The GLES test also checks the exact Möbius result −0.75i ↦ −0.96i at normalized Schottky radius 0.7, an off-axis result, the Apollonian left-disk map and the upper half-plane rule.
