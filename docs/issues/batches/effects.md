# Temporal, screen-space and environment effects

[Roadmap](../roadmap.md) · [Issue tracker](../tracker.md) · [Verification](../verification.md) · [Session handoff](../progress.md)

Each batch inherits the common start and finish procedure. Use the linked issue evidence and checks when making implementation decisions. Status belongs in the tracker.

<a id="r16"></a>

## R16 — Temporal snapshots, motion and sky

**Prerequisites** [R08](frame.md#r08), [R10](frame.md#r10)

**Owns** [CE-REN-003](../renderer.md#ce-ren-003), [CE-SHD-004](../shaders.md#ce-shd-004), [CE-SHD-005](../shaders.md#ce-shd-005), [CE-REN-014](../renderer.md#ce-ren-014)

**Change order.** Give frame snapshots the projection sample, validity epoch and last submitted transforms. Interpolate previous homogeneous clip positions and project at the raster sample with safe W. Repair TAA edge numeric domains and decide how sky history is either reprojected or safely rejected.

**Boundaries.** Start at Camera, SRender::updateCameraUniforms/taaPass, gbuffer.vert/frag, taa.frag and the skybox path. R08 owns target correctness, R10 owns resize invalidation. Keep sky and geometry jitter consistent where both contribute. R18 owns visual surfaces that have no matching opaque history data.

**Exit check.** [V15](../verification.md#v15) covers analytic motion, static convergence, W<=0, reset, cut, toggle, resize and rotating-sky fallback. Use valid HDR and depth contracts from R08/R10.

<a id="r17"></a>

## R17 — SSR ray and compositing correctness

**Prerequisites** [R08](frame.md#r08), [R10](frame.md#r10)

**Owns** [CE-SHD-007](../shaders.md#ce-shd-007), [CE-SHD-008](../shaders.md#ce-shd-008), [CE-SHD-009](../shaders.md#ce-shd-009), [CE-DOC-002](../documentation.md#ce-doc-002)

**Change order.** Clip the reflection ray in view/homogeneous space before viewport division. Define finite sample stride, candidate/batch budget and depth slab refinement, then handle absent geometry, zero reflectivity and strength/composition coherently.

**Boundaries.** Start at ssr.frag and SRender::ssrPass/UI sliders. Keep the fixed renderer's full-size SSR stage and trace quality scope. Adopt a physically meaningful maximum range and explicit zero behavior. Keep opaque-to-transparent scheduling policy for R18.

**Exit check.** [V16](../verification.md#v16) requires the eye-crossing analytic ray and bounded step tests at viewport edges, plus valid miss/sky/zero weight and radiance results. Update the technical SSR workload and stride notes.

<a id="r18"></a>

## R18 — Transparent composition and history confidence

**Prerequisites** [R12](surface.md#r12), [R16](effects.md#r16), [R17](effects.md#r17)

**Owns** [CE-REN-012](../renderer.md#ce-ren-012), [CE-REN-013](../renderer.md#ce-ren-013), [CE-SHD-006](../shaders.md#ce-shd-006)

**Change order.** Sort ordinary overlapping transparency by stable view-space depth. Pick a coherent minimal composition rule, for example run opaque-only SSR/AO with transparent color using explicit validity/confidence rather than borrowing opaque surface attributes. Add history rejection where reprojected depth or surface identity disagrees, and present debug overlays after history write.

**Boundaries.** Start at SRender::buildRenderLists/forwardPass/postProcessPass and taa.frag. Preserve depth-tested straight-alpha rendering, HDR output, and the sky policy from R16. Use a compatibility slice first and separate any added depth/motion history target. Order-independent transparency is a future scope decision, not a prerequisite for these fixtures.

**Exit check.** [V15](../verification.md#v15), [V16](../verification.md#v16) and [V17](../verification.md#v17) prove occlusion, sorted overlap, SSR isolation, disocclusion confidence and no debug-overlay feedback.

<a id="r19"></a>

## R19 — SSAO and FXAA sampling

**Prerequisites** [R10](frame.md#r10), [R13](surface.md#r13)

**Owns** [CE-SHD-010](../shaders.md#ce-shd-010), [CE-SHD-011](../shaders.md#ce-shd-011), [CE-SHD-012](../shaders.md#ce-shd-012)

**Change order.** Correct signed SSAO noise and scale it by AO resolution, then reject invalid projections/background and verify blur/upscale boundaries. Treat FXAA as a separate patch within the batch with reference edge orientation, pixel-space step/clamping and zero-range behavior.

**Boundaries.** Start at SRender::ssaoPass/kernel/texture setup, ssao.frag, ssaoblur.frag, deferred/forward AO sampling and fxaa.frag. Preserve half-resolution AO and current display-range FXAA. Remove or implement the inert normal threshold intentionally with a recorded decision.

**Exit check.** [V18](../verification.md#v18) requires full AO-noise tile use, neutral clear pixels, finite boundary sampling, and FXAA axis/aspect and flat-field fixtures.

<a id="r20"></a>

## R20 — Environment bake and split-sum IBL

**Prerequisites** [R07](frame.md#r07), [R12](surface.md#r12)

**Owns** [CE-RES-009](../resources.md#ce-res-009), [CE-RES-010](../resources.md#ce-res-010), [CE-RES-019](../resources.md#ce-res-019), [CE-SHD-013](../shaders.md#ce-shd-013)

**Change order.** Verify the R07 external mip viewport contract first. Construct actual source mip storage and filtering, choose actual LUT format, and set the panorama/cubemap seam policy. Then unify the Fresnel basis used by the LUT and both consumers.

**Boundaries.** Start at EnvironmentMap, Texture HDR/cubemap creation, cubemap/equirectangular stage pair, prefilter.frag/brdf.frag and lighting consumers. Check the environment input levels separately from prefilter destination levels. Include point-shadow seam validation if enabling context-wide seamless cube filtering.

**Exit check.** [V19](../verification.md#v19) compares direction-coded face edges and mips, actual LUT storage, dielectric and metal sweeps, and deferred/forward parity. Keep the roughness-zero shortcut in the separately measured R24 slice.
