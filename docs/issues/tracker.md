# Central remediation tracker

[Issue index](README.md) · [Roadmap](roadmap.md) · [Verification](verification.md) · [Progress and handoff](progress.md)

Planning baseline is `b07dcd26ad303625a2eedcac58066b84db26ee36` on `AI-`. This page owns implementation state. The issue chapters retain evidence, rationale and detailed acceptance tests. Verification results are recorded in the [session handoff](progress.md). Earlier reproductions are in the [audit record](audit-record.md#new-verification).

- **Status** `Planned`, `Assess`, `In progress`, `Implemented`, `Verified`, `Blocked`, `Deferred`, or `Merged`. `Assess` means measure before deciding whether an optimization earns an implementation. `Implemented` means changed but not fully verified. `Deferred` and `Merged` require a reason or target in the [progress log](progress.md).

- **Priority and severity** carry forward the audit's P1–P4 and High/Medium/Low impact. The batch graph expresses the order needed to get trustworthy evidence, so a test or enabling change may precede the defect it unlocks.

- **Complexity** S is a localized change with a narrow test. M crosses inputs, wrappers, passes or build profiles. L changes several contracts or needs staged rendering/verification. These are change-size estimates, not delivery dates.

- **Dependencies** every issue inherits its batch prerequisites. A row's `After` lists additional issue-level ordering, including within a batch. Use the [batch cards](roadmap.md#batch-order) for named source entry points and scope boundaries.

## Active issues

### [R01](batches/foundations.md#r01) · Reproducible verification baseline

- [CE-BLD-001](build.md#ce-bld-001) · Bootstrap can continue after dependency installation fails. **Verified** · P2 · Medium · S. **Result** Absolute `PATH` lookup and `PATHEXT` order passed from an unrelated directory. Both Conan failure cases and Premake failure stop the sequence and propagate their exit code. [Independent evidence](progress.md#r01-acceptance-2026-12-08)
- [CE-BLD-003](build.md#ce-bld-003) · Compile-time TRACE exposes invalid IndexBuffer access. **Verified** · P2 · Low · S. **Result** Both configurations compile with `SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_TRACE`. Runtime filtering and the mesh index count passed. [Independent evidence](progress.md#r01-acceptance-2026-12-08)
- [CE-BLD-004](build.md#ce-bld-004) · STransform header depends on an unrelated include order. **Verified** · P3 · Low · S. **Result** Header-only translation unit builds without the PCH in Debug and Release. Both ordinary builds passed. [Independent evidence](progress.md#r01-acceptance-2026-12-08)
- [CE-BLD-006](build.md#ce-bld-006) · Build coverage stops before runtime and CPU–GLSL contracts. **Implemented** · P1 · Medium · L. After [CE-BLD-001](build.md#ce-bld-001), [CE-BLD-003](build.md#ce-bld-003), [CE-BLD-004](build.md#ce-bld-004). **Result** The local milestone passed independent review, including concurrent and nested runs, workspace cleanup, GPU exports and ordinary smoke. CPU and graphics CI remain open. [Independent evidence](progress.md#r01-acceptance-2026-12-08) · [Review backlog](#r01-review-backlog)

<a id="r02"></a>

### [R02](batches/foundations.md#r02) · Logging startup and configuration

**Accepted.** [Independent acceptance review](progress.md#r02-acceptance-2026-12-08)

- [CE-RUN-002](runtime.md#ce-run-002) · Failed log setup causes a null logger access at startup. **Verified** · P1 · High · S. **Result** Debug and Release kept console logging on directory and individual file failures. An injected duplicate exercised the controlled failure in `main`. Both ordinary builds completed startup and shutdown with normal and blocked `logs` paths. [Independent evidence](progress.md#r02-acceptance-2026-12-08)
- [CE-RUN-008](runtime.md#ce-run-008) · Log-level initialization ignores the requested level on the new loggers. **Verified** · P3 · Low · S. After [CE-RUN-002](runtime.md#ce-run-002). **Result** Fresh Debug and Release processes honored Warn across the startup loggers. Independent probes verified threshold and output behavior under named, global and combined overrides. Runtime and compile-time TRACE controls passed. [Independent evidence](progress.md#r02-acceptance-2026-12-08)

<a id="r03"></a>

### [R03](batches/foundations.md#r03) · Build, launch and writable state

**Accepted.** Fresh independent terminal verification satisfied V01 and V02. [Independent acceptance review](progress.md#r03-final-acceptance-2026-12-08)

- [CE-BLD-002](build.md#ce-bld-002) · Editor builds embed one machine's SDK and compiler paths. **Verified** · P2 · Medium · M. **Result** Both local x64 configurations built through the CLI and checked-in task commands with matching compilation databases. [Current verification](verification.md#v02) · [Independent evidence](progress.md#r03-final-acceptance-2026-12-08)
- [CE-BLD-005](build.md#ce-bld-005) · Runtime resources depend on the process working directory. **Verified** · P2 · Medium · M. **Result** Both configurations passed the root, output and standalone launches and ran with the checked-in launch settings applied directly. The shader override was confirmed at startup and reload. All 12 missing-directory controls exited `1` with the resolved path and reason on stderr before OpenGL. R04 covers invalid shader stages inside an admitted root. R05 owns required model and environment validity. [Independent evidence](progress.md#r03-final-acceptance-2026-12-08)
- [CE-BLD-009](build.md#ce-bld-009) · Runtime logs and mutable ImGui state are tracked. **Verified** · P3 · Low · S. After [CE-BLD-005](build.md#ce-bld-005). **Result** Both configurations independently restored a saved panel position and wrote logs and layout under default Local AppData while preserving checkout hashes and Git status. Blocked logs preserved layout persistence and blocked state preserved console startup.

### [R04](batches/foundations.md#r04) · Validated shader reload and input ownership

**Accepted.** Fresh independent CPU and graphics suites satisfied V01–V04 in Debug and Release. [Independent acceptance review](progress.md#r04-final-acceptance-2026-12-09)

- [CE-RES-007](resources.md#ce-res-007) · Shader reload builds removed files and publishes or retains the wrong programs. **Verified** · P1 · High · M. Debug and Release passed the publication, pixel and startup rejection checks. Shader-source, compile and link diagnostics retain their paths and reasons under supported suppressing filters. [Independent evidence](progress.md#r04-final-acceptance-2026-12-09)
- [CE-RUN-005](runtime.md#ce-run-005) · Scene input competes with ImGui and loses press edges. **Verified** · P2 · Medium · M. After [CE-RES-007](resources.md#ce-res-007). The corrected live runner completed V04 in both configurations. The mixed-ownership reload, numeric capture, deferred right presses, releases and split-focus controls passed. [Independent evidence](progress.md#r04-final-acceptance-2026-12-09)
- [CE-DOC-001](documentation.md#ce-doc-001) · Startup success messages are weak shader-validation evidence. **Verified** · P3 · Low · S. Historical and current verification distinguish startup logs, GL compile and link status, publication and controlled pixels. [Technical verification](../technical/build-and-verification.md#reproducible-verification)

### [R05](batches/foundations.md#r05) · Resource admission and startup unwind

**Accepted.** Fresh independent Debug and Release verification (Review Attempt 4) satisfied V01–V06, the approved 5-format image contract (`JPEG`, `PNG`, `BMP`, `TGA`, `Radiance HDR`; `PSD`, `PIC`, `GIF`, `PNM` compiled out), no-`stb` build task checks and 81/81 bundled-asset upstream qualification. [Independent acceptance review](progress.md#r05-acceptance-2026-12-21) · [Format contract](decisions.md#r05-third-escalation-proposal)

- [CE-RES-018](resources.md#ce-res-018) · Import path and embedded identifier APIs accept unsafe representations. **Verified** · P3 · Medium · S. **Result** Both configurations honored exact view lengths and rejected malformed or overflowing indices, excessive byte lengths and invalid dimensions. [V06](verification.md#v06) · [Independent evidence](progress.md#r05-acceptance-2026-12-21)
- [CE-RES-005](resources.md#ce-res-005) · Failed image decoding can publish invalid textures and reuse deleted names. **Verified** · P1 · High · M. After [CE-RES-018](resources.md#ce-res-018). **Result** Restricted `stb_image.h` to JPEG, PNG, BMP, TGA and Radiance HDR, hardened negative skip, 16-bit `short_read`, BMP/TGA palette bounds and HDR scanline fallback; independently confirmed byte-identical decode on all 81 bundled assets vs upstream v2.28 and verified V06 rejection of truncated supported inputs and 12 compiled-out PSD/PIC/GIF/PNM cases including red TGA recovery after rejected 16-bit RLE PSD. [Independent evidence](progress.md#r05-acceptance-2026-12-21) · [Format contract](decisions.md#r05-third-escalation-proposal)
- [CE-RES-006](resources.md#ce-res-006) · Asset validity is lost between loading and drawing. **Verified** · P1 · High · M. After [CE-RES-005](resources.md#ce-res-005), [CE-RES-007](resources.md#ce-res-007). **Result** Independently verified that both ordinary Debug and Release executables reject complete and truncated 16-bit RLE PSD, short TGA/BMP/JPEG and truncated/corrupt HDR replacements for `newport_loft.hdr` with exit `1`, resolved path and decode reason on stderr, and clean GL shutdown before frame entry, while complete flat HDR, TGA, BMP and JPEG launch normally. Required geometry, shader and bake rejection controls passed. [Independent evidence](progress.md#r05-acceptance-2026-12-21) · [Format contract](decisions.md#r05-third-escalation-proposal)
- [CE-RUN-004](runtime.md#ce-run-004) · Backend and scene startup lack a failure-safe unwind path. **Verified** · P2 · Medium · M. After [CE-RES-006](resources.md#ce-res-006). **Result** Both builds rejected injected startup failures, released objects with GL current, restored callbacks and passed retry, replacement and repeated teardown. [Independent evidence](progress.md#r05-acceptance-2026-12-21)

### [R06](batches/foundations.md#r06) · OpenGL diagnostics, VAOs and buffer safety

- [CE-RUN-006](runtime.md#ce-run-006) · OpenGL diagnostics misattribute errors and ignore the break toggle. **Planned** · P2 · Medium · M. **Verify** An intentional GL error names its true source and obeys break policy. Default Release avoids redundant global error polling as specified.
- [CE-RES-013](resources.md#ce-res-013) · The element buffer is uploaded before its owning VAO is available. **Planned** · P2 · Medium · S. After [CE-RUN-006](runtime.md#ce-run-006). **Verify** Test VAO 0 and another bound VAO. Element upload/attachment and indexed draw leave unrelated VAO state untouched.
- [CE-RES-020](resources.md#ce-res-020) · Buffer update APIs cannot safely reject all bad subranges or null input. **Planned** · P3 · Medium · S. After [CE-RUN-006](runtime.md#ce-run-006). **Verify** Reject null and overflow subranges before GL. Valid exact-bound and zero-size cases are deliberate.

### [R07](batches/frame.md#r07) · Framebuffer ownership and state

- [CE-RES-012](resources.md#ce-res-012) · Framebuffer helpers silently change bindings or proceed with invalid attachments. **Planned** · P2 · Medium · M. **Verify** Status inspection preserves split read/draw bindings. Invalid or absent attachments fail deliberately. Clear/bind/blit side effects are explicit.
- [CE-RES-008](resources.md#ce-res-008) · Framebuffer mutation leaves attachment storage, owners, and viewports stale. **Planned** · P1 · High · M. After [CE-RES-012](resources.md#ce-res-012). **Verify** Resize, add, remove and sample policy agree across metadata, GL attachments and lifetime. External mip viewport is correct.

### [R08](batches/frame.md#r08) · HDR, temporal reset and bloom routing

- [CE-REN-001](renderer.md#ce-ren-001) · SSR and TAA quantize scene radiance before tone mapping. **Planned** · P1 · High · S. **Verify** SSR alone, TAA alone and both preserve finite HDR values above one before tone mapping. Final display target keeps its intended range.
- [CE-REN-002](renderer.md#ce-ren-002) · TAA initialization submits to the previous framebuffer and publishes the clear. **Planned** · P1 · High · S. **Verify** First draw and manual reset write the selected current image and publish a valid history source.
- [CE-REN-005](renderer.md#ce-ren-005) · HDR reads the wrong bloom ping-pong target. **Planned** · P1 · Medium · S. After [CE-REN-001](renderer.md#ce-ren-001). **Verify** For 1, 2 and 3 blur passes tone mapping samples the last written image. Disabled bloom is neutral.
- [CE-SHD-016](shaders.md#ce-shd-016) · Bloom threshold controls violate the HDR extraction contract. **Planned** · P2 · Medium · S. After [CE-REN-001](renderer.md#ce-ren-001), [CE-REN-005](renderer.md#ce-ren-005). **Verify** Ramps verify finite hard and soft knees, zero-width handling and thresholds above one.

### [R09](batches/frame.md#r09) · Camera and scene transforms

- [CE-RUN-001](runtime.md#ce-run-001) · Camera translation leaves the cached view and frustum stale. **Planned** · P1 · High · M. **Verify** Translation updates pose, view/inverse, frustum and UBO in the same frame with UI open or closed.
- [CE-RUN-003](runtime.md#ce-run-003) · Inconsistent hierarchy links skip transforms, overwrite motion history or recurse indefinitely. **Planned** · P2 · High · M. **Verify** Verify valid composition, duplicate and dangling links, reparent, cycles and exactly one previous snapshot per entity.
- [CE-RES-001](resources.md#ce-res-001) · Assimp node transforms are transposed. **Planned** · P1 · High · S. **Verify** Compare imported asymmetric transforms and nested parent action with a reference. Validate affine coordinates and orientation.
- [CE-REN-011](renderer.md#ce-ren-011) · Culling sphere scaling can underestimate sheared geometry. **Planned** · P2 · Medium · S. After [CE-RUN-003](runtime.md#ce-run-003), [CE-RES-001](resources.md#ce-res-001). **Verify** Analytic shear and jitter-edge fixtures never reject visible geometry by an underestimated bound.

### [R10](batches/frame.md#r10) · Drawable resize and frame scheduling

- [CE-REN-004](renderer.md#ce-ren-004) · Resizing diverges drawable, pass, blit and camera dimensions. **Planned** · P1 · High · L. After [CE-RUN-001](runtime.md#ce-run-001). **Verify** Smaller, larger, odd, HiDPI and minimized/restored drawables use one defined extent. Preserve depth and presentation, reset history safely.
- [CE-RUN-007](runtime.md#ce-run-007) · Frame pacing spends work during inactivity and exposes raw stalls as movement. **Planned** · P3 · Low · M. After [CE-REN-004](renderer.md#ce-ren-004). **Verify** Test minimize, resume, long stalls and close. Movement is bounded and the idle scheduling policy is observable.
- [CE-DOC-003](documentation.md#ce-doc-003) · The resize description leaves GL clipping and rejected operations ambiguous. **Planned** · P3 · Low · S. After [CE-REN-004](renderer.md#ce-ren-004), [CE-RES-008](resources.md#ce-res-008). **Verify** Describe owned image resize, requested rectangles and clipping separately. Link evidence for actual behavior.

### [R11](batches/surface.md#r11) · Texture identity, storage and sampler policy

- [CE-RES-002](resources.md#ce-res-002) · Material names and importer addresses alias unrelated resources. **Planned** · P1 · High · M. **Verify** Same-name materials and similar embedded indices across different imports do not alias. Repeated correct identities reuse storage.
- [CE-RES-003](resources.md#ce-res-003) · Tightly packed texture rows use an incompatible GL unpack stride. **Planned** · P2 · High · S. **Verify** Padded 3x2 RGB readback matches both rows. Prior unpack state is restored and both loaders use the same upload rule.
- [CE-RES-004](resources.md#ce-res-004) · Embedded texture color space follows channel count instead of material role. **Planned** · P1 · High · M. After [CE-RES-002](resources.md#ce-res-002), [CE-RES-003](resources.md#ce-res-003). **Verify** Disk and embedded uploads of the same bytes use correct linear or sRGB representation by role.
- [CE-RES-014](resources.md#ce-res-014) · Shared texture mutation disables normal-map mipmaps and leaks sampler policy across roles. **Planned** · P2 · Medium · M. After [CE-RES-002](resources.md#ce-res-002), [CE-RES-004](resources.md#ce-res-004). **Verify** Role-specific sampler state and minification are independent when images are shared. Mip policy is explicit.
- [CE-RES-021](resources.md#ce-res-021) · Grayscale-alpha image uploads lose alpha and misrepresent grayscale color. **Planned** · P3 · Medium · S. After [CE-RES-003](resources.md#ce-res-003), [CE-RES-004](resources.md#ce-res-004). **Verify** Grayscale and grayscale-alpha fixtures verify color, actual coverage and compact scalar/data roles.

### [R12](batches/surface.md#r12) · Material inputs and coverage parity

- [CE-RES-015](resources.md#ce-res-015) · Material import discards glTF texture coordinates, scale and occlusion metadata. **Planned** · P3 · Medium · M. After [CE-RES-014](resources.md#ce-res-014). **Verify** Define supported UV and sampler metadata, normal scale and AO strength. Exercise supported data and diagnose unsupported maps.
- [CE-SHD-001](shaders.md#ce-shd-001) · Textured materials lose imported PBR factors. **Planned** · P1 · High · M. After [CE-RES-004](resources.md#ce-res-004), [CE-RES-015](resources.md#ce-res-015). **Verify** glTF sampled color, metallic and roughness multiply factors in deferred and forward paths. Preserve legacy behavior where specified.
- [CE-SHD-002](shaders.md#ce-shd-002) · Alpha coverage disagrees between color and shadow stages. **Planned** · P1 · High · M. After [CE-SHD-001](shaders.md#ce-shd-001), [CE-RES-021](resources.md#ce-res-021). **Verify** Scalar/ramp/separate-map masks agree in geometry and all shadow passes. BLEND keeps its intended coverage.
- [CE-SHD-018](shaders.md#ce-shd-018) · Masked and blended color stages need derivatives after divergent discard. **Planned** · P2 · Medium · M. After [CE-SHD-002](shaders.md#ce-shd-002). **Verify** Distant color-coded mip fixtures maintain correct finite sampling on both sides of a varying discard.

### [R13](batches/surface.md#r13) · Facing and tangent frames

- [CE-REN-010](renderer.md#ce-ren-010) · Mirrored instances use the wrong front-face convention. **Planned** · P2 · Medium · M. After [CE-RES-001](resources.md#ce-res-001). **Verify** Mirrored and ordinary instances agree on front-face orientation in geometry, forward and each shadow pass. Reset global winding state.
- [CE-SHD-003](shaders.md#ce-shd-003) · Tangent frames are wrong under nonuniform transforms. **Planned** · P2 · Medium · M. After [CE-REN-010](renderer.md#ce-ren-010). **Verify** Verify an analytic normal/tangent basis under nonuniform scale, shear and mirroring. Degenerate inputs have finite behavior.

### [R14](batches/surface.md#r14) · Light admission and projection

- [CE-REN-007](renderer.md#ce-ren-007) · Shadow-fit bounds are built before scene transforms and stay stale. **Planned** · P2 · Medium · M. After [CE-RUN-003](runtime.md#ce-run-003), [CE-RES-001](resources.md#ce-res-001). **Verify** Initial and changed world bounds reflect imported and scene transforms without unnecessary rebuilds.
- [CE-REN-008](renderer.md#ce-ren-008) · Point-light shadow clip range is unrelated to distance from the emitter. **Planned** · P2 · Medium · M. After [CE-REN-007](renderer.md#ce-ren-007). **Verify** Off-center point lights use an intentional range consistent between stored radial depth, casting and comparison.
- [CE-REN-009](renderer.md#ce-ren-009) · Editable light inputs can produce singular or nonfinite shadow matrices. **Planned** · P2 · Medium · M. After [CE-REN-007](renderer.md#ce-ren-007). **Verify** Invalid position/direction/cone inputs never submit singular or non-finite light matrices. Ordered angle behavior is tested.
- [CE-REN-016](renderer.md#ce-ren-016) · The editor exposes lights that cannot reach the GPU. **Planned** · P3 · Low · S. After [CE-REN-009](renderer.md#ce-ren-009). **Verify** Render and editor report the same deterministic admitted slots in empty, single and over-capacity cases.
- [CE-SHD-015](shaders.md#ce-shd-015) · Lighting can output non-finite radiance from ordinary editor inputs. **Planned** · P2 · Medium · M. After [CE-REN-009](renderer.md#ce-ren-009). **Verify** Coincident vectors, zero attenuation and equal cutoffs produce finite intended radiance in both shader paths.

### [R15](batches/surface.md#r15) · Shadow caster coverage and lookup

- [CE-REN-006](renderer.md#ce-ren-006) · Camera culling drops offscreen shadow casters. **Planned** · P2 · Medium · M. After [CE-REN-007](renderer.md#ce-ren-007), [CE-REN-008](renderer.md#ce-ren-008). **Verify** An off-camera caster can affect an on-camera receiver. Camera visibility and per-light culling remain independent.
- [CE-REN-021](renderer.md#ce-ren-021) · Shadow culling can remove every triangle of an open one-sided caster. **Planned** · P3 · Medium · S. After [CE-REN-006](renderer.md#ce-ren-006), [CE-REN-010](renderer.md#ce-ren-010). **Verify** One-sided cards, double-sided masks, closed solids and mirrored cases meet explicit culling and bias expectations.
- [CE-SHD-014](shaders.md#ce-shd-014) · Shadow queries use scale-dependent bias and incomplete domain checks. **Planned** · P2 · Medium · M. After [CE-REN-008](renderer.md#ce-ren-008), [CE-REN-009](renderer.md#ce-ren-009), [CE-REN-021](renderer.md#ce-ren-021). **Verify** Compare near/far and frustum-edge casters against bounded bias and finite out-of-range policy.
- [CE-REN-015](renderer.md#ce-ren-015) · Disabling shadows still computes and renders every active shadow map. **Planned** · P3 · Medium · S. After [CE-REN-006](renderer.md#ce-ren-006). **Verify** No shadow submissions when disabled. Enabled and no-light modes preserve output and texture-state contracts.

### [R16](batches/effects.md#r16) · Temporal snapshots, motion and sky

- [CE-REN-003](renderer.md#ce-ren-003) · Camera matrix history and TAA color history lack a common validity policy. **Planned** · P1 · High · M. After [CE-REN-002](renderer.md#ce-ren-002), [CE-RUN-001](runtime.md#ce-run-001), [CE-REN-004](renderer.md#ce-ren-004). **Verify** First frame, reset, cut, projection change and feature toggle maintain valid color and matrix history epochs.
- [CE-SHD-004](shaders.md#ce-shd-004) · Velocity interpolates previous projected vertices in the wrong screen space. **Planned** · P2 · Medium · M. After [CE-REN-003](renderer.md#ce-ren-003). **Verify** Raster motion matches a homogeneous reference for slanted geometry and previous near-plane crossings.
- [CE-SHD-005](shaders.md#ce-shd-005) · TAA edge weighting accepts undefined and inverted inputs. **Planned** · P2 · Medium · S. After [CE-REN-003](renderer.md#ce-ren-003). **Verify** TAA threshold and weights are finite at zero/flat inputs and never increase history on stronger edges unintentionally.
- [CE-REN-014](renderer.md#ce-ren-014) · Skybox reprojection lacks rotational motion and uses a different sample position. **Planned** · P3 · Medium · M. After [CE-REN-003](renderer.md#ce-ren-003). **Verify** Rotating sky uses valid rotation reprojection or an explicit history rejection. Stationary sky stays stable with jitter.

### [R17](batches/effects.md#r17) · SSR ray and compositing correctness

- [CE-SHD-007](shaders.md#ce-shd-007) · SSR traces the wrong projected ray when an endpoint crosses the eye. **Planned** · P1 · High · M. After [CE-REN-001](renderer.md#ce-ren-001), [CE-REN-004](renderer.md#ce-ren-004). **Verify** Analytic ray clips before dividing by W. Zero max distance copies input and projected ray agrees across eye crossings.
- [CE-SHD-008](shaders.md#ce-shd-008) · SSR stride and batching skip valid candidates. **Planned** · P2 · Medium · M. After [CE-SHD-007](shaders.md#ce-shd-007). **Verify** Test 1, 5, 95 and 96 candidates and edge batches. Validate valid intervals, strides and thin-geometry intersections.
- [CE-SHD-009](shaders.md#ce-shd-009) · SSR treats background as geometry and can extrapolate scene color. **Planned** · P2 · Medium · M. After [CE-SHD-007](shaders.md#ce-shd-007), [CE-SHD-008](shaders.md#ce-shd-008). **Verify** Clear depth and zero reflectivity are neutral. Misses preserve source and compositing remains finite with intended gain.
- [CE-DOC-002](documentation.md#ce-doc-002) · SSR's documented step cap omits stride changes and partial batches. **Planned** · P3 · Low · S. After [CE-SHD-008](shaders.md#ce-shd-008). **Verify** Published stride, count limits and partial groups agree with the tested tracer.

### [R18](batches/effects.md#r18) · Transparent composition and history confidence

- [CE-REN-012](renderer.md#ce-ren-012) · Euclidean distance can sort transparent panels in reverse depth order. **Planned** · P2 · Medium · S. After [CE-RUN-001](runtime.md#ce-run-001). **Verify** Compare overlapping translucent panels with a known depth order and stable ties. Keep limits for intersecting geometry explicit.
- [CE-REN-013](renderer.md#ce-ren-013) · Transparent composition is post-processed using opaque surface attributes. **Planned** · P2 · Medium · L. After [CE-REN-012](renderer.md#ce-ren-012), [CE-SHD-009](shaders.md#ce-shd-009). **Verify** Blended color never uses unrelated opaque metadata. Preserve opaque occlusion and current HDR/tone-map path.
- [CE-SHD-006](shaders.md#ce-shd-006) · TAA accepts history from a different surface. **Planned** · P2 · Medium · L. After [CE-SHD-004](shaders.md#ce-shd-004), [CE-REN-013](renderer.md#ce-ren-013). **Verify** Reveal/reproject fixtures reject different surfaces and debug overlays leave normal history and bloom unchanged.

### [R19](batches/effects.md#r19) · SSAO and FXAA sampling

- [CE-SHD-010](shaders.md#ce-shd-010) · SSAO noise remaps signed samples and skips half the tile. **Planned** · P2 · Medium · S. After [CE-REN-004](renderer.md#ce-ren-004). **Verify** Read back the 4x4 signed noise population and check the full tile footprint at half-resolution.
- [CE-SHD-011](shaders.md#ce-shd-011) · SSAO reconstructs nonexistent surfaces at boundaries. **Planned** · P2 · Medium · M. After [CE-SHD-010](shaders.md#ce-shd-010). **Verify** Flat planes, depth-clear background, edges and half/full transitions produce neutral/finite and depth-consistent AO.
- [CE-SHD-012](shaders.md#ce-shd-012) · FXAA mixes end-search coordinates with across-edge sampling. **Planned** · P2 · Medium · M. After [CE-REN-004](renderer.md#ce-ren-004). **Verify** Horizontal, vertical and diagonal edges agree with reference direction. Pixel units, aspect and zero thresholds are safe.

### [R20](batches/effects.md#r20) · Environment bake and split-sum IBL

- [CE-RES-009](resources.md#ce-res-009) · IBL prefilter requests source mips the skybox never generates. **Planned** · P2 · Medium · M. After [CE-RES-008](resources.md#ce-res-008). **Verify** Query source face levels and explicit LOD on high-frequency input. Generate a usable source mip chain.
- [CE-RES-010](resources.md#ce-res-010) · BRDF LUT attaches normalized RG8 behind a float framebuffer specification. **Planned** · P2 · Medium · S. After [CE-RES-008](resources.md#ce-res-008). **Verify** Inspect the actual LUT attachment format and compare integration samples against an agreed tolerance.
- [CE-RES-019](resources.md#ce-res-019) · Environment sampling does not filter across periodic boundaries. **Planned** · P3 · Low · S. After [CE-RES-009](resources.md#ce-res-009). **Verify** Verify longitude, cube seam and point-shadow edge behavior with a continuous periodic reference and valid mips.
- [CE-SHD-013](shaders.md#ce-shd-013) · Specular IBL combines LUT coefficients with an inconsistent Fresnel input. **Planned** · P2 · Medium · M. After [CE-RES-009](resources.md#ce-res-009), [CE-RES-010](resources.md#ce-res-010), [CE-RES-019](resources.md#ce-res-019). **Verify** Grazing-angle dielectric/metal reference and deferred/forward parity agree with the selected LUT Fresnel basis.

### [R21](batches/quality.md#r21) · Repeatable CPU and GLSL contract validation

- [CE-SHD-017](shaders.md#ce-shd-017) · The same shader contracts are maintained in multiple incompatible forms. **Planned** · P3 · Low · M. After [CE-BLD-006](build.md#ce-bld-006). **Verify** Validate UBO members and strides, sampler slots and required stage interfaces across all registered links. A deliberate mismatch fails.

### [R22](batches/quality.md#r22) · Asynchronous profiling and useful stats

- [CE-REN-017](renderer.md#ce-ren-017) · The GPU profiler serializes submission and overwrites nested ranges. **Planned** · P2 · Medium · M. After [CE-RUN-006](runtime.md#ce-run-006). **Verify** Nested ranges remain attributable, GPU timing resolves asynchronously and disabled/unavailable timing never stalls submission.
- [CE-REN-020](renderer.md#ce-ren-020) · Performance statistics confuse unavailable timings with zero and misformat draw counts. **Planned** · P3 · Low · S. After [CE-REN-017](renderer.md#ce-ren-017). **Verify** Large mesh counts and missing/skipped/pending timings display correctly in both configurations.

### [R23](batches/quality.md#r23) · Import and draw submission efficiency

- [CE-RES-017](resources.md#ce-res-017) · Repeated mesh references cause duplicate uploads and retain full CPU vertex payloads. **Assess** · P3 · Medium · M. After [CE-REN-007](renderer.md#ce-ren-007), [CE-RES-002](resources.md#ce-res-002). **Verify** Compare repeated node mesh upload/layout counts and bounds parity. Measure import or retained-memory benefit.
- [CE-REN-018](renderer.md#ce-ren-018) · Draw-list assembly and submission pay repeated work that sorting does not remove. **Assess** · P3 · Medium · M. After [CE-RES-017](resources.md#ce-res-017), [CE-REN-012](renderer.md#ce-ren-012), [CE-REN-017](renderer.md#ce-ren-017). **Verify** Preserve ordering and culling while comparing actual state calls, copies and CPU submission cost.

### [R24](batches/quality.md#r24) · Post-processing traffic and kernel efficiency

- [CE-REN-019](renderer.md#ce-ren-019) · Render targets and full-frame transfers make each enabled effect costly to stage. **Assess** · P3 · Medium · L. After [CE-REN-001](renderer.md#ce-ren-001), [CE-REN-004](renderer.md#ce-ren-004), [CE-REN-017](renderer.md#ce-ren-017). **Verify** Record allocation and pass traffic, then compare buffer formats/copies under image tolerance and measured memory or timing benefit.
- [CE-SHD-020](shaders.md#ce-shd-020) · Fullscreen filters repeat per-pixel samples and calculations. **Assess** · P3 · Low · M. After [CE-REN-017](renderer.md#ce-ren-017), [CE-SHD-005](shaders.md#ce-shd-005), [CE-SHD-016](shaders.md#ce-shd-016). **Verify** Measure TAA/bloom kernel reuse against identical settings. Keep motion, impulse and bright-edge fixtures in tolerance.
- [CE-SHD-021](shaders.md#ce-shd-021) · Roughness-zero environment prefilter repeats a single lookup. **Assess** · P3 · Low · S. After [CE-RES-009](resources.md#ce-res-009), [CE-SHD-013](shaders.md#ce-shd-013). **Verify** Compare the mirror-mip shortcut with a reference readback and measure bake time independently.

### [R25](batches/quality.md#r25) · Optional framebuffer and graphics API scope

- [CE-RES-011](resources.md#ce-res-011) · Optional stencil and multisample framebuffer paths are incomplete. **Planned** · P3 · Medium · M. After [CE-RES-008](resources.md#ce-res-008), [CE-RES-012](resources.md#ce-res-012). **Verify** Enforce the supported stencil/MSAA matrix, or reject unsupported combinations before GL. Test each supported type.
- [CE-RES-016](resources.md#ce-res-016) · GL handle ownership is wider than the lifetime of its context. **Planned** · P3 · Medium · M. After [CE-RUN-004](runtime.md#ce-run-004), [CE-RES-013](resources.md#ce-res-013). **Verify** Explicitly enforce context ownership or supported recreation. Late handles/helpers cannot delete against a dead context.
- [CE-RES-022](resources.md#ce-res-022) · Public graphics helpers expose stale contracts outside the main renderer. **Planned** · P4 · Low · M. After [CE-RES-002](resources.md#ce-res-002), [CE-RES-016](resources.md#ce-res-016). **Verify** Trace convenience callers and prove each retained helper matches the live API. Removed paths have no supported consumer.

### [R26](batches/quality.md#r26) · Supported platform and dependency reproducibility

- [CE-BLD-007](build.md#ce-bld-007) · Hardware and platform requirements are implicit. **Planned** · P3 · Low · S. After [CE-BLD-002](build.md#ce-bld-002). **Verify** Publish and enforce the supported Windows/x64/GL/AVX2 contract with clear capability diagnostics.
- [CE-BLD-008](build.md#ce-bld-008) · Dependency resolution is only partially reproducible. **Planned** · P3 · Low · M. After [CE-BLD-001](build.md#ce-bld-001), [CE-BLD-007](build.md#ce-bld-007). **Verify** Exercise supported profiles with an isolated, empty Conan cache on the local Windows machine. Lock the resolved graph and verify both builds before pruning unused dependencies.

## R01 review backlog

- **Low severity · High confidence · Batch-related.** The bootstrap stage fixture supplies `conan.cmd` but inherits the worker's `PATHEXT`. A controlled run with `PATHEXT=.EXE` and no other Conan candidate failed before stage propagation could be checked. Give the fixture an explicit extension list for its own stub while retaining the separate production lookup check. Track with [CE-BLD-006](build.md#ce-bld-006). [Fixture](../../tests/verify.py#L89) [Independent evidence](progress.md#r01-acceptance-2026-12-08)
- **Low severity · High confidence · Out of scope.** The tracked engine and rotating logs had generated changes at review start. Their hashes stayed stable during verification. The existing writable-state work covers the root cause under [CE-BLD-009](build.md#ce-bld-009). [Independent evidence](progress.md#r01-acceptance-2026-12-08)
- **High confidence · Out of scope for R01.** The baseline reproductions for [CE-RUN-001](runtime.md#ce-run-001), [CE-RUN-003](runtime.md#ce-run-003), [CE-RUN-008](runtime.md#ce-run-008), [CE-RES-008](resources.md#ce-res-008) and [CE-RES-001](resources.md#ce-res-001) were assigned to their respective implementation batches. [Independent evidence](progress.md#r01-acceptance-2026-12-08)

## R02 follow-up backlog

- **Low severity · High confidence · Pre-existing and outside R02.** `logging::getLogger` creates an unrecognized name using a mandatory file sink and manual registration. A blocked destination can make this helper throw, and at creation its default Info level can differ from the configured logging level. Source inspection found zero engine callers. Assess alongside writable-state policy and verify failed file creation and effective levels if arbitrary logger creation is retained. [Helper implementation](../../src/Engine/Util/Logging.cpp#L154)
- **Low severity · High confidence · R02 verification coverage.** The versioned runner checks path collisions and fixture-level registry rollback. The independent review additionally exercised Windows write-denial and the application exit branch using scratch controls. Consider retaining those controls if startup failure behavior is extended. [Versioned cases](../../tests/verify.py#L175) · [Independent evidence](progress.md#r02-acceptance-2026-12-08)
- **High confidence · Pre-existing and outside R02.** The review reproduced the expected failures in [CE-RUN-001](runtime.md#ce-run-001), [CE-RUN-003](runtime.md#ce-run-003), [CE-RES-008](resources.md#ce-res-008) and [CE-RES-001](resources.md#ce-res-001). Their existing tracker entries retain their severities and owning batches. [Independent evidence](progress.md#r02-acceptance-2026-12-08)

## R03 follow-up backlog

- **Medium severity · High confidence · Batch-related, non-blocking.** An incremental Debug build failed with MSB3027/MSB3021 when a staged asset file was replaced by a directory containing a new asset at the same relative path. The copy runs before removal of the stale file occupying the directory path. Clean and rebuild recovered in the scratch fixture. The current inventory and the ordinary add/edit/remove cases passed. Consider covering file-to-directory transitions when staging is extended. Evidence is in `build/r03-review-controls/file-to-directory-incremental.log` and `file-to-directory-recovery.log`. [Staging target](../../Directory.Build.targets#L27)
- **Low severity · High confidence · Batch-related, non-blocking.** MSBuild skipped a scratch shader whose content changed from `// A` to `// B` with the same size and modification time. The incremental build succeeded and left `// A` staged. `SkipUnchangedFiles` relies on size and modification time. A workflow that preserves timestamps can therefore leave stale resource bytes. The staged copy refreshed after changing the timestamp. Ordinary edits and clean staging passed. See `build/r03-final-review-controls/preserved-timestamp-results.log`. [Staging target](../../Directory.Build.targets#L27)
- **Verification infrastructure · Observed.** Windows Application Control rejected some freshly linked local executables at process creation with WinError 4551. Other runs passed with the same source. Document a runner profile that can consistently execute local build outputs as part of [CE-BLD-006](build.md#ce-bld-006). [R03 evidence](progress.md#r03-2026-12-08)
- **Concurrent installations · Source-confirmed.** Multiple processes using the default per-user state share log destinations and layout writes. The existing truncation and rotating-file behavior applies to this location. Assess shared state and per-process log ownership if simultaneous app launches become a supported workflow. [State contract](../technical/build-and-verification.md#launch-and-distribution)
- **Debug assertion resolved by R04.** A deliberately invalid geometry file loaded from the shader override triggered the Debug compile-error assertion during R03 review. Independent R04 checks retained the previous geometry program and continued rendering in both configurations. [Independent R03 evidence](progress.md#r03-independent-recheck-2026-12-08) · [Independent R04 evidence](progress.md#r04-acceptance-2026-12-08)

## R04 follow-up backlog

- **Temporal history after live edits · Low severity for R04 · High confidence in the source behavior · Batch-related, non-blocking.** A newly published program can change color or velocity while the TAA resolve continues sampling history produced by the old programs. Whole-frame impact remains unmeasured. Assess reload-triggered history invalidation under [CE-REN-003](renderer.md#ce-ren-003) using an edit with a controlled radiance or motion discontinuity. [Reload action](../../src/Engine/Scenes/TestScene.cpp#L135) · [TAA resolve](../../src/Engine/Systems/SRender.cpp#L1059)
- **Successful shader build diagnostics · Low severity · High confidence in the source behavior · Batch-related, non-blocking.** Debug disables the entire shader-compiler message source, and the wrapper reads driver logs on failure. A driver warning from a successful compile or link can therefore lose its reporting path. Evaluate successful-build warnings alongside the GL diagnostics policy in [CE-RUN-006](runtime.md#ce-run-006). [Debug message filter](../../src/Engine/Util/OpenGLUtil.cpp#L84) · [Compile and link checks](../../src/Engine/Graphics/Shader.cpp#L93)
- **Existing fixture failures · High confidence from reproduction · Outside R04.** V01 reproduced the camera, hierarchy, Assimp matrix and framebuffer resize defects under [CE-RUN-001](runtime.md#ce-run-001), [CE-RUN-003](runtime.md#ce-run-003), [CE-RES-001](resources.md#ce-res-001) and [CE-RES-008](resources.md#ce-res-008). Severity and acceptance remain with the owning issues. [Independent R04 evidence](progress.md#r04-final-acceptance-2026-12-09)

## R05 follow-up backlog

- **Paletted PNG index bounds in upstream `stb_image.h` · Low severity · High confidence · Pre-existing, non-blocking.** `stbi__expand_png_palette` allocates an uninitialized `palette[1024]` array and ignores `pal_len` (`STBI_NOTUSED(len)`), so a complete, CRC- and zlib-valid paletted PNG with fewer than 256 PLTE entries and an in-byte index `>= pal_len` reads uninitialized bytes within the 1024-byte stack array instead of failing like BMP/TGA. Not a truncation issue and outside Option A's explicit hardening list; consider rejecting `index >= pal_len` (or zero-initializing/validating `palette`) if untrusted paletted PNGs become a requirement. [Palette expansion](../../src/Bindings/stb_image.h#L5009) · [Review attempt 4](progress.md#r05-acceptance-2026-12-21)
- **Direct `stbi_loadf_from_memory` zero-height HDR · Low severity · High confidence · Defense-in-depth, non-blocking.** Calling `stbi_loadf_from_memory` directly on `#?RADIANCE` with `-Y 0 +X 4` returns non-null if `image_input::validateHdr` and `Texture::validateImageSize` are bypassed. All three production `Texture` decode routes invoke both guards before GL upload or publication, so zero-dimension HDR cannot be admitted in CamEngine; consider rejecting `width == 0 || height == 0` inside `stbi__hdr_load` if direct raw `stbi_loadf_*` callers are ever added. [HDR validator](../../src/Engine/Graphics/ImageInput.cpp) · [Review attempt 4](progress.md#r05-acceptance-2026-12-21)
- **Existing fixture failures · Out of scope · High confidence.** Existing camera, hierarchy, imported transform and framebuffer resize failures reproduced under [CE-RUN-001](runtime.md#ce-run-001), [CE-RUN-003](runtime.md#ce-run-003), [CE-RES-001](resources.md#ce-res-001) and [CE-RES-008](resources.md#ce-res-008). Their existing owners and priorities remain unchanged. [Review attempt 4](progress.md#r05-acceptance-2026-12-21)

- **GLAD error attribution · High confidence.** The installed GLAD debug dispatch consumes a GL error in its post-call callback before outer `GL_CHECK` can observe it. R05 resource acquisition uses raw GLAD entry points for checked storage, attachment and bake draw submissions. The general dispatch and callback interactions remain assigned to [CE-RUN-006](runtime.md#ce-run-006). [R05 evidence](progress.md#r05-correction-2026-12-09)
- **ImGui device object lifetime.** Long-lived context-owned handle work remains with [CE-RES-016](resources.md#ce-res-016). The independent first-frame probe confirmed that the startup device failure and unwind belong to [CE-RUN-004](runtime.md#ce-run-004). [Independent review](progress.md#r05-acceptance-2026-12-09)

## Merged and reserved IDs

- [CE-SHD-019](shaders.md#ce-shd-019) · **Merged** into [CE-RES-019](resources.md#ce-res-019). The owner is R20. Both the panorama longitude and cubemap filtering seams use the same fixture and policy. The identifier is retained as an alias.
