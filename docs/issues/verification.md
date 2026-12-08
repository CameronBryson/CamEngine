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

Compile all registered pairings with `GL_COMPILE_STATUS` and `GL_LINK_STATUS`. Test a syntactically broken stage, an invalid stage interface, a valid fragment edit and a valid geometry edit in a copied shader directory. Verify the selected program ID or a distinguishing draw result before and after reload. A failed candidate leaves the previous output intact. Count reload events and check the status message matches what was published. Check the explicitly chosen startup-only or rebake behavior for IBL shaders.

<a id="v04"></a>

## V04 · UI and input routing

Send a press and release in the same polling interval, hold R across multiple frames, hold movement for multiple frames, and switch focus with inputs held. Exercise numeric widget arrows, mouse capture, and Escape with and without an active widget. Record scene input events and ImGui capture state rather than inferring event ownership from a camera image alone.

<a id="v05"></a>

## V05 · Partial initialization and resource lifetime

Inject GLFW/GLAD/backend and first target failures at their acquisition boundaries. Observe reverse cleanup while the context remains current. Verify access to the window singleton and cached handles after shutdown. Verify orderly cleanup for normal exit and repeated scene transitions. For context-owned helpers or externally retained handles, exercise the chosen ownership or explicit rejection path. Count equivalent acquisition and release where possible.

<a id="v06"></a>

## V06 · Import errors and path representations

In a temp copy remove only the Helmet glTF and preserve the other inputs. Also try empty models, corrupt or missing ordinary/embedded/HDR images, truncated buffers, stale cache keys, malformed embedded indices, non-terminated substring views and material-less meshes in both draw orders. Verify the return/diagnostic comes from the proper boundary. Missing required content needs a deliberate failure and optional fallback needs valid explicit storage when it is supported.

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
