# CamEngine engineering backlog

This audit records **83 open issues** in the December 5, 2026 working tree on `AI-`, based on `c0125ef1dea820be49a88222152f7efa6e1fda9d`. It includes the 36 local tracked edits present at audit start. Findings distinguish measured behavior, source-confirmed defects, artifacts still to reproduce, design concerns, and performance work to measure.

## How to use the backlog

- Use the [remediation roadmap](roadmap.md) to choose an order. It groups changes around the producer or owner that must be fixed before downstream tests become meaningful.
- Use the [audit record](audit-record.md) for verification results, inventory and limits. Use the [technical knowledge base](../technical/README.md) for a system walkthrough.
- [Runtime and scene](runtime.md) contains 8 issues.
- [Renderer orchestration](renderer.md) contains 21 issues.
- [Shader correctness](shaders.md) contains 20 issues.
- [Graphics resources and import](resources.md) contains 22 issues.
- [Build and portability](build.md) contains 9 issues.
- [Documentation corrections](documentation.md) contains 3 issues.

Issue IDs are permanent and link to explicit anchors. Preserve the ID if the title or file changes, keep aliases for moved or merged entries, and record verification and resolution when closing an issue. CE-SHD-019 is reserved as the draft alias of [CE-RES-019](resources.md#ce-res-019).

**Severity** describes impact under the stated condition. **Priority** includes activation in current code, foundational dependencies, scope and cost. **Confidence** applies to the stated claim. A source-confirmed equation or state error can still have unmeasured artifact severity across scenes and drivers.

## Central issue index

### P1 · Fix foundations and high-impact active failures (18)

- [CE-RUN-001](runtime.md#ce-run-001) · Camera translation leaves the cached view and frustum stale · High
- [CE-RUN-002](runtime.md#ce-run-002) · Failed log setup causes a null logger access at startup · High
- [CE-REN-001](renderer.md#ce-ren-001) · SSR and TAA quantize scene radiance before tone mapping · High
- [CE-REN-002](renderer.md#ce-ren-002) · TAA initialization submits to the previous framebuffer and publishes the clear · High
- [CE-REN-003](renderer.md#ce-ren-003) · Camera matrix history and TAA color history lack a common validity policy · High
- [CE-REN-004](renderer.md#ce-ren-004) · Resizing diverges drawable, pass, blit and camera dimensions · High
- [CE-REN-005](renderer.md#ce-ren-005) · HDR reads the wrong bloom ping-pong target · Medium
- [CE-SHD-001](shaders.md#ce-shd-001) · Textured materials lose imported PBR factors · High
- [CE-SHD-002](shaders.md#ce-shd-002) · Alpha coverage disagrees between color and shadow stages · High
- [CE-SHD-007](shaders.md#ce-shd-007) · SSR traces the wrong projected ray when an endpoint crosses the eye · High
- [CE-RES-001](resources.md#ce-res-001) · Assimp node transforms are transposed · High
- [CE-RES-002](resources.md#ce-res-002) · Material names and importer addresses alias unrelated resources · High
- [CE-RES-004](resources.md#ce-res-004) · Embedded texture color space follows channel count instead of material role · High
- [CE-RES-005](resources.md#ce-res-005) · Failed image decoding can publish invalid textures and reuse deleted names · High
- [CE-RES-006](resources.md#ce-res-006) · Asset validity is lost between loading and drawing · High
- [CE-RES-007](resources.md#ce-res-007) · Shader reload builds removed files and publishes or retains the wrong programs · High
- [CE-RES-008](resources.md#ce-res-008) · Framebuffer mutation leaves attachment storage, owners, and viewports stale · High
- [CE-BLD-006](build.md#ce-bld-006) · Build coverage stops before runtime and CPU–GLSL contracts · Medium

### P2 · Restore supported behavior and critical validation (37)

- [CE-RUN-003](runtime.md#ce-run-003) · Inconsistent hierarchy links skip transforms, overwrite motion history or recurse indefinitely · High
- [CE-RUN-004](runtime.md#ce-run-004) · Backend and scene startup lack a failure-safe unwind path · Medium
- [CE-RUN-005](runtime.md#ce-run-005) · Scene input competes with ImGui and loses press edges · Medium
- [CE-RUN-006](runtime.md#ce-run-006) · OpenGL diagnostics misattribute errors and ignore the break toggle · Medium
- [CE-REN-006](renderer.md#ce-ren-006) · Camera culling drops offscreen shadow casters · Medium
- [CE-REN-007](renderer.md#ce-ren-007) · Shadow-fit bounds are built before scene transforms and stay stale · Medium
- [CE-REN-008](renderer.md#ce-ren-008) · Point-light shadow clip range is unrelated to distance from the emitter · Medium
- [CE-REN-009](renderer.md#ce-ren-009) · Editable light inputs can produce singular or nonfinite shadow matrices · Medium
- [CE-REN-010](renderer.md#ce-ren-010) · Mirrored instances use the wrong front-face convention · Medium
- [CE-REN-011](renderer.md#ce-ren-011) · Culling sphere scaling can underestimate sheared geometry · Medium
- [CE-REN-012](renderer.md#ce-ren-012) · Euclidean distance can sort transparent panels in reverse depth order · Medium
- [CE-REN-013](renderer.md#ce-ren-013) · Transparent composition is post-processed using opaque surface attributes · Medium
- [CE-REN-017](renderer.md#ce-ren-017) · The GPU profiler serializes submission and overwrites nested ranges · Medium
- [CE-SHD-003](shaders.md#ce-shd-003) · Tangent frames are wrong under nonuniform transforms · Medium
- [CE-SHD-004](shaders.md#ce-shd-004) · Velocity interpolates previous projected vertices in the wrong screen space · Medium
- [CE-SHD-005](shaders.md#ce-shd-005) · TAA edge weighting accepts undefined and inverted inputs · Medium
- [CE-SHD-006](shaders.md#ce-shd-006) · TAA accepts history from a different surface · Medium
- [CE-SHD-008](shaders.md#ce-shd-008) · SSR stride and batching skip valid candidates · Medium
- [CE-SHD-009](shaders.md#ce-shd-009) · SSR treats background as geometry and can extrapolate scene color · Medium
- [CE-SHD-010](shaders.md#ce-shd-010) · SSAO noise remaps signed samples and skips half the tile · Medium
- [CE-SHD-011](shaders.md#ce-shd-011) · SSAO reconstructs nonexistent surfaces at boundaries · Medium
- [CE-SHD-012](shaders.md#ce-shd-012) · FXAA mixes end-search coordinates with across-edge sampling · Medium
- [CE-SHD-013](shaders.md#ce-shd-013) · Specular IBL combines LUT coefficients with an inconsistent Fresnel input · Medium
- [CE-SHD-014](shaders.md#ce-shd-014) · Shadow queries use scale-dependent bias and incomplete domain checks · Medium
- [CE-SHD-015](shaders.md#ce-shd-015) · Lighting can output non-finite radiance from ordinary editor inputs · Medium
- [CE-SHD-016](shaders.md#ce-shd-016) · Bloom threshold controls violate the HDR extraction contract · Medium
- [CE-SHD-018](shaders.md#ce-shd-018) · Masked and blended color stages need derivatives after divergent discard · Medium
- [CE-RES-003](resources.md#ce-res-003) · Tightly packed texture rows use an incompatible GL unpack stride · High
- [CE-RES-009](resources.md#ce-res-009) · IBL prefilter requests source mips the skybox never generates · Medium
- [CE-RES-010](resources.md#ce-res-010) · BRDF LUT attaches normalized RG8 behind a float framebuffer specification · Medium
- [CE-RES-012](resources.md#ce-res-012) · Framebuffer helpers silently change bindings or proceed with invalid attachments · Medium
- [CE-RES-013](resources.md#ce-res-013) · The element buffer is uploaded before its owning VAO is available · Medium
- [CE-RES-014](resources.md#ce-res-014) · Shared texture mutation disables normal-map mipmaps and leaks sampler policy across roles · Medium
- [CE-BLD-001](build.md#ce-bld-001) · Bootstrap can continue after dependency installation fails · Medium
- [CE-BLD-002](build.md#ce-bld-002) · Editor builds embed one machine's SDK and compiler paths · Medium
- [CE-BLD-003](build.md#ce-bld-003) · Compile-time TRACE exposes invalid IndexBuffer access · Low
- [CE-BLD-005](build.md#ce-bld-005) · Runtime resources depend on the process working directory · Medium

### P3 · Harden edge cases and measure improvement opportunities (27)

- [CE-RUN-007](runtime.md#ce-run-007) · Frame pacing spends work during inactivity and exposes raw stalls as movement · Low
- [CE-RUN-008](runtime.md#ce-run-008) · Log-level initialization ignores the requested level on the new loggers · Low
- [CE-REN-014](renderer.md#ce-ren-014) · Skybox reprojection lacks rotational motion and uses a different sample position · Medium
- [CE-REN-015](renderer.md#ce-ren-015) · Disabling shadows still computes and renders every active shadow map · Medium
- [CE-REN-016](renderer.md#ce-ren-016) · The editor exposes lights that cannot reach the GPU · Low
- [CE-REN-018](renderer.md#ce-ren-018) · Draw-list assembly and submission pay repeated work that sorting does not remove · Medium
- [CE-REN-019](renderer.md#ce-ren-019) · Render targets and full-frame transfers make each enabled effect costly to stage · Medium
- [CE-REN-020](renderer.md#ce-ren-020) · Performance statistics confuse unavailable timings with zero and misformat draw counts · Low
- [CE-REN-021](renderer.md#ce-ren-021) · Shadow culling can remove every triangle of an open one-sided caster · Medium
- [CE-SHD-017](shaders.md#ce-shd-017) · The same shader contracts are maintained in multiple incompatible forms · Low
- [CE-SHD-020](shaders.md#ce-shd-020) · Fullscreen filters repeat per-pixel samples and calculations · Low
- [CE-SHD-021](shaders.md#ce-shd-021) · Roughness-zero environment prefilter repeats a single lookup · Low
- [CE-RES-011](resources.md#ce-res-011) · Optional stencil and multisample framebuffer paths are incomplete · Medium
- [CE-RES-015](resources.md#ce-res-015) · Material import discards glTF texture coordinates, scale and occlusion metadata · Medium
- [CE-RES-016](resources.md#ce-res-016) · GL handle ownership is wider than the lifetime of its context · Medium
- [CE-RES-017](resources.md#ce-res-017) · Repeated mesh references cause duplicate uploads and retain full CPU vertex payloads · Medium
- [CE-RES-018](resources.md#ce-res-018) · Import path and embedded identifier APIs accept unsafe representations · Medium
- [CE-RES-019](resources.md#ce-res-019) · Environment sampling does not filter across periodic boundaries · Low
- [CE-RES-020](resources.md#ce-res-020) · Buffer update APIs cannot safely reject all bad subranges or null input · Medium
- [CE-RES-021](resources.md#ce-res-021) · Grayscale-alpha image uploads lose alpha and misrepresent grayscale color · Medium
- [CE-BLD-004](build.md#ce-bld-004) · STransform header depends on an unrelated include order · Low
- [CE-BLD-007](build.md#ce-bld-007) · Hardware and platform requirements are implicit · Low
- [CE-BLD-008](build.md#ce-bld-008) · Dependency resolution is only partially reproducible · Low
- [CE-BLD-009](build.md#ce-bld-009) · Runtime logs and mutable ImGui state are tracked · Low
- [CE-DOC-001](documentation.md#ce-doc-001) · Startup success messages are weak shader-validation evidence · Low
- [CE-DOC-002](documentation.md#ce-doc-002) · SSR's documented step cap omits stride changes and partial batches · Low
- [CE-DOC-003](documentation.md#ce-doc-003) · The resize description leaves GL clipping and rejected operations ambiguous · Low

### P4 · Resolve optional API debt as scope warrants (1)

- [CE-RES-022](resources.md#ce-res-022) · Public graphics helpers expose stale contracts outside the main renderer · Low
