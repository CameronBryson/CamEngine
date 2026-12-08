# Audit record

## Baseline and work plan

The audit examines branch `AI-` at `c0125ef1dea820be49a88222152f7efa6e1fda9d` with the 36 tracked modifications already present at the start. The source links target this working tree. The [technical knowledge base](../technical/README.md) was the starting map. Each issue requires fresh source or tool evidence.

1. Inventory tracked inputs and capture the initial diff and current source hashes.
2. Review runtime, platform, diagnostics and build behavior. Review rendering orchestration, shaders and graphics resources in parallel.
3. Trace each cross-system contract through producer, consumer, and failure path. Consolidate issues by root cause and distinguish direct evidence from plausible symptoms.
4. Run targeted build and behavior probes under the ignored build directory. Record the environment, commands, outcomes and limits.
5. Reconcile severity and acceptance criteria, map the inventory to audit coverage, and mechanically check issue IDs and links.

## Completed passes

- Re-read the technical chapters and followed active paths from `main` through scene and resource setup, list expansion, draw submission, presentation and teardown. Checked initialization, failure and disabled paths separately. The runtime, renderer, shader and resource reviews were reconciled around ownership of each root cause. The draft panorama/cubemap seam issue was consolidated into [CE-RES-019](resources.md#ce-res-019).
- Checked domains and contracts for homogeneous projections, transform parity, velocity interpolation, texture filtering and upload, GLSL undefined results, VAO rules, and GLFW drawable sizes. Source proofs establish the behavior of the cited implementations under their stated conditions. They do not establish artifact prevalence. [GLSL specification](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html) · [OpenGL core specification](https://registry.khronos.org/OpenGL/specs/gl/glspec46.core.pdf) · [GLFW window guide](https://www.glfw.org/docs/3.4/window_guide.html)
- Checked historical diffs for the EnTT migration, logger introduction, transparent rendering, removal of depth/motion-blur shaders and sort-by-material. For example, [`145723a`](https://github.com/CameronBryson/CamEngine/commit/145723a) deleted the four shader stages still referenced by reload. [`bd1a1dd`](https://github.com/CameronBryson/CamEngine/commit/bd1a1dd) introduced material sorting without eliminating per-item state setup. The transparency commit's issue note is historical context. It is insufficient evidence for assigning a current image symptom to a specific cache bug. [Prior evolution notes](../technical/history.md)
- Recorded documentation defects as issues in [corrections](documentation.md), preserving the original technical set and keeping source changes out of this audit.
- Second-pass arithmetic reproduced the SSR projection sign change (+0.5 before the eye crossing and −1 at the unguarded endpoint), the previous-motion midpoint discrepancy (0.5 versus 2/3), bloom output/source index pairs (1/0, 0/1, 1/0, 0/1), and the nominal 246,388,608-byte scene target footprint. These are equation and storage checks. [SSR and motion equations](shaders.md) · [Bloom target](renderer.md#ce-ren-005) · [Target accounting](renderer.md#ce-ren-019)
- Rejected claims that the local NVIDIA driver errors at VAO 0, that size mismatch alone makes the depth FBOs incomplete, and that TAA's seed draw necessarily samples the same image it writes. The seed shader samples HDR for both inputs while the wrong history target is bound. The confirmed failure is the subsequent copy of the cleared current buffer. [VAO evidence](resources.md#ce-res-013) · [Resize](renderer.md#ce-ren-004) · [TAA reset](renderer.md#ce-ren-002)
- Final mechanical checks covered all 83 issue headings, priorities, stable IDs and indexed links, 650 relative link occurrences including 329 source-line links, and all 91 compiled-source/shader copies against the checkout. Initial and final SHA-256 values matched for the 196 tracked files and 11 pre-existing technical pages.

## New verification

Tests ran in scratch under the ignored `build/` directory on December 5, 2026. Generated project files, copied sources/assets, temporary executables and UI state were isolated from the checkout inputs. The installed toolchain was MSVC 14.44.35207, v143, Windows SDK 10.0.26100.0 and bundled Premake 5.0.0-beta2. The graphics checks used an RTX 4070 Ti with NVIDIA 610.88, OpenGL 4.6 core and GLSL 4.60.

### Fresh build and application cases

- Used the bundled Premake VS2022 action with current source and existing Conan-generated dependencies. Fresh MSBuild Debug and Release x64 builds exited 0. The main compile used default logging. Cold Conan resolution and independent environments remain open.
- Started each new binary with scratch `src/` as working directory. Debug and Release loaded the scene, entered the loop and returned exit 0 after a window-close message. Logs recorded 18 program creation messages each. Actual compilation and linking were independently verified below.
- Started the fresh Release binary in a sandbox directory where an ordinary file occupied the `logs` path. Output showed the filesystem initialization error and exit `0xC0000005` before GLFW setup or loop entry. [CE-RUN-002](runtime.md#ce-run-002)
- Ran a fresh Release copy with only the copied Helmet glTF temporarily unavailable. The log reported Assimp's failure and `Model not found: 'Helmet'`, then the process exited `0xC0000005` before loop entry. The fixture restored the copied asset afterward. [CE-RES-006](resources.md#ce-res-006)
- Sent a press/release for R to the fresh Release window. Logs identified the missing `depth.vert`, `depth.frag`, `motionblur.vert`, and `motionblur.frag` files. The application still shut down normally. The observed second geometry-program creation message does not show which program is published. The cache insertion code establishes that the old point-shadow program remains selected. [CE-RES-007](resources.md#ce-res-007)
- A targeted compile enabled `SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_TRACE` and reproduced C2819/C2232 at `Mesh.cpp:24`. The isolated one-include `STransform.hpp` translation unit reproduced C4430/C2143 at line 16. Standard Release and Debug builds had succeeded. [CE-BLD-003](build.md#ce-bld-003) · [CE-BLD-004](build.md#ce-bld-004)

### Focused production-code probes

A separate harness linked the fresh Release's production object files, with its own entry point. It used a hidden GLFW core context only for graphics cases, and called public APIs directly.

- Camera view-space X for the test point was approximately 0 both before and after a camera position-only move of +30 X. Explicit recomputation changed it to −30. Visibility changed from true to false after recomputation. [CE-RUN-001](runtime.md#ce-run-001)
- The transform fixture with a duplicated child edge produced previous/current model X = 7/7 after the root moved, where 3/7 was expected. A child with only a parent link stayed at identity. [CE-RUN-003](runtime.md#ce-run-003)
- With `SPDLOG_LEVEL` absent, `logging::init(Warn)` returned Warn (3) for the registry level and Info (2) for engine, graphics and resource. [CE-RUN-008](runtime.md#ce-run-008)
- Resizing a 4×4 `FrameBuffer` to 2×2 returned logical size 2, while the bound viewport and GL texture width remained 4. Adding a color target returned index 1 and its GL attachment type was still `GL_NONE`. Removing an existing color target left old/accessor/attached texture IDs 3/3/5 in the fixture. These assert the actual wrapper's inconsistent ownership and size contracts. [CE-RES-008](resources.md#ce-res-008)
- With independent read/draw bindings 1 and 2, `isComplete` changed the read binding to 2. Clearing the second wrapper after binding the first also left the second as draw framebuffer. The latter verifies the binding prerequisite behind TAA reset routing. There was no full-scene first-frame pixel readback. [CE-RES-012](resources.md#ce-res-012) · [CE-REN-002](renderer.md#ce-ren-002)
- Separate GL upload calls used a safely padded 3×2 RGB source with distinct row values. With GL unpack alignment 4, the second row read back from the wrong starting offset, first and last bytes 13/103. Alignment 1 gave the intended 10/18. This verifies the GL stride contract independently of stb's buffer allocation. For combined `DEPTH24_STENCIL8`, `GL_UNSIGNED_INT` returned `GL_INVALID_OPERATION` and `GL_UNSIGNED_INT_24_8` succeeded. [CE-RES-003](resources.md#ce-res-003) · [CE-RES-011](resources.md#ce-res-011)

### Independent shader and format probe

- Compiled each registered stage from the current copies and explicitly checked compile and link status for all 18 program combinations. The probe returned 0. It queried `CameraBlock` at binding 0/592 bytes in six programs and `LightBlock` at binding 1/784 bytes in two programs. All ten selected camera offsets and all nine selected light offsets matched the source layout in each corresponding program. The sampled light fields included each struct array's first member, plus attenuation, shadow matrix, cutoff and light-space fields. This is one driver and does not cover every light member, stride, or uploaded value. [CE-SHD-017](shaders.md#ce-shd-017)
- Repeated the same one-pixel shader output `(0.25, 1.25, 4, -0.125)` in RGBA8 and RGBA16F. Driver readback produced `(0.25098, 1, 1, 0)` and the original values, respectively. This measures the format conversion, not a gameplay frame. [CE-REN-001](renderer.md#ce-ren-001)
- A confirmed forward-compatible core context reported no error for binding, uploading, or unbinding an element buffer with VAO 0. The application also completed its smoke test on this driver. The VAO finding rests on the core vertex-array state contract, so the local result is behavioral evidence of permissiveness and does not close portability risk. [CE-RES-013](resources.md#ce-res-013)

Raw logs, response files and isolated probe source are retained locally in the ignored directory referenced by `build/issue-audit-location.txt`. Large copied inputs and generated binaries were removed after verification.

## Coverage

The initial inventory accounts for **196 tracked inputs**. The [path-by-path technical inventory](../technical/coverage.md) identifies each path. This audit grouped those paths by common caller and verification depth:

- **51 engine-owned C++ files.** The entry point/PCH, components, scene and managers, transform and render systems, graphics data and wrappers, and utilities were revisited from code. Checked public API failure paths and active pass state against callers, with targeted Camera, hierarchy, logger, FBO and input-path checks. [Runtime](runtime.md) · [Renderer](renderer.md) · [Resources](resources.md)
- **35 GLSL files.** Checked all linked stage interfaces. Reviewed G-buffer encoding, deferred and forward shading, shadow and environment stages, SSAO/blur, SSR, TAA, bloom and FXAA. Repeated all 18 links and selected driver reflection. Numerical shader tests are scoped to source calculations and their cited examples. [Shader issues](shaders.md)
- **Five bundled ImGui backend files.** Reviewed integration calls, callback chaining, renderer initialization status, API consumption and save/restore boundaries. Upstream platform-specific branches and embedded loader internals were outside the detailed source audit. [CE-RUN-004](runtime.md#ce-run-004) · [CE-RUN-005](runtime.md#ce-run-005)
- **87 asset files.** Revisited active model and environment import and glTF material/transform inputs, including Sponza factors and masks, Helmet node orientation and the cached Glass blend asset. Checked use of width, alpha and channel metadata against loader semantics. Earlier full asset inventory, URI/file validation and image metadata provide the per-file reference. Individual vertices, texels, HDR radiance and pack licensing provenance were outside the detailed audit. [Asset inventory](../technical/coverage.md#asset-inventory) · [Resource findings](resources.md)
- **18 build, editor, log and metadata files.** Reviewed Conan/Premake, setup, generated solution, editor tasks, Git classification, logs, ImGui state and bundled generator role. Sampled prior logs for provenance instead of treating them as current failures. The Premake binary was exercised for generation and was outside binary reverse engineering. [Build issues](build.md) · [Tracked support files](../technical/coverage.md#build-and-editor-files)
- **Existing Markdown and history.** Reviewed all 11 technical pages as context and performed spot reconciliation where the audit changed a conclusion. Git history was consulted for specific regressions and retired systems, without exhaustively diffing every historical commit. No claim that a historical screenshot, run or symptom is reproduced unless an actual current test says so. [Documentation corrections](documentation.md)

## Verification limits and remaining work

- Cases requiring frame captures include actual first/reset temporal output, SSR near-plane and edge rays, AO silhouettes, off-camera and mirrored shadow casters, spotlights, overlapping Glass instances, resize/minimize/high DPI, and the radiance impact after enabling float intermediates. Each has a fixture or acceptance method on its issue.
- Renderer timings, CPU submission cost, GPU allocation/residency, and improvements proposed for them remain unmeasured. The workload figures are nominal source counts or storage calculations.
- The engine was tested on one populated Windows/MSVC profile and one NVIDIA driver. Strict-driver behavior, fresh Conan installs, cross-platform support and complete per-member GLSL reflection remain open.

## Remediation planning

The December 7 plan revalidated this evidence against the committed source baseline and assigned each active issue to an implementation batch. Use the [current tracker](tracker.md), [revalidation record](decisions.md#baseline-revalidation) and [batch roadmap](roadmap.md) to resume work. The original observations above retain their December 5 scope.
