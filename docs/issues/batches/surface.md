# Import, materials and shadows

[Roadmap](../roadmap.md) · [Issue tracker](../tracker.md) · [Verification](../verification.md) · [Session handoff](../progress.md)

Each batch inherits the common start and finish procedure. Use the linked issue evidence and checks when making implementation decisions. Status belongs in the tracker.

<a id="r11"></a>

## R11 — Texture identity, storage and sampler policy

**Prerequisites** [R05](foundations.md#r05)

**Owns** [CE-RES-002](../resources.md#ce-res-002), [CE-RES-003](../resources.md#ce-res-003), [CE-RES-004](../resources.md#ce-res-004), [CE-RES-014](../resources.md#ce-res-014), [CE-RES-021](../resources.md#ce-res-021)

**Change order.** Separate material identity, image semantic identity and sampler state. Correct upload pixel store and normalize decoding roles before changing cache keys or enabling mip filtering for normal maps. Route grayscale/color alpha correctly for both file and embedded representations.

**Boundaries.** Start at GraphicsManager::loadTexture/loadMaterial/loadMaterialTextures and Texture format helpers. Scope keys to asset/import identity including embedded index. Sharing requires compatible representation. Keep configurable texture metadata under R12 and GL owner/context lifetime under R25.

**Exit check.** [V12](../verification.md#v12) needs cross-file cache collision, repeated reuse, RGB row, gray/gray-alpha, and color/data comparison. Check sampling, alpha coverage and mip filters independently of importer shader factors.

<a id="r12"></a>

## R12 — Material inputs and coverage parity

**Prerequisites** [R11](surface.md#r11)

**Owns** [CE-RES-015](../resources.md#ce-res-015), [CE-SHD-001](../shaders.md#ce-shd-001), [CE-SHD-002](../shaders.md#ce-shd-002), [CE-SHD-018](../shaders.md#ce-shd-018)

**Change order.** Define what texture UV, sampler, normal scale and occlusion strength support exists and how unsupported metadata is reported. Then make both material shaders agree on glTF factor multiplication and validate the legacy path. Define one MASK/BLEND evaluation shared by color and shadow callers, then move sampling before nonuniform discard or use valid gradients.

**Boundaries.** Start at GraphicsManager::loadMaterialTextures, Material bindings, Mesh::draw, gbuffer.frag, forward.frag, shadowmap.frag and pointshadow.frag. Keep albedo linearization from R11 and preserve the renderer's opaque versus blended routing. Avoid restructuring shader include or UBO infrastructure before interfaces settle.

**Exit check.** [V13](../verification.md#v13) tests documented factor values, alpha ramps, glTF versus legacy default, normal/AO metadata, and stable mip selection. Compare exact geometry and shadow coverage before photo comparisons.

<a id="r13"></a>

## R13 — Facing and tangent frames

**Prerequisites** [R09](frame.md#r09), [R12](surface.md#r12)

**Owns** [CE-REN-010](../renderer.md#ce-ren-010), [CE-SHD-003](../shaders.md#ce-shd-003)

**Change order.** Compute orientation parity for the final effective transform and apply it consistently to front-face culling. Then transform tangent derivatives and normals with their respective linear maps, derive handedness, and define finite fallbacks for degenerate input.

**Boundaries.** Start at SRender::buildRenderLists/drawRenderList, Mesh::draw, gbuffer.vert and forward.vert. Preserve cull-state restoration for skybox and fullscreen work. Tessellated sheets and chosen shadow culling policy belong to R15.

**Exit check.** [V13](../verification.md#v13) exercises mirrored one-/two-sided mesh instances, normal maps under nonuniform/shear transforms, determinant-zero policies and shadow silhouettes. Check the next draw's front-face state as well as the test draw.

<a id="r14"></a>

## R14 — Light admission and projection

**Prerequisites** [R09](frame.md#r09)

**Owns** [CE-REN-007](../renderer.md#ce-ren-007), [CE-REN-008](../renderer.md#ce-ren-008), [CE-REN-009](../renderer.md#ce-ren-009), [CE-REN-016](../renderer.md#ce-ren-016), [CE-SHD-015](../shaders.md#ce-shd-015)

**Change order.** Refresh scene shadow bounds from evaluated geometry. Define point near/far range and common radial depth units. Validate light direction, position, cutoff angles, attenuation and shader normalizations, then make active light admission deterministic and visible in the UI.

**Boundaries.** Start at SRender::calculateSceneBounds/buildLightData/build*Lights, light component storage, UniformStructs, pointshadow and shared lighting math. Keep the present fixed light budget unless the user later authorizes a capacity expansion. Test range/matrix math apart from shadow compare kernel bias.

**Exit check.** [V14](../verification.md#v14) requires initial and edited bounds, point depth range, zero/degenerate domains and admitted slots to agree between UI, CPU and both lighting programs.

<a id="r15"></a>

## R15 — Shadow caster coverage and lookup

**Prerequisites** [R13](surface.md#r13), [R14](surface.md#r14)

**Owns** [CE-REN-006](../renderer.md#ce-ren-006), [CE-REN-021](../renderer.md#ce-ren-021), [CE-SHD-014](../shaders.md#ce-shd-014), [CE-REN-015](../renderer.md#ce-ren-015)

**Change order.** Build caster lists from world instances prior to camera rejection. Apply per-light conservative visibility and explicit closed-solid/sheet culling policy. Define bias, valid comparison domains, and disable expensive shadow work when shadows cannot contribute.

**Boundaries.** Start at SRender::buildRenderLists/shadowPass and shadow draw helpers, opaque/cutout materials, deferred/forward compare helpers and shadow samplers. Keep disabled shadow inputs valid for linked programs. Resolve sampler edge behavior under R20 without changing culling thresholds.

**Exit check.** [V14](../verification.md#v14) requires offscreen caster, rotated sheet, MASK, mirrored, receiver-boundary, disabled and no-light cases. Compare the exact GPU depth caster list and finite shading, then measure any saved work separately.
