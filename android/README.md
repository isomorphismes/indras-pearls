# Android original Kleinian renderer

Tap **M** at the top to open the Maskit view. The bottom slider selects
the real part of μ from 0 to 2 in steps of 0.01. The blue marker tracks the
parameter currently displayed. The amber mark tracks an update that is still
being computed. Drag the picture to move the camera, or pinch to zoom. Tap
**M** again to return to the two-trace view.

The Maskit branch computes the cusped classifier in C and runs the orbit in
GLSL ES. The two-trace view uses the Gulotta pipeline described below.
See [the Maskit reference](../notes/maskit-reference.md) for the deployed
source and numerical comparison.

Tap **F** below **M** to open the texture feedback view. Tap its numbered
button to cycle through six reference settings. The slider selects 2 to 20
feedback levels. The round button switches between the plane and sphere.
Drag to pan the plane or rotate the sphere, and pinch to zoom.

The Android atlas is 512 pixels square and uses an independent palette.
The six settings are listed with their [actual WebGPU comparisons](../notes/schottky-feedback-families.md).

The current application renders the restored algorithm from
`isomorphismes/kleinian-groups@117dc5f34353e98cfae2f12bf386db5862110d92`.
`original_kleinian.c` builds the points and raster; `original_texture_renderer.c`
uploads that raster to GLES. The historical circle/renderer-packet implementation
remains available for its independent mathematics tests.

Two complex disk controls set the traces of the original generators:

- first disk: real and imaginary parts of `tr(a)`;
- second disk: real and imaginary parts of `tr(b)`.

The default traces are both `2.2`. NativeActivity touch events update the control
state, convert it to traces, regenerate the original raster, and upload the new
texture. A captured parameter drag does not also move the camera. A gesture
outside the controls retains the existing camera behavior.

## Build and signing boundaries

The maintained host-test frontend remains ICK at
`c61e448251744a2f40ad743ebef1a027bdcd2f9d`. Android application C uses ICK
`fbe86e23d55cfec2000c08e61deea2a407fd7175` through the assembler-capability-qualified shared producer
`isomorphisms/ai-ci@f6d825d15cd3c0c34ae1b43240a463ff5d343090`. Compiler-stage restoration uses
the matching interface; no application C is substituted through NDK Clang.
Every application-owned C translation unit is compiled to assembly by ICK;
Android NDK `29.0.14206865` assembles it and links Android/EGL/GLES/Bionic.
Unmodified NDK NativeActivity glue remains an NDK C stage. Those upstream,
assembler, and platform-link stages remain explicitly declared qualification
gaps in `ci/build-toolchain.tsv`.

The normal APK retains its three ABIs and API 26 floor, inherited Fortify 2,
stack protection, format checks, and debug information. ARMv7 retains Thumb-2,
NEON, and Android softfp; ARM64 reserves Android's x18 register. The separate
freestanding ARMv7 core remains a distinct build and passes the original strict
API-21 standalone link probe before Gradle packages it with ICK-produced
application glue. GNU `readelf` retains the original ARM attribute oracle;
NDK tools inspect the linked and packaged ELF files.

Gradle still packages the existing native application with its existing package
and version. No application Java/Kotlin or DEX is introduced. Local native
compile/link qualification is separate from the finished-APK signer and emulator
checks in the exact-head workflow.

Installable test artifacts use the existing public Wegert test signer at
`isomorphismes/wegert@89dcfb840cec1a66ee04c7f7404954cbd6c09839`.
The central ai-ci finished-APK gate checks the registered package and certificate
after packaging. No missing-key generation or runner-local debug identity is
permitted. Test signing does not authorize a production/store release.

## Acceptance

`tests/qemu-original-raster.sh` requires nontrivial GPU and decoded display
content. `tests/qemu-original-trace-controls.sh` drives Android touchscreen
gestures for all four trace coordinates. Each coordinate must change the
mathematical raster, GPU RGB hash, and a decoded RGB display crop that excludes
the controls and navigation chrome. AE and normalized RMSE thresholds reject
incidental pixel changes; PNG file-byte differences are not the visual oracle.

These tests run on an x86_64 Android emulator. They do not establish that the
ARMv7 APK behaves correctly on the physical MIRO A1, or establish update
continuity on that device. Keep those acceptance boundaries open.

The first charcoal run41991968076 passes host mathematics and the ARMv7 compiler
but the old ARM64/x86 qualifier emits .base64 rejected by the retained NDK29.
The promoted compiler stage addresses that concrete assembler boundary. All
Fortify2, stack-protection, warnings, three-ABI, strict freestanding and decoded
raster/trace-control tests are retained. Current consumer execution must rerun.
