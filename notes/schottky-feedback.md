# The first Schottky feedback scene

The first scene takes circular seed regions, renders their labels and coverage into an RGBA8 image, and uses the previous image as an input to every subsequent pass. The renderer pairs each disk with a Möbius map. It samples the previous iteration at the image of the current point under that map. A valid sample increments the iteration count. Otherwise the previous state at the untransformed location is retained. The output texture supplies disk labels, iteration count and coverage to the display. [Belmonte’s May 3 deployment](https://github.com/philogb/page/blob/a79569c45558de0f9313c3a8e70712c863931dbc/indraspearls/js/main.80904a20a8deb318f4a7.bundle.js) contains the reference under the Schottky host setup, initial fragment program and texture feedback loop.

## Geometry and sampling

Write the normalized centers in source order as −i, +i, −1, +1. The radius after normalization is sin θ. For a center c and radius r, the Möbius map is

```
z ↦ −c − c²r²/(z − c)
```

This is the original map conjugated by the real scaling z ↦ (cos θ)z. The normalized half extent of the reference viewport is 1.5 cos θ on both axes. The source scene reset sets this viewport before the initial draw. At sin θ = 0.7 the lower disk sends −0.75i to −0.96i. Both points are inside the disk centered at −i. This comparison detects a generator pairing error before it reaches the shader.

The native renderer uses two mutually exclusive read and draw textures. Sampling the WebGPU state image at increasing geometric y traverses rows downward. GLES needs a reflected y coordinate to reproduce that relationship. At the two vertical fixed points, the disk IDs therefore exchange at every pass while the iteration counts increase. The result stores the disk ID in red, the iteration count in green, and valid coverage in alpha. Blue is 255 at valid seeds.

The exact pole falls back to the previous texel in the GPU pass. The host mapping reports it as nonfinite. The degenerate radius-zero scene is transparent. These are explicit conventions for singular inputs. Complete texture agreement at boundaries still requires paired WebGPU captures.

## Evidence

The GLES test executes the renderer at 257×243. The lower fixed-point texel runs through RGBA values (0,0,255,255), (1,1,255,255), (0,2,255,255). The upper point makes the opposite disk-ID changes. The center is transparent in the seed. Texture identity alternates across passes. The test also exercises same-size reseeding and rectangular resizing.

The test ran with ICK fbe86e23d55cfec2000c08e61deea2a407fd7175, Mesa llvmpipe and surfaceless EGL. The renderer separately compiled through the qualified ICK ABI stages and linked against the Android NDK r29 GLES/log/math APIs for arm64-v8a, armeabi-v7a and x86_64. This covers the renderer module. Live browser frame comparisons, APK execution on C67 and the full presentation remain separate evidence.

## Remaining source families

- **Schottky to Fuchsian.** Use the same center normalization while changing θ from π/4.2 to π/4. The affine disks first touch at θ = π/4. Verify that an intermediate θ changes the rendered geometry and that opposite-pair generator selection still agrees when the disks touch. The opening scene instead varies the number of passes from 2 to 20.
- **Kissing and quasi-Fuchsian.** Let the real and imaginary pair parameters be x and y. Obtain R and N by rounding √(x²−1) and √(y²−1), respectively, to thousandths before continuing. Let λ be the larger root of λ + 1/λ = 2/(RN). The real pair centers are ±x/R with radius 1/R. The imaginary pair centers are ±iλy/N with radius λ/N. The two matrices have diagonals y and x, respectively. The imaginary-pair off-diagonals are iλN and −iN/λ. Both real-pair off-diagonals are R. Preserve the source order and test x = y = √2 before reaching the asymmetric animation endpoint (√2−0.2, √2−0.1). Retain source circles as separate inputs. Deriving exact isometric circles from unrounded parameters can move the source boundaries.
- **Apollonian and conjugation.** The special first region represents the line in the half-plane convention rather than a finite-radius disk. The remaining circles have centers −i/4 and ±1−iδ, with radii 1/4 and δ, where δ = 1−e. The generators are z/(1+2iz) and [(1−iδ)z+1]/[z+1+iδ]. In the left disk, e = 0.2 maps −0.75−0.8i to −1.56−0.8i. Changes in the sphere rotation and presentation viewport reuse the corresponding feedback texture. They do not replace the generating group. Check lower-half-plane clipping independently from circle membership.
- **Projection, palettes and further chapters.** Match the visible heading to its actual handler, since the deployed navigation can run the preceding chapter’s handler. Verify sampled texture coordinates through the plane and sphere displays before comparing colors. Match the original transition parameters and projection sampling, and use independently chosen styling for the native interface.
