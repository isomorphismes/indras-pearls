# Indra’s Pearls native port postmortem
## First-pass findings, evidence, and investigation plan

**Review date:** December 9, 2026, America/Detroit.  
**Status:** Initial investigation completed; causal postmortem remains open.  
**Scope:** Reconstruct why the expected Philogb-to-native-mobile port became prolonged and unreliable, compare it with the early SURFER mobile result, and test the hypothesis that Idriç GPU development contributed. This pass reviewed source, history, saved assessments, recorded phone observations, and existing execution logs. It did not rerun the apps or change repositories.

## 1. What the evidence already establishes

The work did not remain a direct translation of Nicolas Belmonte’s Philogb WebGPU application. The first native renderer was explicitly an independently specified classical Schottky example. A later replacement translated another author’s Rust CPU circle-queue renderer into C. Both are related to the same mathematics, but neither establishes reproduction of Philogb’s original scenes and parameter behavior. The repository documents these distinctions; the postmortem must recover how the broader goal was tracked across those changes.

The later CPU path also contains concrete presentation and scheduling defects. Its source inherited a raster indexing convention incompatible with the rectangular Android texture upload. It regenerated the image synchronously during touch events, while the handed-out debug path also performed blocking GPU readbacks. Older tests established changing pixels without establishing correct positions or sustained responsiveness.

Those defects were subsequently addressed in a November 10 branch. Existing logs show meaningful host and emulator tests passing on that repair. The branch remains open; other checks failed while retrieving a shared runtime artifact. The recovered record does not establish physical C67 acceptance or a completed Philogb scene. Its PR description still points to older source and describes the phone-failing candidate as accepted.

**Preliminary interpretation:** target changes, incomplete acceptance criteria, and stale completion records are already supported explanations for why progress did not add up to the requested app. A direct Idriç GPU compiler defect has not been found in the inspected execution paths. The relative contribution of these factors, the original Schottky black-screen cause, and the phone process exit still require investigation.

