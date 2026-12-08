# Renderer and CPU–GPU orchestration

This chapter covers the current `SRender` pass sequence, visibility and shadow selection, target lifetime assumptions, temporal inputs, and diagnostics. “Source-confirmed” identifies a result established from the current code and its API contracts. A proposed fixture or capture describes remaining work. The existing GPU format probe is credited separately. [Pipeline reference](../technical/rendering.md) · [Prior verification](../technical/build-and-verification.md)

<a id="ce-ren-001"></a>

## CE-REN-001 — SSR and TAA quantize scene radiance before tone mapping

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source and isolated GPU format probe

Both effects are on by default. Each draws scene color into an `RGBA8` texture and blits it back to the `RGBA16F` scene target. The unsigned normalized writes saturate channels above 1 before exposure or tone mapping and quantize all channels to eight bits. Even an SSR miss or zero-intensity resolve goes through this conversion. Any path with either effect enabled can suppress default bloom, whose extraction begins at luminance 1. The prior one-pixel draw demonstrated the format conversion from `(0.25, 1.25, 4.0, -0.125)` to `(0.25098, 1, 1, 0)` for `RGBA8`, with preservation in `RGBA16F`. That probe tested storage, and the actual scene radiance remains unmeasured. [Formats and defaults](../../src/Engine/Systems/SRender.cpp#L201) · [SSR blit](../../src/Engine/Systems/SRender.cpp#L1139) · [TAA blit](../../src/Engine/Systems/SRender.cpp#L1069) · [Bloom luminance threshold](../../src/Shaders/bloomextract.frag#L9) · [GPU format probe](../technical/build-and-verification.md#driver-and-shader-data-checks)

**Remediation and acceptance.** Use floating point scene intermediates through pre-tone effects, reserving `RGBA8` for the intended display-range image. Small format change, with bandwidth and memory impact. Four bytes added per pixel per texture across the three affected full-resolution textures adds 42,000,000 nominal bytes at 2500 × 1400 if their lifetimes stay unchanged. Render a stationary emissive fixture with known samples above 1, enable SSR and TAA separately and together, and read the output of each pass and the bloom extraction. Values survive SSR misses and TAA staging within float tolerance. Check memory and copy reduction with [CE-REN-019](#ce-ren-019); complete [CE-REN-002](#ce-ren-002) before judging TAA image output.

<a id="ce-ren-002"></a>

## CE-REN-002 — TAA initialization submits to the previous framebuffer and publishes the clear

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source and isolated Release framebuffer probe

`taaPass` binds current output, then on first/reset frame clears both current and previous. The framebuffer wrapper's `clear` binds the receiver and keeps it bound. This audit's Release wrapper probe confirmed that clearing a second framebuffer changes the draw binding to it after binding the first. The subsequent full-screen draw therefore writes the previous surface, then the code copies the cleared current surface into HDR and swaps the cleared image into history. This can publish a black frame on startup or after pressing Reset History, then contaminate the next resolve. In the ordinary path the second clear does not execute, so this exact target error is specific to seed/reset. [TAA clear, draw and blit](../../src/Engine/Systems/SRender.cpp#L1028) · [Clear side effect](../../src/Engine/Graphics/FrameBuffer.cpp#L366) · [Reset control](../../src/Engine/Systems/SRender.cpp#L1329) · [Initial clear color](../../src/Engine/Util/OpenGLUtil.cpp#L89) · [Release probe](audit-record.md#new-verification)

**Remediation and acceptance.** Small local fix to seed via an explicit current-frame copy or bind the selected draw output after setup. Consider named framebuffer clears separately; existing callers may rely on the binding side effect. Capture startup and manual Reset History, record both color attachment names at draw and blit, and verify the presented image and published history contain the seeded current frame. Run the same probe after resize or TAA re-enable once [CE-REN-003](#ce-ren-003) and [CE-REN-004](#ce-ren-004) are addressed.

<a id="ce-ren-003"></a>

## CE-REN-003 — Camera matrix history and TAA color history lack a common validity policy

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source-confirmed

The constructor seeds previous view and previous projection but leaves `mPreviousViewProjectionMatrix` without a valid initial value in the current GLM configuration. The UBO assembly first reads that member, then stores the matrices for the next frame. `gbuffer.vert` consumes the previous matrix even on startup. TAA's seed path aliases both color samplers to the current scene, but `taa.frag` can still read the second sample at velocity-reprojected UV. A later switch off returns early without invalidating history, while camera history still advances. Re-enabling can pair motion from the immediately previous frame with a color history produced much earlier. Changes in FOV, geometry/shader conventions, or effects that alter current HDR content also have no explicit history invalidation. The Halton sample index advances after the UBO upload, so the panel's “Current Jitter” describes a future sample. [Camera construction](../../src/Engine/Graphics/Camera.cpp#L8) · [First UBO read and future store](../../src/Engine/Systems/SRender.cpp#L487) · [History sampler setup](../../src/Engine/Systems/SRender.cpp#L1035) · [History UV shader](../../src/Shaders/taa.frag#L128) · [Jitter sequence](../../src/Engine/Systems/SRender.cpp#L55) · [TAA controls](../../src/Engine/Systems/SRender.cpp#L1295)

**Remediation and acceptance.** Moderate. Create a render snapshot with finite current and previous matrices, explicit source extent and an epoch or valid bit for history. Seed color without reprojection and publish history only after a valid resolve. Reuse prior color only when its frame/epoch matches the motion snapshot. Apply resets on feature re-enable, camera cuts, structural changes and size changes. Keep ordinary jitter progression coherent without resetting it on every continuous camera move. With a readback of the first UBO and first velocity texture, assert finite transforms and zero motion on new stationary geometry. Toggle off, move the camera, toggle on and compare the seed to current-only rendering. Coordinate with [CE-REN-002](#ce-ren-002), [CE-REN-004](#ce-ren-004) and the shader-side reprojection fixes.

<a id="ce-ren-004"></a>

## CE-REN-004 — Resizing diverges drawable, pass, blit and camera dimensions

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source and API contract

All main targets derive from configured dimensions and the camera uses the precomputed configured aspect. GLFW's resize callback sets the GL viewport only. Each subsequent FBO bind applies its stored viewport, and unbind leaves that viewport active. FXAA presents to framebuffer zero without restoring its physical size. The depth copy instead uses current physical GLFW dimensions for both rectangles while its two attachments remain at their original extent. At a smaller drawable, that copies only a lower-left subregion of HDR depth, leaving remaining depth unchanged before skybox and any transparent draw. With a larger drawable the depth copy can be clipped to the actual attachments, while the presented quad still covers the inherited nominal viewport. Minimization and HiDPI transitions are alternate inputs to the same mismatch. Oversized rectangles alone do not establish a GL blit error. [Fixed framebuffer allocation](../../src/Engine/Systems/SRender.cpp#L186) · [Physical depth-copy rectangle](../../src/Engine/Systems/SRender.cpp#L728) · [Final pass viewport inheritance](../../src/Engine/Systems/SRender.cpp#L1089) · [Camera aspect](../../src/Engine/Graphics/Camera.cpp#L77) · [GLFW callback](../../src/Engine/Util/OpenGLUtil.cpp#L484) · [Viewport contract](../../src/Engine/Graphics/FrameBuffer.cpp#L277) · [OpenGL blit clipping and rectangles](https://registry.khronos.org/OpenGL/specs/gl/glspec46.core.pdf#page=561)

**Remediation and acceptance.** Moderate to large. Track the latest nonzero drawable extent, recreate or consistently resize size-dependent targets and recompute camera aspect, viewport, texel spacing, half-size effects, jitter, and TAA history together. Define any intentional render scale as distinct from physical size. Use actual source/destination attachment extents for an unscaled depth copy. Pass zero-size frames through an explicit minimized policy. Test native, smaller, larger, odd, zero and restored extents, plus a monitor transition with different scaling. Verify full presentation coverage, matching skybox and transparent occlusion, and consistent reprojection after recreation. Shader-side sampling should use the actual selected target dimensions. Coordinate with [CE-REN-003](#ce-ren-003) and [CE-REN-019](#ce-ren-019).

<a id="ce-ren-005"></a>

## CE-REN-005 — HDR reads the wrong bloom ping-pong target

**Classification** Confirmed defect · **Severity** Medium · **Priority** P1 · **Confidence** High · **Status** Open, source and arithmetic check

Bloom starts writing index 1, toggles after each draw, and produces indices `1, 0, 1, 0` for pass counts 1 through 4. Tone mapping chooses `0, 1, 0, 1`. One pass therefore consumes storage unwritten by that frame, two passes consume the first pass, and the default three passes consume the second. This arose when tone mapping duplicated the output-selection logic. The first-iteration texture cleanup also branches on the flag after clearing it, although both cleanup paths unbind the same texture-unit target today. The parity change is traceable to `972a96a`. [Ping-pong loop](../../src/Engine/Systems/SRender.cpp#L952) · [HDR bloom input](../../src/Engine/Systems/SRender.cpp#L1016) · [Bloom history](https://github.com/CameronBryson/CamEngine/commit/972a96a)

**Remediation and acceptance.** Small. Make the blur producer return the last actually written texture and consume that handle only when bloom is enabled. Allow direct extracted color if zero passes becomes valid. Trace attachment names for one, two, and three passes, check the first frame with a one-pass setting, and compare an asymmetric bright impulse to the expected axis sequence. Evaluate visible intensity after [CE-REN-001](#ce-ren-001).

<a id="ce-ren-006"></a>

## CE-REN-006 — Camera culling drops offscreen shadow casters

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed

The only opaque render list is populated after camera frustum testing. Directional, point and spot shadow passes all draw that same list, although the light views and visible receivers can be affected by casters beyond the camera frustum. A shadow may disappear as its caster crosses a camera edge while the receiver remains visible. This is independent of light projection correctness and affects alpha-masked casters as well as opaque meshes. [Camera cull before insertion](../../src/Engine/Systems/SRender.cpp#L529) · [All shadow draws](../../src/Engine/Systems/SRender.cpp#L855)

**Remediation and acceptance.** Moderate. Build a shadow-caster subset from world candidates before camera rejection and selectively filter it per light, conservatively retaining relevant offscreen casters. A simple all-caster first step increases shadow submission and should be measured against light-volume culling. Put a wall or cube just outside the camera frustum with a shadow extending onto a visible plane, orbit across the visibility boundary, and prove that its shadow is stable in the map and final receiver. Test directional, spot and point forms with [CE-REN-007](#ce-ren-007) and [CE-REN-008](#ce-ren-008).

<a id="ce-ren-007"></a>

## CE-REN-007 — Shadow-fit bounds are built before scene transforms and stay stale

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed

`lateInit` scans vertex positions transformed by each mesh instance and the entity's current `modelMatrix`, while the first transform update happens in the main loop. Model components begin with identity world matrices, so the startup bounds omit TestScene translations and rotation. Later transform or membership changes do not refresh the bounds unless an operator uses Recalculate. The ImGui panel edits center, radius and min/max independently, which can produce an inverted or inconsistent AABB. Even an unedited radius can cease to enclose the padded AABB. For a symmetric cube with original corner radius `r`, padding each axis by `0.1r` moves the corner to `(1 + 0.1√3)r` while the code grows radius to `1.1r`. Purely degenerate geometry can also generate radius zero and a degenerate light view. Consequently directional/spot fit and point coverage can miss moving geometry or become invalid. [Game startup and update order](../../src/Engine/Managers/GameManager.cpp#L34) · [Model transform defaults](../../src/Engine/Components.hpp#L73) · [Bounds scan and padding](../../src/Engine/Systems/SRender.cpp#L263) · [Bounds editor](../../src/Engine/Systems/SRender.cpp#L1441)

**Remediation and acceptance.** Moderate. Evaluate hierarchy before building bounds and refresh on relevant transform or membership changes. Cache local mesh AABBs and transform those conservatively if repeated per-vertex scans are costly. Use a coherent derived center/radius and expose validated padding or an explicit override volume. Test startup with a pre-translated scene, then move geometry, add/remove content, and test empty and degenerate scenes. Every fitted volume stays finite and encloses its chosen geometry. Coordinate with [CE-REN-006](#ce-ren-006), [CE-REN-008](#ce-ren-008) and [CE-REN-009](#ce-ren-009).

<a id="ce-ren-008"></a>

## CE-REN-008 — Point-light shadow clip range is unrelated to distance from the emitter

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and geometric counterexample

`farPlane = max(sceneBounds.radius, nearPlane + 1)` derives from a sphere centered on the scene, yet all point cube frusta originate at the light. For a radius-10 sphere, an emitter 5 units from the center can be 15 units from covered geometry. The fixed near value 1 also clips sufficiently close casters when their projected face depth is below 1. The same far value normalizes radial depth for the map and comparison, so extending the map requires keeping producer and both consumers synchronized. This persists with correct scene bounds. [Frame range assignment](../../src/Engine/Systems/SRender.cpp#L53) · [Cubemap projection](../../src/Engine/Systems/SRender.cpp#L391) · [Shadow draw uniforms](../../src/Engine/Systems/SRender.cpp#L889) · [Map producer](../../src/Shaders/pointshadow.frag#L11) · [Shadow sampling uniform](../../src/Engine/Systems/SRender.cpp#L1176)

**Remediation and acceptance.** Moderate. Choose an explicit effect radius or a conservative distance from light to affected receiver/caster bounds. Fit a scene-appropriate positive near distance separately and define out-of-range shadow behavior. Quantify depth precision before arbitrarily increasing range. Verify near and far fixtures with an offset emitter, including geometry along cube edges; compare stored distances and references for all six faces. Fix [CE-REN-007](#ce-ren-007) first when using dynamic bounds.

<a id="ce-ren-009"></a>

## CE-REN-009 — Editable light inputs can produce singular or nonfinite shadow matrices

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and mathematical domain

Directional and spot directions are normalized without a nonzero rule, and UI sliders admit a zero vector. The spot cutoff sliders accept values up to π but the stored quantities are cosines. An outer value above 1 leaves `acos` outside its domain, and 1 yields a zero perspective angle. The allowed value 0 yields a π full FOV. Inner and outer cutoffs may also cross without validation. The spot far clip is derived from corner depths and can be at or behind the clamped near clip when geometry lies behind the light. These inputs can produce nonfinite transforms or unusable shadow maps when editing lights or constructing components. Spot lights have no default active entity, while directional light can be edited today. [Directional inputs](../../src/Engine/Systems/SRender.cpp#L326) · [Spot fit and cutoff](../../src/Engine/Systems/SRender.cpp#L424) · [Editable directions and cutoffs](../../src/Engine/Systems/SRender.cpp#L1340)

**Remediation and acceptance.** Moderate. Define and check the light component domain before creating a matrix. Prefer displaying angles, converting to ordered cosines, and rejecting a full spot FOV outside `(0, π)`. Preserve a valid direction or disable an invalid light explicitly. Require finite extents with `far > near > 0` for a usable perspective map and skip unusable map submissions. Add cases for zero and near-parallel directions, nearly identical/reversed cutoffs, lights pointed away from all geometry, and too-close fit values. Invalid lights never publish NaN/Inf matrices, and valid lights retain expected coverage. See [CE-REN-007](#ce-ren-007) and shader-side light arithmetic.

<a id="ce-ren-010"></a>

## CE-REN-010 — Mirrored instances use the wrong front-face convention

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and glTF specification

The scene sets `GL_CCW` once, maintains it for G-buffer, transparency and shadow draws, and only switches the cull target in the shadow pass. Instances combine entity and imported node transforms, either of which may have a negative determinant. A single-axis reflection reverses winding, causing one-sided geometry to cull intended front triangles and making front-face-dependent shading treat the wrong side as front for double-sided meshes. Shadow front-face culling then selects the opposite set. glTF explicitly allows mirrored transforms and defines observed winding from the determinant of the world transform. [Frame state](../../src/Engine/Systems/SRender.cpp#L63) · [Combined transforms](../../src/Engine/Systems/SRender.cpp#L543) · [Shadow cull mode](../../src/Engine/Systems/SRender.cpp#L613) · [Mesh two-sided handling](../../src/Engine/Graphics/Mesh.cpp#L128) · [Front-facing normal selection](../../src/Shaders/gbuffer.frag#L89) · [glTF instantiation](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#instantiation)

**Remediation and acceptance.** Moderate. Track orientation parity per final transform and set front face for scene draws with scoped or pass-cached restoration. Check where import already reverses indices before making a second correction. Define handling for singular transforms. Render matching positive and negative scale instances of an asymmetric one-sided mesh with color and shadows, then repeat for a two-sided normal-mapped mesh and different negative-scale ancestors. Both show the expected physical side and shadow coverage. Coordinate tangent handedness and importer matrix fixes separately.

<a id="ce-ren-011"></a>

## CE-REN-011 — Culling sphere scaling can underestimate sheared geometry

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and analytic counterexample

`buildRenderLists` enlarges each local sphere by the largest linear column length. For nonorthogonal columns this need not bound arbitrary directions. A linear shear with XY block `[[1, 1], [0, 1]]` returns maximum column length `sqrt(2) ≈ 1.414`, while its largest singular value is `(1 + sqrt(5)) / 2 ≈ 1.618`. Parent nonuniform scale followed by a child's relative rotation can create the same class of shear. A mesh close to a plane can then be falsely rejected. Separately, culling uses an unjittered frustum with no margin for the actual jittered projection, allowing intermittent boundary rejection of very small coverage when TAA is active. [Parent and child composition](../../src/Engine/Systems/STransform.cpp#L26) · [Sphere transform](../../src/Engine/Systems/SRender.cpp#L538) · [Frustum extraction](../../src/Engine/Graphics/Camera.cpp#L94) · [Jittered GPU projection](../../src/Engine/Systems/SRender.cpp#L487)

**Remediation and acceptance.** Small to moderate. Bound arbitrary affine transforms with a conservative matrix norm, transformed local AABB or exact ellipsoid support against each frustum plane. Choose padding for maximum jitter range if culling from an unjittered projection. Avoid loose bounds that erase most culling benefit. Test the analytic shear and rotated child under nonuniform parent scale at all six clip planes. A test set of transformed vertices intersecting the jittered frustum must survive coarse culling. This remains relevant when culling shadow lists under [CE-REN-006](#ce-ren-006).

<a id="ce-ren-012"></a>

## CE-REN-012 — Euclidean distance can sort transparent panels in reverse depth order

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and analytic counterexample

Transparent items sort by distance to bounding-sphere center. Radial distance includes lateral offset and can order nearer visual layers behind farther ones. With a camera facing −Z, a panel at `(4, 0, -4)` has distance `5.66` and depth 4; a panel at `(0, 0, -5)` has distance and depth 5. If both panels extend into overlapping screen area, the sort executes the nearer panel first even though the farther one should precede it throughout their overlap. Blending is order-dependent and depth writes are disabled, so colors differ. A center key of any kind is approximate for intersecting/nonplanar objects and cannot solve arbitrary order dependency. [Order key](../../src/Engine/Systems/SRender.cpp#L568) · [Descending sort](../../src/Engine/Systems/SRender.cpp#L600) · [Blend state](../../src/Engine/Systems/SRender.cpp#L1678)

**Remediation and acceptance.** Small for view-space depth and stable tie-breaking, larger if intersecting translucent geometry needs order-independent transparency or per-triangle sorting. Verify offset, nonintersecting panels with known colors, alphas and a shared pixel, then traverse parallel to the image plane without artificial order flips. Explicitly document remaining center-sort limits. Coordinate with the camera update path and [CE-REN-013](#ce-ren-013).

<a id="ce-ren-013"></a>

## CE-REN-013 — Transparent composition is post-processed using opaque surface attributes

**Classification** Architectural concern with confirmed data mismatch · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed routing, visual impact unmeasured

Forward blending writes color into HDR before SSR and TAA. Those later passes receive normals, depth, velocity and reflectivity from the opaque G-buffer. At a glass-covered pixel they can shade, reject, or reproject the opaque wall or sky behind a transparent object while operating on the blended color. The forward material also multiplies its IBL by a screen AO lookup based on opaque geometry. Moving glass may ghost or carry unrelated AO, and SSR can use color from the transparent composition as a hit. The example scene's displayed models are opaque/masked, so a glass asset fixture is needed to see this path. [Pass order](../../src/Engine/Systems/SRender.cpp#L95) · [Forward HDR state](../../src/Engine/Systems/SRender.cpp#L1654) · [SSR attribute bindings](../../src/Engine/Systems/SRender.cpp#L1113) · [TAA velocity input](../../src/Engine/Systems/SRender.cpp#L1060) · [Transparent AO](../../src/Shaders/forward.frag#L291) · [Default instance setup](../../src/Engine/Scenes/TestScene.cpp#L34)

**Remediation and acceptance.** Moderate to large. Decide whether translucent color needs SSR/SSAO participation. An initial approach is opaque-only SSR/AO, with separate composition and a reactive mask or per-layer motion for TAA. Later compositing may reduce temporal artifacts and changes the expected ordering of lighting and bloom. Use a moving translucent mesh over a stationary textured surface with SSR, SSAO and TAA toggled individually. Check that foreground motion/lighting does not inherit unrelated opaque attributes beyond the declared approximation. See [CE-REN-012](#ce-ren-012) and [CE-REN-014](#ce-ren-014).

<a id="ce-ren-014"></a>

## CE-REN-014 — Skybox reprojection lacks rotational motion and uses a different sample position

**Classification** Confirmed data-contract gap · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, source-confirmed, visual impact unmeasured

The skybox passes an unjittered projection directly to its shader while opaque geometry uses the TAA-shifted projection. Background pixels retain zero motion from G-buffer clear and still enter TAA. After a camera rotation, direction-to-pixel mapping changes and the sky reprojection continues sampling history at the old screen position. On static camera frames, different projection samples between sky and geometry also create a small inconsistency at silhouettes. Actual ghosting depends on the environment and the resolve's neighborhood clamp and adaptive blend. [Camera submission](../../src/Engine/Systems/SRender.cpp#L487) · [G-buffer clear](../../src/Engine/Systems/SRender.cpp#L647) · [Skybox draw matrices](../../src/Engine/Systems/SRender.cpp#L792) · [Skybox vertex projection](../../src/Shaders/skybox.vert#L9) · [TAA UV mapping](../../src/Shaders/taa.frag#L130)

**Remediation and acceptance.** Moderate. Reproject background rays with previous/current rotation and a common projection sample, or exclude depth-clear pixels from temporal history. Translation must not move an infinite environment. Test pure camera rotation at a sharp environment feature, pure translation with the same orientation, and narrow occluders backed by high-contrast sky. Check expected background motion and stable foreground edges. Coordinate with [CE-REN-003](#ce-ren-003) and [CE-REN-013](#ce-ren-013).

<a id="ce-ren-015"></a>

## CE-REN-015 — Disabling shadows still computes and renders every active shadow map

**Classification** Confirmed unnecessary work · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, source-confirmed, timing unmeasured

`mEnableShadows` is controlled by the UI and assigned to lighting shaders, where it bypasses sampling. It has no role in light-space work or rendering gate. Directional/point/spot maps continue rendering for each corresponding nonempty light view, including layered point amplification. The visual toggle works, but it cannot isolate shadow-map generation cost in comparisons. [Frame maps always submitted](../../src/Engine/Systems/SRender.cpp#L77) · [Predicates check only light counts](../../src/Engine/Systems/SRender.cpp#L855) · [Shader uniform assignment](../../src/Engine/Systems/SRender.cpp#L1176) · [Shader visibility branch](../../src/Shaders/deferred.frag#L132) · [Point geometry expansion](../../src/Shaders/pointshadow.geom#L13)

**Remediation and acceptance.** Small for a pass-level gate, moderate if matrices and attachments are lazily managed. Preserve valid sampler configuration for linked shader requirements and refresh maps before lighting on the re-enabled frame. Compare GL draws and markers with shadows toggled and verify no shadow raster draws when disabled. Confirm no stale map after re-enable. Keep shadow performance comparisons tied to [CE-REN-017](#ce-ren-017).

<a id="ce-ren-016"></a>

## CE-REN-016 — The editor exposes lights that cannot reach the GPU

**Classification** Architectural concern · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, source-confirmed

A one-light-per-type budget suits the current sample. The registry and editor allow arbitrarily many components, yet each builder breaks at one and shadow resources contain one map per type. The UI enumerates every component without indicating which one participates. Adding or removing lights can change which slot gets populated through registry iteration, leaving edits to inactive lights with no visual response. The budget appears independently in CPU layout, shader arrays and framebuffer selection, so expanding just one layer would break the data contract. [CPU budgets](../../src/Engine/Graphics/UniformStructs.hpp#L6) · [Light selection](../../src/Engine/Systems/SRender.cpp#L326) · [Editor lists](../../src/Engine/Systems/SRender.cpp#L1344) · [Deferred layout](../../src/Shaders/deferred.frag#L25)

**Remediation and acceptance.** Small to indicate admitted light slots and either enforce one per type or accept a deterministic explicit selection. A larger light budget requires coordinated shader block reflection and shadow resource changes. Build two visibly different lights of one type, edit and remove either, and verify the UI exposes the chosen light and the chosen policy produces a predictable result after registry changes. This is a separate scope decision from shadow coverage under [CE-REN-006](#ce-ren-006).

<a id="ce-ren-017"></a>

## CE-REN-017 — The GPU profiler serializes submission and overwrites nested ranges

**Classification** Confirmed diagnostic and performance defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and API contract, timing unmeasured

Ending a scope immediately reads both timestamp query results with `GL_QUERY_RESULT`, which can force the CPU to wait for submitted GPU work. Debug frame start deletes all timestamp pairs and clears histories every iteration. Debug frame end unconditionally calls `glFinish`, even when the profiler is switched off. Also the outer `render` and inner `shadowPass` scopes use the same map key, so their shared start query is rewritten and only the inner end records a sample. That presents the inner range as the outer range, changing the program schedule and undermining comparison of overlapping work. [Query creation, reads and reset](../../src/Engine/Util/OpenGLUtil.cpp#L109) · [Frame hooks](../../src/Engine/Util/OpenGLUtil.cpp#L274) · [Outer scope](../../src/Engine/Systems/SRender.cpp#L77) · [Nested scope](../../src/Engine/Systems/SRender.cpp#L613) · [Khronos query availability and waiting](https://wikis.khronos.org/opengl/Query_Object)

**Remediation and acceptance.** Moderate. Use unique range IDs and a bounded preallocated timestamp ring, read older results only when available, keep a meaningful history, and avoid a debug frame-wide finish except for an explicit synchronization mode. Use an independent GPU tool to compare scope boundaries and counts, then assert profiler-off issues no query and does not force a frame-wide wait. Tests should differentiate disabled and pending from zero duration in [CE-REN-020](#ce-ren-020).

<a id="ce-ren-018"></a>

## CE-REN-018 — Draw-list assembly and submission pay repeated work that sorting does not remove

**Classification** Performance opportunity · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, source-confirmed work, speedup unmeasured

`auto meshes = model->getMeshes()` copies the mesh-instance vector and reference-owning pointers once per matching entity per frame. Each culling test recomputes the unjittered VP and six normalized planes. Opaque items also evaluate distance even though their sort key is the material. Both sort operands acquire shared material owners through by-value getters. The “minimize state changes” sort still binds each draw's full program and material/texture state. `drawRenderList` and `Mesh::draw` directly query uniform names such as `previousModel` and `useCutout` on every draw, alongside the shader wrapper's own location cache. Effects such as SSAO upload their invariant kernel elements individually each enabled frame. These operations are visible directly. Their cost in the demo remains unknown. [Mesh list return type](../../src/Engine/Graphics/Model.cpp#L53) · [Render-list loops and sorting](../../src/Engine/Systems/SRender.cpp#L529) · [Repeated plane extraction](../../src/Engine/Graphics/Camera.cpp#L157) · [Submission lookup](../../src/Engine/Systems/SRender.cpp#L1211) · [Mesh draw and material binding](../../src/Engine/Graphics/Mesh.cpp#L128) · [SSAO kernel upload](../../src/Engine/Systems/SRender.cpp#L668)

**Remediation and acceptance.** Small local improvements include reference iteration, shared frustum planes, and only computing view depth for transparent draws. Measure each before changing submission architecture. Reuse cached program capabilities after every link, hoist stable kernel uploads, and use material cache or buckets with explicit invalidation after reload where justified. Record candidate count, draw count, uniform queries, texture binds and CPU submission when increasing instance count. Compare pixels and culling lists before and after. Prefer measuring after [CE-REN-017](#ce-ren-017) and preserve [CE-REN-011](#ce-ren-011).

<a id="ce-ren-019"></a>

## CE-REN-019 — Render targets and full-frame transfers make each enabled effect costly to stage

**Classification** Performance opportunity · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, format accounting only

At 2500 × 1400, nominal scene targets account for 246,388,608 bytes, about 235 MiB, using per-format sizes and the configured two 2D and six cube shadow faces. This excludes driver layout overhead, the window drawable, meshes, IBL and material textures. SSR, TAA and bloom allocate at startup even if disabled; SSAO and bilateral blur carry four RGBA8 channels while output/consumers read only red. SSR and TAA each perform a full-size draw and copy back to HDR. A final HDR-to-LDR draw and full-screen presentation are both required currently even with FXAA disabled. Several full-target blits/clears and duplicate bind-and-clear calls reflect implicit target routing instead of dependency or lifetime reuse. This is workload and allocation accounting, with no measured frame-time or residency impact. [Target allocation](../../src/Engine/Systems/SRender.cpp#L147) · [AO output](../../src/Shaders/ssao.frag#L83) · [AO consumer](../../src/Shaders/deferred.frag#L249) · [SSR round trip](../../src/Engine/Systems/SRender.cpp#L1139) · [TAA round trip](../../src/Engine/Systems/SRender.cpp#L1069) · [FXAA copy branch](../../src/Shaders/fxaa.frag#L22)

**Remediation and acceptance.** Moderate to large. First name the current HDR input/output and pass results explicitly so passes can chain textures without writing and reading the same attachment or copying back. Evaluate single-channel AO, lazy optional allocations and safe transient reuse. Consider direct presentation when FXAA is off. Any shared depth attachment must avoid sampling it while bound for writing in a pass that reads G-buffer depth. Capture texture formats, peak allocation/residency if available, clears/blits and timings before and after, across feature toggles. Preserve image tolerance, resize behavior and history resets. Resolve [CE-REN-001](#ce-ren-001), [CE-REN-004](#ce-ren-004) and [CE-REN-017](#ce-ren-017) before judging trade-offs.

<a id="ce-ren-020"></a>

## CE-REN-020 — Performance statistics confuse unavailable timings with zero and misformat draw counts

**Classification** Confirmed diagnostic defect and C++ format mismatch · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, source-confirmed

The visible count is a `size_t` expression passed as `%d` through a variadic formatting API; this is a format type mismatch on x64 and can truncate values on the tested calling convention. Total meshes is narrowed to `int`. In the performance table, `Light Data` requests a missing timer, Release builds return zero-duration placeholders even though their profiling flag starts true, and opaque/transparent object counts use the `Time (ms)` formatter. Skipped work is also wrapped in outer ranges and may read as a real measured pass. These issues affect interpretation independently of how timestamps are collected. [Count formatting and table](../../src/Engine/Systems/SRender.cpp#L1468) · [Count rows](../../src/Engine/Systems/SRender.cpp#L1534) · [Profiler flag and lookup](../../src/Engine/Util/OpenGLUtil.cpp#L15) · [Zero fallback](../../src/Engine/Util/OpenGLUtil.cpp#L195) · [Compile-time scope macros](../../src/Engine/Util/OpenGLUtil.hpp#L116)

**Remediation and acceptance.** Small. Use type-matched count formatters and a count section, put the capability/availability state next to timings, remove or instrument nonexistent rows, and distinguish skipped/pending from measured samples. Test Debug and Release, disabled/shadowless and empty scenes, and large synthetic item counts. Verified units and availability should be obvious without reading internal query state. Coordinate with [CE-REN-017](#ce-ren-017).

<a id="ce-ren-021"></a>

## CE-REN-021 — Shadow culling can remove every triangle of an open one-sided caster

**Classification** Confirmed defect · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, source and geometric reasoning

The renderer switches all shadow draws to `GL_FRONT` culling. A mesh disables culling only for a double-sided material. A one-sided plane whose front faces the light has no back surface to substitute, so all triangles in that view can be culled from the shadow map even when the plane appears and occludes correctly in the color pass. Front-face culling reduces common closed-mesh self-shadowing, but the pass applies its closed-mesh assumption to all one-sided opaque and cutout submissions. [Global shadow mode](../../src/Engine/Systems/SRender.cpp#L613) · [Per-material culling override](../../src/Engine/Graphics/Mesh.cpp#L128) · [Color pass state](../../src/Engine/Systems/SRender.cpp#L63)

**Remediation and acceptance.** Small to moderate. Separate culling policy from color material sidedness. Use conventional back-face culling and tuned depth/normal bias by default, or select front-face culling for known closed solids only. Balance missing thin casters against self-shadow artifacts on closed meshes. Compare a single front-facing card with a closed box under directional, spot and point lights, and test masked cards and mirrored instances after [CE-REN-010](#ce-ren-010). Front-facing opaque cards intended to cast have matching coverage; closed solids meet a documented bias tolerance.

## Verification boundaries

The independent audit replayed bloom parity for counts 1–4, evaluated the shear bound and asymmetric transparency sort examples, and recomputed target byte counts. The existing technical investigation provided the one-pixel GPU format probe. This audit also verified the actual Release framebuffer clear binding through the shared harness. Depth rects, first-frame and cut temporal images, light fixtures, blended output, and pass timing are open verification cases. [Verification record](audit-record.md#new-verification)
