# Remediation roadmap

[Issue index](README.md) · [Coverage and evidence](audit-record.md)

Order the work around observable contracts. Several visual symptoms have multiple upstream causes. A bright patch, a two-surface motion fixture, a model carrying an asymmetric transform, and a strict GL state test are more diagnostic than judging the default scene alone.

## 1. Make failures reproducible and startup safe

Set up the small CPU, build and GL tests described by [CE-BLD-006](build.md#ce-bld-006). Start by making known failure cases visible in automation. Fresh Debug and Release smoke should remain prerequisites. Add the isolated log-path blocker, missing required model, invalid shader swap, independent read/draw framebuffer bindings, and constant-radiance exercises from the [audit record](audit-record.md#new-verification).

- Fix startup logging and asset-validity crashes first. Publish only validated shaders, models and textures. Resolve failed loads at the boundary, use a valid explicit fallback where supported, preserve the previous linked program on reload, and make the user-facing reload request one-shot. [CE-RUN-002](runtime.md#ce-run-002) · [CE-RES-005](resources.md#ce-res-005) · [CE-RES-006](resources.md#ce-res-006) · [CE-RES-007](resources.md#ce-res-007) · [CE-RUN-005](runtime.md#ce-run-005)
- Decouple the bootstrap, app resource root, and writable runtime state from the invoking directory and individual developer setup. Treat complete backend/context unwind as a follow-on to the controlled startup outcomes. [CE-BLD-001](build.md#ce-bld-001) · [CE-BLD-002](build.md#ce-bld-002) · [CE-BLD-005](build.md#ce-bld-005) · [CE-RUN-004](runtime.md#ce-run-004)
- **Exit condition.** Required-file and broken-shader cases fail in a controlled, distinguishable way. A normal startup still links all registered stages and exits normally. Project generation stops on dependency failure.

## 2. Establish framebuffer, radiance and camera contracts

- Define explicit render-target sizes, draw/read binding effects, viewport policy and reallocation. Fix the wrapper's attachment ownership and the drawable resize route as related patches with separate wrapper and application tests. Preserve external mip attachment use in the IBL bake. [CE-RES-008](resources.md#ce-res-008) · [CE-RES-012](resources.md#ce-res-012) · [CE-REN-004](renderer.md#ce-ren-004)
- Keep SSR and TAA intermediates in floating point, use the actual bloom result, and seed TAA into a known draw target. Establish one camera snapshot and one history-validity policy used for input, culling, camera/mesh matrices and color history. The TAA clear fix can be tested and merged independently while the snapshot refactor proceeds. [CE-REN-001](renderer.md#ce-ren-001) · [CE-REN-005](renderer.md#ce-ren-005) · [CE-REN-002](renderer.md#ce-ren-002) · [CE-REN-003](renderer.md#ce-ren-003) · [CE-RUN-001](runtime.md#ce-run-001)
- **Exit condition.** Values above one survive both enabled pre-tone effects. First/reset frames draw and blit from the correct target. All one-, two- and three-pass bloom cases sample the final write. View, culling and constants agree after movement; resize and restore use consistent valid extents.

## 3. Repair imported surface semantics before comparing materials and shadows

- Fix the Assimp matrix conversion and resource identity. Upload textures with explicit stride, color space and alpha rules before validating shader factors. Ensure the scene hierarchy has a validated mutation path before relying on transformed bounds, culling, orientation and history in new scenes. [CE-RES-001](resources.md#ce-res-001) · [CE-RES-002](resources.md#ce-res-002) · [CE-RES-003](resources.md#ce-res-003) · [CE-RES-004](resources.md#ce-res-004) · [CE-RES-021](resources.md#ce-res-021) · [CE-RUN-003](runtime.md#ce-run-003)
- Exercise mirrored and sheared transforms, map×factor semantics, and one shared alpha-mask rule for G-buffer and both shadow programs. Test rectangle shapes and camera angle separately from material classification. [CE-REN-010](renderer.md#ce-ren-010) · [CE-REN-011](renderer.md#ce-ren-011) · [CE-SHD-001](shaders.md#ce-shd-001) · [CE-SHD-002](shaders.md#ce-shd-002) · [CE-SHD-003](shaders.md#ce-shd-003)
- Evaluate accurate scene bounds before shadow fitting. Build independent caster coverage and validate clip range, editable projection parameters and bias against real light-space fixtures. The point/spot absence or selection behavior is a separate feature decision. [CE-REN-006](renderer.md#ce-ren-006) · [CE-REN-007](renderer.md#ce-ren-007) · [CE-REN-008](renderer.md#ce-ren-008) · [CE-REN-009](renderer.md#ce-ren-009) · [CE-REN-021](renderer.md#ce-ren-021) · [CE-SHD-014](shaders.md#ce-shd-014)
- **Exit condition.** Asymmetric glTF transforms match a reference, material readbacks match analytic factors and color space, a cutout agrees across all relevant passes, and an off-camera but light-visible caster behaves correctly.

## 4. Validate and improve screen-space and environment quality

- Resolve SSR projection clipping first, then stride, depth testing and compositing. Apply projective velocity and TAA surface validation after history and extent contracts are stable. Decide how transparent and sky pixels participate before tuning temporal rejection. [CE-SHD-007](shaders.md#ce-shd-007) · [CE-SHD-008](shaders.md#ce-shd-008) · [CE-SHD-009](shaders.md#ce-shd-009) · [CE-SHD-004](shaders.md#ce-shd-004) · [CE-SHD-005](shaders.md#ce-shd-005) · [CE-SHD-006](shaders.md#ce-shd-006) · [CE-REN-013](renderer.md#ce-ren-013) · [CE-REN-014](renderer.md#ce-ren-014)
- Capture AO and FXAA fixtures at fixed extents. Use flat images, simple silhouettes and horizontal/vertical edges to isolate sampling and numeric defects from art content. Group small domain fixes with corresponding analytical checks. [CE-SHD-010](shaders.md#ce-shd-010) · [CE-SHD-011](shaders.md#ce-shd-011) · [CE-SHD-012](shaders.md#ce-shd-012) · [CE-SHD-015](shaders.md#ce-shd-015) · [CE-SHD-016](shaders.md#ce-shd-016)
- Regenerate IBL from a directional periodic reference after the viewport fix. Verify source mip generation and LUT precision before rebalancing the specular/diffuse equations. [CE-RES-009](resources.md#ce-res-009) · [CE-RES-010](resources.md#ce-res-010) · [CE-RES-019](resources.md#ce-res-019) · [CE-SHD-013](shaders.md#ce-shd-013) · [CE-SHD-021](shaders.md#ce-shd-021)
- **Exit condition.** The synthetic fixtures verify finite values, correct depth/coverage, expected edge direction, and stable history. Visual comparisons document the driver and effect settings.

## 5. Measure, then simplify and optimize

Replace blocking and ambiguous profiling first, and establish one clean Release baseline at fixed settings. Gather draw counts, CPU submission and GPU time separately. Measure residency separately from nominal attachment sizes. Then compare individual changes to material submission, draw-list construction, disabled shadow work, texture uploads, post-process copies and filter kernels. [CE-RUN-006](runtime.md#ce-run-006) · [CE-REN-017](renderer.md#ce-ren-017) · [CE-REN-020](renderer.md#ce-ren-020) · [CE-REN-018](renderer.md#ce-ren-018) · [CE-REN-019](renderer.md#ce-ren-019) · [CE-REN-015](renderer.md#ce-ren-015) · [CE-RES-017](resources.md#ce-res-017) · [CE-SHD-020](shaders.md#ce-shd-020)

Decide supported renderer scope before activating incomplete MSAA, scaling light budgets or adding cross-platform builds. Narrow unused public interfaces when their contract duplicates a production path. Update the original technical documentation after the fixes and tests it describes. [CE-RES-011](resources.md#ce-res-011) · [CE-RES-022](resources.md#ce-res-022) · [CE-REN-016](renderer.md#ce-ren-016) · [CE-BLD-007](build.md#ce-bld-007) · [Documentation issues](documentation.md)

## Small patches to take independently

- Stop bootstrap on child-process failure, repair the TRACE argument, and declare `CTransform` where it is used. [CE-BLD-001](build.md#ce-bld-001) · [CE-BLD-003](build.md#ce-bld-003) · [CE-BLD-004](build.md#ce-bld-004)
- Select the actual bloom source and define zero soft-knee and zero TAA threshold behavior. Retain a separate integration test to account for the upstream HDR clamp. [CE-REN-005](renderer.md#ce-ren-005) · [CE-SHD-016](shaders.md#ce-shd-016) · [CE-SHD-005](shaders.md#ce-shd-005)
- Apply the requested runtime logger level after registration and consistently format mesh counts. [CE-RUN-008](runtime.md#ce-run-008) · [CE-REN-020](renderer.md#ce-ren-020)