Sources: [isomorphismes/indras-pearls PR #1, “Credit philogb and add native limit-set renderer”](https://github.com/isomorphismes/indras-pearls/pull/1), [isomorphismes/indras-pearls PR #13, “Restore the original Kleinian circle-queue renderer”](https://github.com/isomorphismes/indras-pearls/pull/13), [physical failure and recovery assignment](https://github.com/isomorphismes/indras-pearls/issues/19), [November 10 repair](https://github.com/isomorphismes/indras-pearls/commit/733e76624887936e916a79fc6047ebe18ffcbd81), [repair execution](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310).

## 2. The intended result and the different implementations

The target is Philogb’s WebGPU Indra’s Pearls demonstration made usable as a native mobile application. Earlier requirements also mention Schottky groups, limit sets, the Apollonian gasket, Maskit slices, cusps, and the Riemann sphere. That does not automatically make every scene a required first milestone. The next pass needs the actual sequence of requests and approved narrowing decisions.

| Implementation | What computes the image | Parameters and behavior established | Relation to the requested source |
|---|---|---|---|
| Philogb deployment | Texture-feedback rendering for some scenes; a separate per-fragment Maskit algorithm derived from Jos Leys for limit sets, supported by host-generated classification textures | Multiple mathematical scenes, projection and interaction controls | Source reference to reproduce |
| First native implementation | Handwritten GLSL, bounded 24-step classification/escape calculation for a fixed classical Schottky presentation | One image; pan and pinch. Later three disk handles initially moved without constructing a changed group | Explicitly independent implementation; equivalence to Philogb was unclaimed |
| October CPU restoration | C translation of dgulotta/kleinian Rust generator and priority-queue point calculation; CPU raster; GLES texture display | Two complex trace parameters, initially 2.2 + 0i each; roughly 10,000 requested points | Different upstream and rendering algorithm |
| November recovery branch | Same CPU mathematics with a corrected Android buffer, worker, input handling, and stronger observers | Repairs around the CPU renderer; existing host/emulator evidence described below | Still does not implement the requested Philogb limit-set scene |

Sources: [Belmonte’s implementation account](https://medium.com/@philogb/exploring-indras-pearls-with-webgpu-e0f4a745c2f6), [initial Android README](https://github.com/isomorphismes/indras-pearls/blob/1cf111ddbb95f10d054bb3622ae7b31fda582210/android/README.md), [physical receipt in isomorphismes/indras-pearls PR #3, “Experiment with three complex disk controls”](https://github.com/isomorphismes/indras-pearls/pull/3#issuecomment-5686669471), [restoration source mapping](https://github.com/isomorphismes/indras-pearls/blob/52381303eec3635d9b8bf2f064786fbe4ddb5fd9/notes/original-kleinian-restoration.md), [recovery source mapping](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/notes/original-kleinian-restoration.md).

The word **original** in the October restoration means dgulotta’s Kleinian program. It does not mean Philogb’s WebGPU program. That ambiguity matters when interpreting summaries such as “original renderer restored.”

### The recorded reason for independent implementation

The early [Philogb reference note](https://github.com/isomorphismes/indras-pearls/blob/1cf111ddbb95f10d054bb3622ae7b31fda582210/philogb.md) says that no repository-level license covering Belmonte’s application code had been found, so the project would study it and implement independently. This is a historical decision record, not a fresh legal conclusion.

That explains the recorded decision against structurally copying the bundle. It does not by itself establish that a different group family, controls, or rendering algorithm was necessary. The postmortem should examine whether an independently written implementation of the same intended scene remained a tracked deliverable.

## 3. Pinned upstream baseline

The public original is [philogb/page, indraspearls](https://github.com/philogb/page/tree/gh-pages/indraspearls), with [the live demonstration](https://philogb.github.io/page/indraspearls/) and the April 20, 2024 article.

The inspected deployment head is **a79569c45558de0f9313c3a8e70712c863931dbc**, whose commit message is “add dragging.” Its current bundle is [main.80904a20a8deb318f4a7.bundle.js](https://github.com/philogb/page/blob/a79569c45558de0f9313c3a8e70712c863931dbc/indraspearls/js/main.80904a20a8deb318f4a7.bundle.js), Git blob **07e4ef205f9b18e5d1495c44ca3ec9167a298f42**. Earlier repository notes point to another bundle, so the original version must be specified in any comparison.

Inspection establishes several useful boundaries:

- The bundle has three vertex and three fragment shader entry points and no compute shader entry point. A general compute-shader backend is not required by these entry points.
- The texture-feedback scenes and the Maskit fragment path are separate algorithms.
- The Maskit shader depends on a host-generated texture whose channels affect generator choice and horizontal shifts. Matching only the Möbius arithmetic would omit part of the calculation.
- The GPU calculation uses f32 arithmetic, with host data transferred through Float32Array. Precision choices must be compared at the relevant boundary.
- The deployed boundary controls use a precomputed table; the article’s account of producing the boundary with Newton solving does not mean a new runtime solver was a prerequisite for reproducing the deployed controls.
- Texture filtering, orientation, coefficient packing, iteration budgets, and projection belong in the comparison.

These are source-review findings. The original demo was not executed in this pass, and no native/original image pair has yet been captured. They identify what to compare, not causes already proved in the mobile failure.

## 4. Chronology recovered so far

Dates below use America/Detroit. Where an earlier receipt supplied only a calendar date, that date is retained rather than assigning an invented timestamp. Commit publication intervals do not measure time spent coding.

| Period | Event and evidence | Postmortem significance |
|---|---|---|
| August 23–24 | Prior requests identify Philogb; repository receives reference notes, WebGPU notes, and a native touch stub | Original goal and initial scaffolding |
| September 12–15 | Independently specified Schottky shader added; one-image/pan/pinch phone observation recorded; three disk controls added and physically observed | Narrow working native result, with no claim of Philogb equivalence or live group deformation |
| September 22 | Saved architecture assessment finds controls disconnected from group construction and shader restricted to classical four-circle presentations | The gap was identified before the October work |
| September 28 | Pure C Möbius mathematics added under a specifically bounded implementation request | Useful mathematical component; renderer fidelity remained separate |
| October 1–2 | ICK compilation integrated; radius and three-control renderer attempts developed | Additional native capability and integration work |
| October 2 | Stronger emulator observations find changed control values but black/static mathematical framebuffer | Real end-to-end counterexample; exact cause not recovered |
| October 2–4 | dgulotta/kleinian CPU algorithm restored, then trace controls connected and merged | Replacement algorithm becomes application baseline |
| November 5 | Source ca387034… produces a successful Android workflow and an “emulator-accepted” APK | This is the candidate subsequently reported failing on the phone |
| November 7 | C67 report: streaked/speckled image, left drag barely works, right drag fails, app hangs/quits | Physical counterexample with unresolved exit cause |
| November 9 | Saved review contains proposed buffer/worker/input repairs, explicitly not yet committed | Historical proposal status only |
| November 10 | Repair committed as 733e7662…; host, build, geometry and continuous-session emulator jobs pass; other checks fail downloading a pinned runtime | Real implementation and execution progress, but incomplete acceptance |
| November 15 | Main receives launcher-icon change | Current main still lacks the November recovery work |
| December 9 | This review finds active repair branch, stale PR description, and open source-fidelity/physical obligations | Need to reconcile current evidence with completion claims |

Key history: [native source commit](https://github.com/isomorphismes/indras-pearls/commit/1cf111ddbb95f10d054bb3622ae7b31fda582210), [black/static framebuffer issue](https://github.com/isomorphismes/indras-pearls/issues/12), [original-control merge](https://github.com/isomorphismes/indras-pearls/commit/e6c80fb390209a848308041cc643b2d73c21d9ca), [phone failure](https://github.com/isomorphismes/indras-pearls/issues/19), [recovery commit](https://github.com/isomorphismes/indras-pearls/commit/733e76624887936e916a79fc6047ebe18ffcbd81), [current main](https://github.com/isomorphismes/indras-pearls/tree/52381303eec3635d9b8bf2f064786fbe4ddb5fd9).

The September assessment is indras-pearls-architecture-assessment.md. The historical November proposal is REVIEW(1).md. The later committed repair supersedes that proposal’s unimplemented status.

## 5. Concrete failures and what remains unproved

### A. Correct historical bytes did not imply correct phone geometry

The failed source writes a pixel at **x × height + y**, while its Android texture upload treats rows as contiguous, requiring **y × width + x**. The sampling shader flips the vertical coordinate but does not repack or transpose the buffer. On a rectangular screen this permutes projected points into different positions.

The indexing came from the pinned Rust web renderer. Its default canvas was square, 800 × 800. A square transpose is less conspicuous than the rectangular permutation. The restoration note insisted on historical-byte parity, but presentation needs a separate conversion when the consumer expects a different layout.

Sources: [failed C raster](https://github.com/isomorphismes/indras-pearls/blob/ca3870349994b2fa617c55a1879fb956b8f17711/android/app/src/main/cpp/original_kleinian.c), [failed texture upload](https://github.com/isomorphismes/indras-pearls/blob/ca3870349994b2fa617c55a1879fb956b8f17711/android/app/src/main/cpp/original_texture_renderer.c), [Rust web raster](https://github.com/isomorphismes/kleinian-groups/blob/117dc5f34353e98cfae2f12bf386db5862110d92/kleinian-web/src/lib.rs).

This is a deterministic source-level mismatch. Reconstructing the exact installed APK’s screenshot remains a separate task.

### B. The older tests answered narrower questions

The default raster test used a 128 × 128 image and black-pixel counts. Another unit test did use 128 × 96, but required enough pixels to change after a parameter change. That does not establish correct projected positions.

The emulator interaction test also measured real decoded image changes outside the controls. It was stronger than a handle-only or compilation test. However, it force-stopped and relaunched the app before each coordinate swipe, waited three seconds around observations, and did not test sustained alternation of both controls in one process.

A changing scrambled image satisfies those change predicates. Successful individual drags separated by restarts do not establish a usable continuous session.

Sources: [raster test](https://github.com/isomorphismes/indras-pearls/blob/ca3870349994b2fa617c55a1879fb956b8f17711/tests/original_kleinian_test.c), [rectangular trace-control unit test](https://github.com/isomorphismes/indras-pearls/blob/ca3870349994b2fa617c55a1879fb956b8f17711/tests/original_trace_controls_test.c), [emulator control script](https://github.com/isomorphismes/indras-pearls/blob/52381303eec3635d9b8bf2f064786fbe4ddb5fd9/tests/qemu-original-trace-controls.sh).

### C. Interaction carried avoidable work

The failed native glue regenerates the complete point set and raster on captured touch down/move/up. It repeatedly allocates and frees buffers. The debug display path also calls glFinish and glReadPixels before hashing and counting framebuffer pixels. Pointer handling follows index zero without stable pointer ownership.

These mechanisms are visible in [the failed native glue](https://github.com/isomorphismes/indras-pearls/blob/ca3870349994b2fa617c55a1879fb956b8f17711/android/app/src/main/cpp/native_app_glue_stub.c). They give concrete latency and input hypotheses. They do not establish that the phone exited because of an ANR, allocation failure, native signal, or any other particular cause.

### D. The first shader failure was replaced rather than causally resolved in the recovered record

[Issue 12](https://github.com/isomorphismes/indras-pearls/issues/12) records successful launch/GLES initialization and changed control values, while the mathematical image remained black/static. A comment records an earlier radius-control test catching the same failure class. The old shader was superseded by the CPU path.

This shows the stronger observer worked. It does not explain why the shader failed. A causal account needs the retained branch, generated/embedded shader, uniform packet, GL errors, framebuffer state, and exact failing run. It should not infer an Idriç compiler fault from the word GPU.

## 6. Current recovery state: farther along than the stale description

The active branch is **733e76624887936e916a79fc6047ebe18ffcbd81**. Current main is **52381303eec3635d9b8bf2f064786fbe4ddb5fd9**. They must not be conflated.

The active branch adds a row-major Android presentation adapter, a bounded background raster worker, reused storage, pointer-ID ownership, same-size texture subimage updates, and opt-in GPU probes. It keeps the historic CPU mathematical core unchanged. See [repair commit](https://github.com/isomorphismes/indras-pearls/commit/733e76624887936e916a79fc6047ebe18ffcbd81).

Existing [run 42824297310](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310), on that exact head, provides:

| Boundary | Retrieved result | What it establishes |
|---|---|---|
| Host mathematics and new buffer/worker tests | PASS | Log includes asymmetric position oracles, rejection of old layout, latest-request and buffer-ownership checks |
| ARMv7, ARM64 and x86_64 compiler jobs | PASS | Compiler qualification in this workflow |
| Android build and ICK ARMv7 boundary | PASS | Build/link/package stages completed |
| Raster emulator job | PASS | Includes the new rectangular image comparison against a CPU oracle and incorrect-layout control |
| Trace-control emulator job | PASS | Includes the added continuous-session script |
| API29 and API34 charcoal-mode jobs | FAIL before application acceptance | Download of the pinned Grease runtime failed; subsequent application checks were skipped |
| Separate canonical charcoal workflow | FAIL | Shared action could not retrieve its referenced artifact |
| Repaired physical C67 behavior | Not established in recovered evidence | No matched fixed APK/phone observation recovered |
| Philogb scene equivalence | Not implemented by this CPU repair | Still a distinct open goal |

Direct logs: [host tests](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310/job/129962973844), [raster and orientation](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310/job/129962985452), [trace and continuous session](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310/job/129973922500), [API34 dependency failure](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297310/job/129962988873), [canonical resource dependency failure](https://github.com/isomorphismes/indras-pearls/actions/runs/42824297344/job/129857425577).

These are existing recorded executions, not new tests run in this review. The next pass should inspect the retained image and latency artifacts before assessing the strength of the new acceptance criteria.

### Stale reporting is itself observable

[isomorphismes/indras-pearls PR #16, “Use shared charcoal windows and original trace-control surfaces”](https://github.com/isomorphismes/indras-pearls/pull/16) has the November 10 repair as its current head, yet its body still identifies an older November 6 source as current and calls the November 5 candidate accepted. It also retains a physical NOT_RUN statement despite the later recorded failure of that older candidate.

The November 5 workflow [42002586445](https://github.com/isomorphismes/indras-pearls/actions/runs/42002586445) succeeded at **ca3870349994b2fa617c55a1879fb956b8f17711**. Its [artifact 13405449947](https://github.com/isomorphismes/indras-pearls/actions/runs/42002586445/artifacts/13405449947) remains available according to current metadata. The archive digest is **b2eda15c632635df6e2e7328a6c3e47453c15cd5af6ec93716507eca495fe96f**. The PR records an APK digest of **c8181989e7125c430923d7cda940e453e73060ad2f333399dbfe6dd17190eb82**; this pass did not download and recompute that APK digest. Archive and APK digests are different identities.

## 7. Did Idriç GPU work get in the way?

The inspected initial, failed-phone, main, and recovery paths do not invoke the Idriç shader backend. Their shaders are handwritten GLSL strings in C. The failed-phone and recovery builds use ICK for application C, with Android machinery supplying platform assembly/linking and packaging.

The relevant distinction is between:

1. an Idriç-to-GPU translation path, not present in these inspected app builds;
2. ICK compilation of application C, which is present;
3. shared qualification and delivery dependencies, which demonstrably blocked some later checks.

The missing Grease artifact is concrete evidence of the third category. The stale PR body also records an earlier ICK/NDK assembly compatibility problem involving .base64, but its logs have not been inspected here. Neither should be substituted for an explanation of the rectangular pixel layout.

Sources: [initial CMake](https://github.com/isomorphismes/indras-pearls/blob/1cf111ddbb95f10d054bb3622ae7b31fda582210/android/app/src/main/cpp/CMakeLists.txt), [active CMake](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/android/app/src/main/cpp/CMakeLists.txt), [active workflow](https://github.com/isomorphismes/indras-pearls/blob/733e76624887936e916a79fc6047ebe18ffcbd81/.github/workflows/android.yml).

An indirect effect remains possible: planned backend work may have consumed attention or influenced architecture. Establishing that requires the decision history and actual blocked intervals. It cannot be inferred from sharing the Idriç project ecosystem.

## 8. Why the early SURFER result is a useful but qualified comparison

The initial SURFER mobile adaptation retained the original Java/jsurf parser, polynomial algebra, and CPU ray tracer. Its Android layer handled controls, requests, display, gestures, export and packaging. The renderer adapter calls the original draw routine, flips pixel rows, then creates an Android Bitmap.

Sources: [July SURFER README](https://github.com/isomorphismes/algebraic-variety-explorer-mobile/blob/fc710dd06c003a8e4cc022aa1a842c85acfed2d6/README.md), [renderer adapter](https://github.com/isomorphismes/algebraic-variety-explorer-mobile/blob/fc710dd06c003a8e4cc022aa1a842c85acfed2d6/RendererEngine.java).

**Inference:** keeping the working numerical engine reduced the number of mathematical and numerical changes that had to be verified. The Indra work changed the implementation of the mathematics as well as the platform boundary, then changed the upstream algorithm again.

A useful result in hours was reported. The July 26–27 repository uploads are compatible with a short initial effort but do not measure coding time, and an exact first-install receipt was not recovered.

The later Java-free SURFER work is separate. [isomorphismes/algebraic-variety-explorer-mobile PR #33, “Replace Explorer’s Java build with checked Idriç DEX and C”](https://github.com/isomorphismes/algebraic-variety-explorer-mobile/pull/33) opened in October and merged November 29. Comparing that later complete migration to the first mobile image would mix different milestones. This historical explanation does not propose returning to Java.

## 9. Plan for the next investigation passes

### Pass A — Recover the decisions that changed the target

Build a dated chain of the actual user requests, assistant recommendations, accepted scope reductions, subsequent corrections, and implementation choices. Start with the August reference request, September fixed group and three disks, September architecture assessment, and October CPU restoration.

For each decision record:

- requested visible behavior and named source;
- decision maker and actual authorization evidence;
- what was retained, substituted, deferred, or dropped;
- stated reason and supporting evidence;
- whether the deferred original result stayed explicitly open.

**Output:** a decision timeline that can distinguish an approved staged implementation from an assistant-generated detour or a lost dependency. The current evidence does not justify calling every intermediate step unauthorized.

### Pass B — Compare one agreed Philogb scene end to end

Choose the first intended scene from the recovered request. Pin the upstream bundle and parameters. Map generator construction, host data, classification texture or feedback passes, shader evaluation, projection, colors, and interaction into native ownership.

Check intermediate mathematical values and images before final screenshots. Record absent components explicitly. Broader scene coverage follows only after the first mapping is complete.

**Output:** a source-to-native correspondence table and paired deterministic examples. This tests whether the desired program has actually been implemented.

### Pass C — Reconstruct the observed phone failure and recovery

Recover the exact failed and repaired APKs, hashes, ABI, signer, viewport, screenshot and device details. Compare rectangular asymmetric geometry at known positions. Verify the new observer rejects the old buffer arrangement and inspect the saved orientation/continuous-session artifacts.

Investigate the right-control failure and process termination separately, using actual device logs where available. Do not label the exit ANR, OOM or crash merely from the description “hangs and quits.”

**Output:** reproduced failures with causal evidence, or explicit missing evidence. Phone execution is required to close the physical C67 claim.

### Pass D — Account for infrastructure cost and unfinished delivery

Trace ICK integration, assembly compatibility repairs, pinned shared artifacts, branch stacking, publication, and delivery. Separate time spent coding from waiting for checks or approvals and from periods with no activity. Identify whether a corrected candidate reached the phone.

Inspect the retained black/static Schottky branch enough to explain its failure without replacing or reviving the current architecture.

**Output:** a supported account of which dependencies caused delay, which added useful capability, and which were irrelevant to the intended image.

### Pass E — Reconcile completion criteria

For each claim, bind the source, artifact and test to the behavior proved. Evaluate whether “working,” “restored,” and “accepted” accurately described the intended result. Compare SURFER and Indra at equivalent milestones: first recognizable frame, meaningful parameter change, sustained interaction, physical device, and full intended scope.

**Output:** final causal findings, contributing factors, rejected hypotheses, and targeted process changes. Existing implementation issue 19 already covers much of the repair work; this review should not create duplicate tickets merely to restate it.

## 10. Questions deliberately left open

- Which Philogb scene was the agreed first deliverable at each stage?
- Who selected the independent Schottky and dgulotta replacements, and what did the user understand would still be delivered afterward?
- What caused the original Schottky branch’s black/static framebuffer?
- Can the exact failed C67 screenshot be reproduced from its archived APK?
- What caused that phone process to end, and why did the right control fail?
- Was a November 10 repaired APK ever delivered and used on C67?
- Do the new geometry and continuous-session artifacts establish the claimed conditions when independently inspected?
- How much actual delay came from infrastructure, approvals, inactive work, or source changes?
- Did planned Idriç GPU work influence the project despite not appearing in the inspected app execution paths?

The next pass should begin with the decision history and retained recovery artifacts. More mathematical infrastructure is not yet an evidenced prerequisite for answering these questions.

