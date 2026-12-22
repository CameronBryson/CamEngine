# Remediation verification

[Issue tracker](tracker.md) · [Roadmap](roadmap.md) · [Progress and handoff](progress.md)

V01 has a runnable baseline. Later sections describe the fixtures to build or extend as their batches are implemented. The [December 5 audit runs](audit-record.md#new-verification) establish the initial Windows/NVIDIA baseline. Run the relevant checks on each implementation revision. The plan assumes the existing VS2022 x64 route and OpenGL 4.6 core. The original 18 named program combinations and 35 shader stages are the baseline inventory. Update counts deliberately if an implementation changes the inventory. [Build instructions](../technical/build-and-verification.md) · [Program inventory](../technical/shaders.md#program-inventory)

## Execution and evidence rules

1. Use versioned fixture definitions with small deterministic inputs. Extend the verification target when a batch needs a repeatable regression. For manual or capture checks, record the full invocation and expected result.
2. Capture the defect or established control before changing code. If the existing baseline demonstrably fails, keep the failure as a named expected baseline case until its owning issue is changed. Avoid taking broken output as the desired golden image. Compare unaffected behavior separately from intended output changes.
3. Run the batch fixtures plus the closest existing upstream and downstream regression checks. Check GL driver state and intermediate attachment values as well as final pixels where relevant. Successful logs, compilation, linkage, FBO completeness and correct rendered values are distinct observations.
4. Record revision, build configuration, command or fixture version, input/seed, drawable/render sizes, camera pose, feature toggles, driver/GPU, expected result, observed result, comparison tolerance and artifact location. Set visual or numeric tolerances against a fixture reference before evaluating results. Use finite/reference/signed-range contracts instead of image-wide pixel equality across vendors.
5. Record a check as passed, failed, or unrun with the specific limitation. CPU or source evidence can verify a CPU-only invariant. A required graphics check needs a supported GL context or stays unrun. A second vendor is a targeted portability check for relevant changes and independent coverage for end-of-plan sign-off when available.

<a id="v01"></a>

## V01 · Generation, compiler and default smoke

Run `python tests/verify.py` with existing Conan-generated dependencies for Debug and Release x64. It checks bootstrap tool selection and stage failures, the ordinary build, the standalone header, full TRACE builds, runtime filtering and CPU fixtures. Run `python tests/verify.py --graphics` on an OpenGL 4.6 core runner for explicit shader compilation and linkage, uniform block reflection, FBO readback, production glTF import and default application smoke using the ordinary build with a scripted close. Run both commands concurrently in one checkout and record their distinct workspaces, persistent logs and exit codes. Verify that a deeply nested checkout can use the default temporary workspace and that cleanup preserves logs on success and failure. Use `--scratch-root <path> --keep-workspace` when retaining the binaries, and check with `dumpbin /exports` that the ordinary app and graphics fixture export both GPU preference symbols in Debug and Release. Record SDK, toolset, flags, driver and runner availability. [Runner details](../technical/build-and-verification.md#reproducible-verification) · [R01 results](progress.md#r01-workspace-review-2026-12-07)

<a id="v02"></a>

## V02 · Startup locations and log policy

- **R02 logging.** `python tests/verify.py` starts a fresh Debug and Release fixture process per scenario. It checks both normal files, an ordinary file occupying `logs`, and a directory occupying each of `logs/engine.log` and `logs/engine_rotating.log` in separate runs. It checks console output, the other file when available, and a path-specific diagnostic for each failure. It also checks Warn without `SPDLOG_LEVEL`, a named override, a global and named override together, registry rollback on a duplicate name, idempotent init and shutdown, and restart. `python tests/verify.py --graphics` checks normal and blocked logging under isolated state directories using the ordinary application.
- **R03 build, launch and writable state.** The same commands run the checked-in build task arguments directly from an unrelated directory and check both IntelliSense databases and staged file contents. The graphics suite launches with the checkout root, the output directory, the checked-in launch profile settings applied directly, and an unrelated caller outside a standalone bundle with a Unicode path. It verifies the application loop, persisted logs and a restored window position. It also checks the editor shader override without a staged shader directory, blocked logging with layout persistence, and blocked state with console fallback. Separate missing shader and asset directories must produce their resolved path and reason before OpenGL even when `SPDLOG_LEVEL=off` or `SPDLOG_LEVEL=engine=off`. A default-state checkout smoke compares tracked input status before and after running. Individual missing or invalid files within an admitted directory are covered by R04 and R05. [R03 evidence](progress.md#r03-2026-12-08)
- **CE-BLD-002 terminal verification.** On the local supported Windows machine, run both documented CLI builds from an unrelated directory. The verification runner executes the two checked-in task commands directly. Record the selected MSBuild, MSVC toolset and Windows SDK, and check the compiler databases for both configurations. [Acceptance criterion](build.md#ce-bld-002) · [Build contract](../technical/build-and-verification.md#build-contract)
- **R03 acceptance evidence.** Terminal runs of the checked-in task commands and launch settings satisfy the build and launch checks. Compare the compiler, defines, SDK includes and language mode in both generated compiler databases against their builds. [Revised criteria](progress.md#r03-terminal-acceptance-2026-12-08)

<a id="v03"></a>

## V03 · Program validation and hot reload

Run `python tests/verify.py --graphics` for both configurations. The hidden probe independently checks compile and link status for all 18 programs from 35 stages and reflects selected uniform blocks. The production-loader fixture then uses a copied shader directory. It checks all 18 published IDs, detachment of intermediate stages and release of a displaced program. A broken fragment, mismatched geometry-to-fragment output, missing fragment file and empty fragment file must keep their prior IDs and report path-specific diagnostics. The first and recovered reload publish 14 programs, and the injected-failure reload publishes 10. The four IBL IDs stay at startup values even after a bake source is removed.

The fixture draws through the selected Skybox and PointShadowMap wrappers and reads pixel `(1, 1)` in a 4×4 RGBA16F target with absolute tolerance `1e-4`. Failed edits retain `(0.25, 0.5, 0.75, 1)` and `(0.5, 0.25, 0.75, 1)`. Repaired fragment and geometry edits both produce `(0.75, 0.5, 0.25, 1)`. The ordinary app also reloads a bad and then a valid point-shadow geometry file through the shader override. A separate startup with a broken BRDF stage exits `1` before imports and logs normal GL and logging cleanup. [Verification fixtures](../../tests/ReloadVerification.cpp) · [App process checks](../../tests/verify.py)

Repeat the four reload failures and the invalid startup in Debug and Release with `SPDLOG_LEVEL=off` and `SPDLOG_LEVEL=graphics=off`. With default levels each failure reports the path and reason through the graphics logger. With those filters it emits that diagnostic on stderr. The split-stream checks count each expected diagnostic once. Run the ordinary app's bad and repaired geometry reload with `graphics=off` as well, keeping the original publication, input count and clean-close checks. [Verification runner](../../tests/verify.py) · [Independent finding](progress.md#r04-acceptance-2026-12-08)

<a id="v04"></a>

## V04 · UI and input routing

The graphics suite injects into the installed GLFW and ImGui callback chain on a hidden window and runs the production frame-start routing. It checks two same-frame R taps, held R, repeat and release edges, fixed-step held W movement, and numeric widget keyboard capture with arrows, R and Escape. It checks right-button capture over the panel, a scene-owned drag crossing the panel, same-poll focus loss and return, fresh presses after refocus, and cursor restoration. Assertions include the ImGui capture flags, scene-side edges and held state, cursor mode and camera pose. The ordinary app sends a brief R tap, a held R and a repeat. Its log must record exactly two reload attempts, and the uncaptured Escape press must close it. [Input fixture](../../tests/InputVerification.cpp) · [App process checks](../../tests/verify.py)

The ordinary-app runner posts `WM_KILLFOCUS`, an R tap and `WM_SETFOCUS` in sequence to the test process window before the first scene-owned tap. It posts a focus notification before each subsequent key group. The blurred tap must add zero reloads. The focused tap and held press must still produce exactly two, and Escape must close the app. These scripted notifications test GLFW focus handling independently of Windows foreground activation. [Live test](../../tests/verify.py#L182) · [Focus setup decision](decisions.md#r04-focus-setup-for-the-ordinary-app-check)

Inject a left press that activates an inactive numeric editor followed by R, Left Arrow and Escape in the same poll. ImGui must receive the keys while the scene records zero reload presses and keeps the camera still. The app must stay open. Verify Escape dismissal with the numeric editor's shortcut route active. Also defer the click by placing a key before a cursor move and click in the same poll. The earlier key must reach the scene, while keys after the deferred UI click wait for its ownership. A scene-owned primary click must still let a following rapid R tap through. [Input fixture](../../tests/InputVerification.cpp) · [Independent finding](progress.md#r04-acceptance-2026-12-08)

The same fixture exercises deferred right presses in Debug and Release. Begin with known hover inside or outside an ImGui panel and no keyboard capture. Place F1 before the cursor move across the panel boundary and the right press in the same poll. Confirm ImGui initially defers the press and then processes it at the destination. A press inside the panel must leave scene mouse look inactive and the cursor normal on every frame. A press outside must start a scene drag once ownership is known. Keep that owner across later panel crossings. [Input fixture](../../tests/InputVerification.cpp) · [Independent re-review](progress.md#r04-re-review-2026-12-08)

Check independent owners for overlapping mouse presses in both directions and verify that an open popup owns outside clicks. A physical release must end a drag or held movement even when another press is deferred. A deferred right press released before dispatch must leave the cursor normal. Test blur and same-poll refocus with a queued right press, with and without a fresh press. Duplicate and ignored mouse transitions must leave later input available. [Input fixture](../../tests/InputVerification.cpp) · [Escalation](progress.md#r04-escalation-2026-12-08)

In Debug and Release the checked-in fixture clicks and releases an ordinary ImGui button, moves outside the panel, presses the primary button and taps R in one poll. Require ImGui ownership of the first click, scene ownership of the second click with keyboard capture clear, and one scene R edge across the sequence. The real scene update must publish the frame shaders once. The verification runner counts this reload separately from the V03 shader fixture. [Input fixture](../../tests/InputVerification.cpp) · [Original failing probe](progress.md#r04-routing-acceptance-2026-12-08)

In a second poll, send R taps after a scene click, a numeric-editor click and a click outside that editor. The first tap must dispatch in the first frame and the middle tap must stay with the active editor. The last tap must wait until the click outside the editor clears keyboard capture, then dispatch once. An outside click and tap while a modal remains open must reach ImGui with zero scene presses. A fresh tap must reach the scene immediately after the modal closes and capture clears. [Input fixture](../../tests/InputVerification.cpp)

<a id="v05"></a>

## V05 · Partial initialization and resource lifetime

Inject GLFW/GLAD/backend and first target failures at their acquisition boundaries. Observe reverse cleanup while the context remains current. Verify access to the window singleton and cached handles after shutdown. Verify orderly cleanup for normal exit and repeated scene transitions. For context-owned helpers or externally retained handles, exercise the chosen ownership or explicit rejection path. Count equivalent acquisition and release where possible.

The `startup` fixture in `python tests/verify.py --graphics` substitutes failing acquisitions only in the fixture executable. The runner places it beside the ordinary staged assets for the production `firstInit` calls. It checks GLFW initialization, window creation, GLAD, both ImGui backend init calls, ImGui device shader compilation and link, font upload, and early and later viewport-target completeness. It checks device cleanup, a working first frame after retry, callback restoration, successful and failed scene replacement, and repeated shutdown. Rejected required vertex uploads and BRDF draws exercise failure before publication of the startup registry and window teardown. The target injections compare generated and deleted framebuffer and attachment names while the context is current.

Keep the early and late completeness controls. Independently inject invalid driver arguments for initial GL state, camera UBO storage, light indexed binding, directional depth, the last point cubemap face, G-buffer color storage and attachment, and SSAO noise. Check the operation-specific error, no pending GL error, original callback, no active scene or ImGui context, and exactly matching generated and deleted buffer, framebuffer and texture names with GL current. Retry in the same context and query both indexed UBO storage sizes before frame start. [Startup fixture](../../tests/StartupVerification.cpp) · [Split verification](progress.md#r05-split-2026-12-21)

<a id="v06"></a>

## V06 · Import errors and path representations

In a temp copy remove only the Helmet glTF and preserve the other inputs. Also try empty models, corrupt or missing ordinary/embedded/HDR images, truncated buffers, stale cache keys, malformed embedded indices, non-terminated substring views and material-less meshes in both draw orders. Verify the return/diagnostic comes from the proper boundary. Missing required content needs a deliberate failure and optional fallback needs valid explicit storage when it is supported.

The `admission` fixture tests the production import and texture paths with exact views, malformed and oversized embedded references, missing and corrupt images, an injected texture upload error, repaired inputs, and pixel readback. It rejects driver errors during vertex and index upload, checks candidate deletion and a retry with a sentinel VAO, and checks grayscale conversion plus truncated and complete flat and scanline-RLE HDR images. An embedded NUL in the HDR header must also fail. The fixture rejects a failed irradiance attachment and real driver errors at draws in each bake stage, verifies cleanup and cache state, then checks a repaired BRDF pixel. Ordinary standalone runs reject a missing or empty Helmet and corrupt or truncated required panoramas with exit code `1`, a resolved path on stderr, and no frame entry. A truncated panorama also fails with logging disabled. Its complete flat RGBE counterpart reaches the loop and closes normally.

The CPU suite tests complete and short byte and float inputs for the five supported image format families: TGA (raw and RLE), BMP, JPEG, PNG and Radiance HDR. Include a JPEG missing EOI, a JPEG with premature EOI after a shortened scan, out-of-range paletted BMP and TGA indices, and a two-row RLE HDR with an invalid second scanline header. Also verify deterministic rejection on both byte and float routes for compiled-out legacy formats (`PSD`, `PIC`, `GIF`, `PNM`), including the [16-bit RLE PSD reproduction](progress.md#r05-review-3-2026-12-21) (complete and truncated), raw 16-bit and 8-bit RLE PSD, 0-channel PSD and PIC, trailerless GIF, and PNM. V06 repeats the supported pairs on disk, in compressed Assimp storage and at the panorama boundary, verifying empty failed keys, matching repaired pixels, row orientation and Helmet albedo red 188, and verifies that all unsupported legacy inputs fail cleanly on disk, embedded and panorama routes with clean GL state and exact red TGA recovery after rejecting a truncated 16-bit RLE PSD at the same path. Standalone short TGA, BMP, JPEG and both complete and truncated 16-bit RLE PSD replacements for `newport_loft.hdr` must fail with exit 1, the path and decode reason on stderr, GL shutdown and no environment publication or loop entry. Complete flat HDR, TGA, BMP and JPEG counterparts must launch. Also reject a real shader creation error and a prefilter uniform submission error, then retry. [Image pairs](../../tests/ImageVerification.cpp) · [Format contract](decisions.md#r05-third-escalation-proposal) · [R05 fix verification](progress.md#r05-format-contract-2026-12-21)

<a id="v07"></a>

## V07 · GL errors, VAO and subdata

Use a hidden forward-compatible 4.6 context, a nonzero sentinel VAO with known EBO, and a mesh using a different index buffer. Test initialization with each VAO binding, unchanged sentinel association, and a tiny expected indexed draw. Trigger an intentional GL error and record attribution and break policy in Debug and Release. Check null, unsigned wrap, exact end and zero-size buffer writes before submission. A permissive NVIDIA VAO-zero run alone is weak portability evidence. [OpenGL core VAO rules](https://registry.khronos.org/OpenGL/specs/gl/glspec46.core.pdf#page=373)

<a id="v08"></a>

## V08 · Framebuffer and viewport state

Build two differently bound read/draw targets and query completeness in between. Record GL object name, storage width and format, viewport, owned texture identity and read/draw bindings through bind, clear, add, remove, resize and failed re-create. Repeat operations to catch stale references and retained owners. In a separate test bind an external cubemap face/mip with a smaller viewport and check the written direction region. A supported stencil/sample matrix must either validate or reject a combination before submitting inappropriate attachments.

<a id="v09"></a>

## V09 · HDR, TAA target routing and bloom

Send constant `(0.25, 1.25, 4.0, -0.125)` in a format-only fixture, then use a finite emissive patch above one in actual SSR/TAA combinations. Record the float intermediates and normalized display boundary. At startup and reset capture the current/previous attachment IDs, clear target, draw target and blit source. Use an asymmetric bright impulse with 1/2/3 blur passes and verify each output/source ID. Test threshold 1, a threshold above 1, zero knee, and nonzero knee. For real shading, evaluate sign policy separately from whether the storage can represent a signed number. [OpenGL framebuffer feedback rules](https://registry.khronos.org/OpenGL/specs/gl/glspec46.core.pdf#page=347)

<a id="v10"></a>

## V10 · Camera, hierarchy and affine geometry

Use the audit's translation fixture (`+30 X`, test point `(0,0,-5)`) with and without ImGui camera UI visible. Check matrices, visibility, camera position and UBO snapshot. Construct a small root/child/grandchild hierarchy and exercise one parent move, duplicate and invalid children, reparent, deep/cyclic links, destroy ordering and first/next previous transforms. Compare imported asymmetric translation/rotation/nonuniform scale with Assimp's action on origin and basis vectors. Include a sheared instance near a frustum plane and an object near the viewport margin under jitter.

<a id="v11"></a>

## V11 · Drawable extent and time discontinuity

Exercise smaller and larger sizes, odd sizes, high-DPI logical/pixel differences, zero or minimized extent and restore. Capture actual target texture dimensions, viewport, depth blit rectangles, render scale, camera aspect, texel size and history validity. Use an opaque occluder in front of a transparent one after a resize. Simulate a long stall and check that motion/resume follows the selected clamp or reset policy. [GLFW framebuffer sizes](https://www.glfw.org/docs/3.4/window_guide.html#window_fbsize)

<a id="v12"></a>

## V12 · Upload stride, cache identity and color space

Use a known 3×2 tight RGB pattern with safe sentinel padding to check alignment, then run actual decoded upload paths. Include one- and two-channel color and data cases. Import two assets using the same material/display name and embedded image index but different data. Within one asset, reuse bytes in both color and data roles, including normal and non-normal samplers. Check cache keys/visibility, GL format, sampled values, alpha, pixel-store restoration and mip behavior. Preserve known valid Helmet, Sponza and Glass loads.

<a id="v13"></a>

## V13 · Material, facing and tangent parity

Use linear albedo 0.5 × factor 0.4, roughness 0.75 × factor 0.4, and metallic 0.5 × factor 0.2. Compare actual data/passes against 0.2, 0.3 and 0.1 within deliberate format tolerance. Include factor zero, missing map, legacy input and explicit UV/scale/strength metadata. Use texture/scalar alpha ramps at the cutoff in geometry and both shadow shader types, plus a faint blended sample. Capture color-coded mips around cutouts. Exercise determinant-negative, sheared, singular and ordinary instances against a reference normal basis, then verify GL winding is restored. [GLSL jump and derivative rules](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#jumps)

<a id="v14"></a>

## V14 · Light validation and shadow geometry

Use a box, a light-facing thin card, a double-sided cutout and an off-camera caster with an on-camera receiver. Exercise directional, point and spot lights separately. Compare moving scene bounds, an offset point-light range, ordered/malformed spot inputs, finite lighting with zero attenuation/coincident vectors, and deterministic admission above the slot budget. Inspect caster submissions, near/far bias, depth references and output at frustum/cubemap edges. Disable shadows and check zero shadow draws while lighting stays valid.

<a id="v15"></a>

## V15 · Temporal snapshots and motion

Capture first frame, stable convergence, reset, camera cut, viewport/projection change and toggles. Use a slanted triangle where the previous clip midpoint projects to 2/3, a near-plane crossing, moving object and rotating sky. Read velocity and validity directly, then verify history sample choice. Reveal a patterned wall and exercise the debug edge overlay. Invalid, unsampled or changed surfaces must follow the chosen rejection policy, and the overlay must not enter normal history.

<a id="v16"></a>

## V16 · SSR projection, march and compositing

Use the analytic eye-crossing ray from view origin `(0,0,-2)` along `(.6,0,.8)`. Under the audit projection, X is +0.5 at distance 1 and −1 at unguarded distance 10. Correct behavior clips to the visible segment before dividing by W. Record candidate UVs for 1/5/95/96 steps, short/long paths, tails near an edge and a thin depth crossing. Check zero distance, zero weight and sky clear-depth bypass, then finite blending on a reflected high-radiance patch.

<a id="v17"></a>

## V17 · Transparent ordering and composition

Use two overlapping tinted panels whose Euclidean and view-depth orders disagree, an opaque occluder, and a foreground blend over background motion. Test equal keys and intersection limitations explicitly. Compare known straight-alpha composition, depth test, HDR and tone-map results. Check that foreground color is not shaded, reflected or reprojected with unrelated background geometry data. Keep intersecting-geometry limitations documented if the supported path intentionally sorts draw items.

<a id="v18"></a>

## V18 · SSAO and FXAA

Read back the full signed noise tile and sample indices on the AO pixel grid. Compare flat surfaces, corners, silhouette edges, clear background and out-of-viewport samples at odd/even AO extents. Exercise min/max distance, normal threshold and finite denominator policy. Run FXAA against horizontal, vertical and diagonal step images and flat zero-threshold inputs at normal and wide aspect. Check direction and pixel-space span independently of the final scene.

<a id="v19"></a>

## V19 · Environment bake and IBL

Bake a direction-colored and a longitude-periodic environment. Read every face/mip used by consumers, check explicit source LOD behavior on a high-frequency texture and inspect the actual integration LUT format. Compare selected BRDF coefficient samples and metal/dielectric roughness/grazing sweeps against the agreed analytic or reference bake. Run deferred and forward on equivalent content. Test edge continuity across source and output faces and across a point-shadow cube seam when policy changes.

<a id="v20"></a>

## V20 · Shader interface reflection

For each descriptor, verify actual stage compile/link and query active sampler locations and types, uniform-block bindings, sizes, member offsets and array/matrix strides. The baseline includes CameraBlock at binding 0/592 bytes and LightBlock at binding 1/784 bytes on the audited driver. Use C++ `sizeof`/`offsetof` for comparison, account for inactive members, and inject an ABI mismatch that links but fails validation.

<a id="v21"></a>

## V21 · Measurement and regression comparisons

Use Release, fixed scene/pose/resolution, same warmed cache and driver, and controlled toggles. Separate startup bake and import from steady-state. Record repeated before/after samples and variance for CPU submission and GPU timings, and include counts for draws, state calls, blits and copies where available. Report nominal storage and observed allocation or residency separately. Show nonblocking query availability and correct HUD count units. Compare numeric and visual fixtures from owning batches. Keep a hypothesis open if noise obscures a benefit, and record a no-change decision when measured trade-offs do not justify the patch.

<a id="v22"></a>

## V22 · Independent build and capability checks

Resolve Conan with an isolated, empty package cache on the local Windows machine and record the profile, toolchain, dependency graph and generation commands. Exercise the supported architecture and document how unsupported context, CPU or toolchain states are diagnosed. Rebuild Debug and Release and rerun V01 after any dependency trimming. Record any network or toolchain limitation that prevents the check and its follow-up.
