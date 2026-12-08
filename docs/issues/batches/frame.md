# Framebuffer, radiance and frame state

[Roadmap](../roadmap.md) · [Issue tracker](../tracker.md) · [Verification](../verification.md) · [Session handoff](../progress.md)

Each batch inherits the common start and finish procedure. Use the linked issue evidence and checks when making implementation decisions. Status belongs in the tracker.

<a id="r07"></a>

## R07 — Framebuffer ownership and state

**Prerequisites** [R05](foundations.md#r05), [R06](foundations.md#r06)

**Owns** [CE-RES-012](../resources.md#ce-res-012), [CE-RES-008](../resources.md#ce-res-008)

**Change order.** Specify separate owned-storage size and external attachment viewport semantics. Start with explicit binding guarantees and pointed tests for status/clear/read/draw transitions. Recreate owned targets atomically and update callers, particularly EnvironmentMap prefilter face/mip attachment order.

**Boundaries.** Start at FrameBuffer::bind/clear/resize/isComplete/addAttachment/removeAttachment/setSamples, Texture ownership and EnvironmentMap::generatePrefilterMap. Preserve supported single-sample and cubemap depth paths. Do not infer that allowance for further samples implies full MSAA sampling support. R25 makes the optional format decision.

**Exit check.** [V08](../verification.md#v08) requires exact read/draw state, storage and accessor identity, and viewport per external mip, including failed or repeated recreation. A startup face readback should confirm mips receive the intended viewport, independent of R20 quality corrections.

<a id="r08"></a>

## R08 — HDR, temporal reset and bloom routing

**Prerequisites** [R07](frame.md#r07)

**Owns** [CE-REN-001](../renderer.md#ce-ren-001), [CE-REN-002](../renderer.md#ce-ren-002), [CE-REN-005](../renderer.md#ce-ren-005), [CE-SHD-016](../shaders.md#ce-shd-016)

**Change order.** Promote both SSR scratch and TAA history outputs where the scene is still linear HDR. Correct first/reset draw destination and source independently from temporal math. Expose the returned last bloom output and define an explicit zero-width or positive-width knee, with threshold in linear HDR units.

**Boundaries.** Start at SRender::initFramebuffers, ssrPass, taaPass, bloomPass and hdrPass plus bloomextract.frag. Keep the existing post order and display encoding for this batch. Keep current, prior and scratch targets nonaliasing. Record the nominal allocation delta and capture it. Optimize transfers later.

**Exit check.** [V09](../verification.md#v09) covers both effects independently, both together, negative/above-one behavior at the format boundary, first/reset routing, and 1/2/3-pass bloom. Inspect attachments before judging tonemapped images.

<a id="r09"></a>

## R09 — Camera and scene transforms

**Prerequisites** [R05](foundations.md#r05)

**Owns** [CE-RUN-001](../runtime.md#ce-run-001), [CE-RUN-003](../runtime.md#ce-run-003), [CE-RES-001](../resources.md#ce-res-001), [CE-REN-011](../renderer.md#ce-ren-011)

**Change order.** Fix independent matrix conversion first using a reference transform. Give scene/world hierarchy a validated mutation and traversal path, then derive an immutable per-frame camera pose before culling and camera UBO. Replace underestimated affine sphere/culling bounds using a conservative rule for sheared or jittered cases.

**Boundaries.** Start at GraphicsManager::aiMatrixToGlm/processNode, CTransform, STransform, Camera and TestScene settings/UI paths. Preserve model names, public controls, transform TRS ordering and first/subsequent world snapshots. State the semantics of reparent and transform discontinuity. R14 owns scene shadow-bound updates. R16 owns full camera and color history validity.

**Exit check.** [V10](../verification.md#v10) requires independent reference transforms, valid hierarchy history, stable stale-handle/cycle handling and no false negative in the shear/jitter edge cases. Drive a real camera move with the UI panel open and closed.

<a id="r10"></a>

## R10 — Drawable resize and frame scheduling

**Prerequisites** [R07](frame.md#r07), [R09](frame.md#r09)

**Owns** [CE-REN-004](../renderer.md#ce-ren-004), [CE-RUN-007](../runtime.md#ce-run-007), [CE-DOC-003](../documentation.md#ce-doc-003)

**Change order.** Select framebuffer pixel dimensions at a safe frame boundary. Update owned targets, viewport, camera aspect and inverse, post-process scales, depth blit coordinates and TAA reset as one operation. Define zero-size and resize failure behavior before changing loop pacing, then clamp or reset movement times after long stalls.

**Boundaries.** Start at the GLFW framebuffer callback, settings, GameManager loop, SRender::lightingPass/fxaaPass and Camera projection. Be explicit about window points versus drawable pixels. Keep a usable last complete frame or skip submission while no drawable exists. Do not conflate an out-of-bounds blit region with an incomplete FBO.

**Exit check.** [V11](../verification.md#v11) tests odd/even sizes, smaller/larger, high DPI, minimize/resume and mock stalls. Confirm viewport and blit rectangles with a state capture. Update technical resize notes.
