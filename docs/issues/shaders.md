# Shader and material correctness

[Issue index](README.md) · [Rendering background](../technical/rendering.md) · [Shader inventory](../technical/shaders.md)

The audit follows all 35 registered stages through producer and consumer contracts. Entries marked source-confirmed establish a calculation, input-domain failure, or mismatch from the current implementation. The numerical cases are small CPU evaluations of the cited equations. A prior driver check linked all 18 programs, and rendered images and timing remain separate evidence. [Program inventory](../technical/shaders.md#program-inventory) · [Driver check](../technical/build-and-verification.md#driver-and-shader-data-checks)

<a id="ce-shd-001"></a>

## CE-SHD-001 — Textured materials lose imported PBR factors

**Classification** Confirmed defect, glTF material evaluation · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source and asset confirmed.

Assimp import populates base-color, metallic and roughness factors. G-buffer and forward fragment programs select either a map or its factor. Packed maps use G/B as roughness/metallic, and separate maps use R. In both paths the sample replaces the scalar and the albedo map replaces the RGB factor. Core glTF combines each texture with its corresponding factor. The first active Sponza mask material declares a base RGB factor of approximately 0.588 and a base-color texture, so current RGB differs for every nonzero texel in this material. The loaded but uninstanced Glass material declares a roughness texture and factor 0. Its intended roughness remains 0 before any engine floor. [Importer](../../src/Engine/Managers/GraphicsManager.cpp#L442-L477) · [G-buffer](../../src/Shaders/gbuffer.frag#L84-L110) · [Forward](../../src/Shaders/forward.frag#L260-L292) · [Sponza material](../../assets/Sponza/Sponza.gltf#L6936-L6954) · [Glass material](../../assets/scene.gltf#L179-L196) · [glTF material contract](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#metallic-roughness-material)

**Verification and acceptance.** Render a fixture with a constant linear base sample 0.5 and factor 0.4, and packed roughness 0.75 and metallic 0.5 with respective factors 0.4 and 0.2. Expect base 0.2, roughness 0.3 and metallic 0.1 in both paths. Include a factor of 0, no texture, and the legacy non-glTF fallback. Track [alpha coverage](#ce-shd-002) separately. **Direction and risk.** Moderate effort. Define texture-times-factor semantics and defaults by imported material model before updating both shaders. Preserve a documented floor for lighting calculations if required, and validate that legacy mesh appearance changes only where intended. Texture color-space fixes are a prerequisite for meaningful sampled-color readback.

<a id="ce-shd-002"></a>

## CE-SHD-002 — Alpha coverage disagrees between color and shadow stages

**Classification** Confirmed defect, material coverage · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source-confirmed.

The importer mirrors scalar opacity into albedo alpha, or derives opacity from that alpha, so both frequently hold the same value. G-buffer masks multiply both copies when no albedo map is present, making scalar 0.6 become 0.36 against a cutoff of 0.5. The two shadow shaders instead compare only base-color texture alpha when a mask has a base map. An albedo texel of 0.8 with scalar opacity 0.5 yields 0.4 in the G-buffer and 0.8 in shadows, so a discarded surface can cast shadows. Scalar-only and separate-opacity-only masks never enable the shadow cutout test. Forward selects separate opacity in preference to albedo alpha, and discards blended fragments below 0.01 independently of the glTF blend contract. Imported glTF receives core base-color alpha handling and the separate opacity slot currently has a public setter without an importer call. [Importer](../../src/Engine/Managers/GraphicsManager.cpp#L479-L495) · [Opacity setter](../../src/Engine/Graphics/Material.hpp#L74) · [G-buffer mask](../../src/Shaders/gbuffer.frag#L67-L82) · [Forward mask/blend](../../src/Shaders/forward.frag#L260-L276) · [Mesh shadow uniforms](../../src/Engine/Graphics/Mesh.cpp#L135-L165) · [2D shadow](../../src/Shaders/shadowmap.frag#L5-L12) · [Cube shadow](../../src/Shaders/pointshadow.frag#L8-L19) · [glTF alpha coverage](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#alpha-coverage)

**Verification and acceptance.** Use fixture masks containing a base-alpha ramp, scalar-only alpha, and an independent opacity channel. Compare G-buffer coverage and directional, spot and point shadow silhouettes at the same cutoff. Check equality at cutoff, glTF `OPAQUE` ignoring alpha, and a blend fixture below 0.01 if preserving very faint coverage is desired. **Direction and risk.** Moderate effort across material representation, shadow binding and shader helpers. Keep scalar opacity singular for glTF, define legacy separate-channel composition explicitly, and use shared evaluation or conformance fixtures. Changes legitimately alter foliage silhouettes and shadow occupancy.

<a id="ce-shd-003"></a>

## CE-SHD-003 — Tangent frames are wrong under nonuniform transforms

**Classification** Confirmed geometric error plus degenerate-input vulnerability, mesh and material normals · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and algebra confirmed.

Both mesh vertex programs transform `N`, `T` and original bitangent by the inverse transpose of the model's linear part. The normal is a covector under this convention. Tangent directions are derivatives of position and transform by the forward linear map. With model scale `diag(2,1,1)` and object tangent `(1,1,0)`, the correct direction before normalization is `(2,1,0)`; the implemented direction is `(0.5,1,0)`. For object normal `(0,0,1)`, orthogonalization does not change either result, so the discrepancy survives into normal sampling. Determinant failure at zero scale can invalidate the inverse. Missing vertex normals default to zero, and nonzero tangents collinear with the normal bypass the pre-orthogonalization magnitude check. Both cases make subsequent normalization unreliable. [G-buffer vertex frame](../../src/Shaders/gbuffer.vert#L31-L45) · [Forward vertex frame](../../src/Shaders/forward.vert#L31-L45) · [Mesh attribute import](../../src/Engine/Managers/GraphicsManager.cpp#L330-L356) · [GLSL inverse and normalize contract](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#matrix-functions)

**Verification and acceptance.** Probe asymmetric normal maps with uniform, nonuniform and mirrored scales plus a hierarchy that introduces shear. Compare transformed tangent directions to an analytic derivative and check a finite normalized fallback for missing/degenerate input. Test front and back faces with consistent cull and parity handling. **Direction and risk.** Moderate effort. Precompute a normal matrix per draw, transform tangent derivatives by the linear model matrix, check the reorthogonalized length, and derive handedness with model parity. Coordinate with mirrored-frontface handling in the render path. Changing interpolation and fallback can alter normal-map appearance even when an import already generated tangents.

<a id="ce-shd-004"></a>

## CE-SHD-004 — Velocity interpolates previous projected vertices in the wrong screen space

**Classification** Confirmed mathematical defect, G-buffer motion and TAA · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and numerical evaluation confirmed.

`gbuffer.vert` divides each previous vertex by its previous clip W and emits it `noperspective`; the rasterizer uses current screen barycentrics. Previous viewport position of the same surface point is instead the homogeneous previous position for that point projected after interpolation. For a current screen midpoint whose two endpoint current W values are equal, previous clip X/W pairs `0/1` and `2/2` produce an interpolated previous X of 0.5 in the current shader, while the surface point projects to `(0+2)/(1+2) = 2/3`. General perspective motion, rotation and clipping can expose differences. No guard exists for previous W at or behind the eye. Correct camera history is necessary for recovering correct motion and does not repair this interpolation. Forward declares the same data but its fragment stage never consumes it. [G-buffer vertex motion](../../src/Shaders/gbuffer.vert#L25-L53) · [G-buffer velocity packing](../../src/Shaders/gbuffer.frag#L119-L120) · [TAA reprojection](../../src/Shaders/taa.frag#L130-L145) · [GLSL interpolation qualifiers](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#interpolation-qualifiers)

**Verification and acceptance.** Compare captured velocity on a large slanted triangle with a CPU projective reference under camera dolly, object rotation and a near-plane crossing. History for previous W <= 0 or outside the previous frustum has an explicit invalid state. **Direction and risk.** Moderate effort. Interpolate previous homogeneous position with a perspective-correct fragment varying and divide afterward, or use a valid equivalent with current W compensation. Recover current UV from the raster sample. Coordinate with frame history setup and [history-surface validation](#ce-shd-006).

<a id="ce-shd-005"></a>

## CE-SHD-005 — TAA edge weighting accepts undefined and inverted inputs

**Classification** Confirmed GLSL domain and control-contract defects, TAA · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and specification confirmed.

Local variance squares luma deviations with `pow(sample - mean, 2)`; any finite nonflat window necessarily contains a negative deviation, which GLSL leaves outside the defined domain of `pow`. The edge threshold slider also permits zero, making `smoothstep(0, 0, strength)` undefined. `minBlend` independently permits values above the base history weight, so strong edges can increase inferred history weight even though the UI labels this a minimum and the shader comments describe reduced history. [Variance calculation](../../src/Shaders/taa.frag#L90-L113) · [Adaptive blend](../../src/Shaders/taa.frag#L116-L125) · [UI ranges](../../src/Engine/Systems/SRender.cpp#L1299-L1304) · [GLSL exponential functions](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#exponential-functions) · [GLSL common functions](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#common-functions)

**Verification and acceptance.** Test nonuniform and constant 3×3 luma windows, an edge threshold of zero, and base weight below/equal/above the configured edge weight. Require finite outputs and monotonic non-increasing history weight over increasing edge strength. **Direction and risk.** Small shader/control change. Multiply the deviation by itself, define a hard threshold or positive epsilon at zero, and cap the edge history weight at the base. The current driver's optimization or NaN behavior has not been measured. Coordinate with [history validation](#ce-shd-006).

<a id="ce-shd-006"></a>

## CE-SHD-006 — TAA accepts history from a different surface

**Classification** Confirmed missing validation, temporal quality · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed, artifact magnitude unmeasured.

The resolve reads only current scene color, color history and G-buffer velocity. It checks the previous UV against the frame and clamps history to an expanded current RGB range. A newly visible surface reprojecting to a different previous depth or object inside those UV bounds can still inherit its color. Neighborhood extrema admit stale color near high-contrast boundaries where both colors already occur. Additionally, the optional edge overlay is written into the same color result used for next-frame history and later post-processing, so toggling the diagnostic can change subsequent normal output. This is separate from the renderer's first/reset destination, format and valid-history lifetime bugs. [Shader inputs](../../src/Shaders/taa.frag#L4-L12) · [History acceptance and overlay](../../src/Shaders/taa.frag#L130-L168) · [Resolve and swap](../../src/Engine/Systems/SRender.cpp#L1035-L1083)

**Verification and acceptance.** Capture a moving foreground revealing a patterned wall, sky rotation and several frames across toggling edge visualization. Require disoccluded samples to use current data and the visualization to leave history and bloom unchanged. **Direction and risk.** Medium-to-large effort. Add prior-depth reprojection validation and a per-surface validity/motion policy, or use a confidence mask where motion lacks valid history. Use a display-only overlay. Depth-history memory and thresholds can cause legitimate history rejection at slopes, edges and jitter changes. Address [velocity correctness](#ce-shd-004) and renderer history contracts first.

<a id="ce-shd-007"></a>

## CE-SHD-007 — SSR traces the wrong projected ray when an endpoint crosses the eye

**Classification** Confirmed mathematical defect, SSR projection · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source and numerical evaluation confirmed.

The shader projects an endpoint at `origin + reflectionDirection * uReflectionFalloffDistance` and unconditionally divides by its W. It normalizes the endpoint difference, then starts a new unit-length UV/depth-box traversal. This mixes two domains. For 90° symmetric projection, origin `(0,0,-2)`, and reflection direction `(0.6,0,0.8)`, X in NDC is +0.5 at travel distance 1, diverges at distance 2.5 as W reaches zero, and evaluates to −1 at endpoint distance 10. The implementation therefore traces left even though visible points lie right of the origin. A zero user distance also normalizes a zero difference, and positive distances on the valid side can produce the same normalized direction and nominal traversal limit regardless of their magnitude. The UI label promises falloff, but the final blend has no hit-distance attenuation. [Projection and box clipping](../../src/Shaders/ssr.frag#L129-L169) · [Hit blend](../../src/Shaders/ssr.frag#L171-L175) · [Default and range](../../src/Engine/Systems/SRender.hpp#L173-L180) · [SSR UI](../../src/Engine/Systems/SRender.cpp#L1262-L1271)

**Verification and acceptance.** Reproduce the numerical ray and capture a reflecting surface whose ray points toward the near plane. Only traverse against the unclipped visible ray direction and within its maximum physical distance. Zero distance must copy scene color exactly. Check frustum exits, projection with jitter, and directions with negligible screen motion. **Direction and risk.** Moderate effort. Clip the view-space or homogeneous ray against the near plane and maximum distance before division, preserve finite projected endpoints, and add attenuation only if that control promises it. The trace should then report deliberately missed off-screen geometry. Related batching issues are in [CE-SHD-008](#ce-shd-008).

<a id="ce-shd-008"></a>

## CE-SHD-008 — SSR stride and batching skip valid candidates

**Classification** Confirmed tracing error, SSR intersection · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and numerical evaluation confirmed.

The march divides the full segment by the capped sample count. A 20-pixel segment with five requested steps therefore uses four-pixel spacing over the full extent. Each iteration still fetches four positions, including invalid final-group positions. With the default one-stride origin offset this example attempts distances 4, 8, 12, 16, 20, 24, 28, 32 even though the segment ended at 20. It also abandons the entire group if position 3 is off screen, discarding valid earlier pixels. A hit is any point within an axial depth slab. There is no interval-crossing check, so even a covered blocker can be skipped if the ray jumps across that slab. [SSR sample spacing and groups](../../src/Shaders/ssr.frag#L53-L108)

**Verification and acceptance.** Check counts 1, 5, 95 and 96 at viewport edges, a one-pixel blocker, and a monotonic projected near-depth sweep. Require every fetched candidate to be within the intended interval and budget, the last partial group to be visited, and crossing/refinement behavior to be deterministic. **Direction and risk.** Moderate effort. Define pixel stride independently of budget, bound each actual candidate, and compare reconstructed depth over a per-step ray interval. A deliberately coarser trace needs separate quality settings and hit refinement. Solve [projection clipping](#ce-shd-007) first so the step tests use a valid segment.

<a id="ce-shd-009"></a>

## CE-SHD-009 — SSR treats background as geometry and can extrapolate scene color

**Classification** Confirmed data-domain defects, SSR eligibility and compositing · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and numerical evaluation confirmed.

The CPU's default minimum reflectivity is zero; the shader's strict less-than eligibility test admits zero reflectivity. Its G-buffer has no geometry on sky pixels, yet SSR reconstructs a background point from depth 1 and normal from the clear value. The march's hit predicate likewise treats clear-depth samples as scene surfaces. A zero-reflectivity pixel should copy the input, and empty depth should not be interpreted as geometry in either predicate. For a hit, the interpolation factor is `reflectivity * intensity`. Reflectivity can approach 1 while intensity defaults to 1.2 and is adjustable up to 5, so `mix` can extrapolate into negative radiance or overbright values. An interpolation weight of 1.5 between channel 1 and channel 0 returns −0.5, which downstream tone mapping was designed to receive as nonnegative radiance. [CPU default and range](../../src/Engine/Systems/SRender.hpp#L173-L180) · [G-buffer clear](../../src/Engine/Systems/SRender.cpp#L647-L658) · [Depth hit predicate](../../src/Shaders/ssr.frag#L44-L50) · [SSR eligibility and blend](../../src/Shaders/ssr.frag#L111-L175) · [GLSL `mix` contract](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#common-functions)

**Verification and acceptance.** Use a sky-only fixture and an exactly zero-reflectivity surface with minimum zero. Both should bypass tracing and produce the exact input. Positive reflectivity crossing sky should miss. A bright-to-black reflection with strength above 1 must still have intentional finite, nonnegative output. **Direction and risk.** Small-to-medium effort. Validate source and target depth and separate confidence blending from optional gain. Preserve environment lighting on a miss. This eliminates provable unnecessary work; actual pass-duration benefit remains unmeasured. Address HDR intermediate clipping before measuring radiance impact.

<a id="ce-shd-010"></a>

## CE-SHD-010 — SSAO noise remaps signed samples and skips half the tile

**Classification** Confirmed encoding and sampling defects, SSAO · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and numerical evaluation confirmed.

The C++ generator draws XY in `[-1,1]`, then transforms each with `2*x-1`, producing `[-3,1]`; Z remains 0. The `RGB16F` texture preserves the signed values. SSAO transforms every component again with `2*texel-1`, so XY becomes `[-7,1]` and Z becomes −1. Normalization preserves that bias and out-of-plane component. With nearest repeated sampling, the shader's noise scale uses the full-resolution render extent while the shader actually runs at half width/height. For exact 2:1 extents, adjacent AO pixels advance two of the four noise texels along each axis, so the nominal 4×4 tile repeats after two AO pixels and skips a parity class in each dimension. A near-parallel random vector and surface normal can also leave a degenerate projected tangent. [Noise generation and filtering](../../src/Engine/Systems/SRender.cpp#L1587-L1621) · [Full-size uniform](../../src/Engine/Systems/SRender.cpp#L675-L679) · [Half-size allocation](../../src/Engine/Systems/SRender.cpp#L227-L237) · [Noise decode and TBN](../../src/Shaders/ssao.frag#L48-L56)

**Verification and acceptance.** Raw noise readback should demonstrate centered signed XY and zero Z, all 16 cell indices across a 4×4 AO-pixel footprint, and a stable finite TBN when the projected noise vector is tiny. Compare occlusion under a 90° camera rotation on symmetric geometry. **Direction and risk.** Small effort. Generate normalized planar directions, decode once, and derive the tile period from actual AO target extent. A changed seed/kernel can affect image character, so take a before/after capture with fixed radius and bias.

<a id="ce-shd-011"></a>

## CE-SHD-011 — SSAO reconstructs nonexistent surfaces at boundaries

**Classification** Confirmed sampling-domain and exposed-control defects, SSAO and blur · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed, artifact magnitude unmeasured.

AO reconstructs its center before a validity check, then projects hemisphere points and divides by W without guarding clip volume or eye crossings. It looks up depth at projected UV outside the image, where edge clamping substitutes unrelated edge geometry, and reconstructs that depth at the original outside UV. Depth and normals use linear filtering from a full-resolution G-buffer at fractional sample positions. Foreground/background values can interpolate into a third value with no surface, even for a half-resolution footprint aligned to the camera view. The blur uses depth only, and the final lighting pass bilinearly samples the half-size result without comparing the final pixel's normal or depth. The UI's normal-threshold control never reaches either blur pass. Also, choosing radius 0 reaches a division by zero in the range check for a coincident reconstructed point, and power 0 can hit GLSL's undefined `pow(0,0)` if occlusion reaches zero. [AO reconstruction and loop](../../src/Shaders/ssao.frag#L33-L84) · [Blur depth weights](../../src/Shaders/ssaoblur.frag#L25-L61) · [Depth and normal filtering](../../src/Engine/Graphics/FrameBuffer.cpp#L698-L711) · [Blur uploads](../../src/Engine/Systems/SRender.cpp#L699-L704) · [AO control ranges](../../src/Engine/Systems/SRender.cpp#L1273-L1284) · [Deferred consumption](../../src/Shaders/deferred.frag#L248-L255)

**Verification and acceptance.** Use flat planes against sky, orthogonal planes with matched depth at a crease, a foreground silhouette moving over far geometry, and a fragment at each screen edge. Degenerate settings should return a neutral finite AO value, background should stay neutral, the normal threshold should alter the documented edge behavior or disappear, and the full-size upsample should avoid mixing across strong depth discontinuities. **Direction and risk.** Moderate effort. Use a validity-aware, representative depth/normal for AO pixels, reject invisible samples before reconstructing, and add normal-aware blur or depth-aware upsample for boundary quality as needed. This can change AO's look and add reads. Fix the noise contract independently in [CE-SHD-010](#ce-shd-010).

<a id="ce-shd-012"></a>

## CE-SHD-012 — FXAA mixes end-search coordinates with across-edge sampling

**Classification** Confirmed edge-search and numeric defects, FXAA · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and numerical evaluation confirmed.

The edge classifier's horizontal branch steps along Y for final filtering but reads left/right luma to locate the strongest gradient; vertical swaps the opposite pair. For a neighborhood where only the upper row is white, the edge scores are horizontal 2 and vertical 1.5. Left/right are black, so the shader obtains two zero gradients, reports both endpoints reached at zero threshold, and moves the dark center toward the adjacent dark row. The search uses only the side chosen for steepness and halves each new step, so after the initial 1-pixel sample it can advance by less than one extra pixel. If both ends are immediately reached, the tracked search coordinate stays at the initial center across the edge and along-edge distance reads zero. Endpoint polarity is taken from the initial samples even when a later sample terminates the search. The code applies along-edge UV distance directly to the across-edge coordinate, so rectangular dimensions also change filter scale across rotations. With both sliders at zero, a flat patch passes the strict early gate and divides by a zero luma range. [Early gate](../../src/Shaders/fxaa.frag#L42-L54) · [Edge and gradient axes](../../src/Shaders/fxaa.frag#L62-L124) · [Endpoint search](../../src/Shaders/fxaa.frag#L125-L188) · [Subpixel and final UV](../../src/Shaders/fxaa.frag#L190-L208) · [Slider ranges](../../src/Engine/Systems/SRender.cpp#L1287-L1293)

**Verification and acceptance.** Use synthetic horizontal, vertical and diagonal edges, an edge segment longer than two pixels, and a flat field at zero thresholds. Rotation and aspect changes should preserve the intended filter in pixel space, both endpoints should be tracked, and flat pixels must pass through. **Direction and risk.** Moderate effort. Compare against a reference algorithm or intentionally implement a simpler scoped post filter. Perform search distance and orientation calculations in pixel units with explicit conversion at the final sampling step. Existing oversmoothing or wrong-direction interpolation can change noticeably after correction.

<a id="ce-shd-013"></a>

## CE-SHD-013 — Specular IBL combines LUT coefficients with an inconsistent Fresnel input

**Classification** Confirmed equation mismatch, specular IBL · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and numerical evaluation confirmed.

The LUT accumulates `A += (1 - Fc) * G_Vis` and `B += Fc * G_Vis`, with `Fc = (1 - VdotH)^5`. By construction the integrated Fresnel term recombines as `F0*A+B`. The forward and deferred consumers use `F(NdotV, roughness)*A+B`, where `F` has already received another Fresnel-like angular adjustment. For illustration, `F0=0.04, roughness=0.5, NdotV=0.2, A=0.6, B=0.1` yield 0.124 for the LUT basis and 0.21444 for the consumer equation before multiplying by prefiltered illumination. These are example coefficients and the actual rendered magnitude depends on the baked LUT, roughness and light. An artistic tuning choice needs an explicit model, since the LUT implementation and both consumers currently pick different bases. [LUT coefficients](../../src/Shaders/brdf.frag#L96-L108) · [Deferred specular](../../src/Shaders/deferred.frag#L210-L226) · [Forward specular](../../src/Shaders/forward.frag#L241-L257) · [Fresnel adjustment](../../src/Shaders/deferred.frag#L369-L372) · [Karis split-sum derivation](https://de45xmedrsdbp.cloudfront.net/Resources/files/2013SiggraphPresentationsNotes-26915738.pdf#page=6)

**Verification and acceptance.** First isolate with a constant cubemap and known LUT coefficients. Then compare grazing dielectric and metallic sweeps against a reference bake for the same GGX and Smith approximation. Require forward/deferred parity and keep the chosen diffuse Fresnel partition separate from the specular LUT formula. **Direction and risk.** Small shader change with moderate appearance risk. Use `F0` for the baked specular combination or explicitly redesign the LUT. Color-space fixes, source cube mip availability, prefilter viewport and LUT storage affect image-level comparisons and are separate upstream issues.

<a id="ce-shd-014"></a>

## CE-SHD-014 — Shadow queries use scale-dependent bias and incomplete domain checks

**Classification** Confirmed comparison and domain weaknesses, forward/deferred shadow sampling · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and numerical evaluation confirmed.

Cube PCF adds fixed world-axis offsets of 0.1 to the receiver's light-relative vector and recomputes both direction and depth per tap. The angular footprint shrinks with distance. It then subtracts 5% of radial depth, which is a world-space bias of 5% of receiver distance independent of the far plane. For the center tap of a 20-unit receiver the comparison tests a 19-unit reference, so a 19.5-unit blocker is treated as light by `GL_LEQUAL`. Point lookups have no explicit near/far policy for receivers beyond stored shadow coverage. The 2D lookup only rejects projected Z above one. It divides by W before checking, has no negative-W or lower-depth validity policy, and uses a normalized-depth heuristic that changes world-space behavior between orthographic and perspective projections. Clamp-to-border supplies lit taps beyond X/Y for ordinary coverage. It cannot prevent invalid homogeneous coordinates at W=0 or define policy for arbitrary out-of-frustum receivers. [Deferred comparisons](../../src/Shaders/deferred.frag#L288-L334) · [Forward comparisons](../../src/Shaders/forward.frag#L333-L379) · [Point radial depth writes](../../src/Shaders/pointshadow.frag#L12-L19) · [Comparison state](../../src/Engine/Graphics/Texture.cpp#L523-L548)

**Verification and acceptance.** Use near and far caster/receiver pairs with the same physical separation, oblique surfaces, and references on either side of each light frustum boundary. Expect intentional unshadowed/outside behavior, finite lookups, and bounded acne and detached shadows at both distances. **Direction and risk.** Moderate-to-large effort to choose world/slope, receiver-plane or texel-scaled bias and angular filter size. Validate with the CPU's light range, caster list and matrices first. Per-projection bias changes require retuning defaults for the demo.

<a id="ce-shd-015"></a>

## CE-SHD-015 — Lighting can output non-finite radiance from ordinary editor inputs

**Classification** Confirmed input-domain defect, direct lighting · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed.

The point light editor permits setting all attenuation coefficients to 0, and both fragment shaders directly use their reciprocal polynomial for point and spot lights. For visible lit fragments this produces a non-finite attenuation path, potentially making otherwise finite color invalid before SSR, temporal accumulation and tone mapping. The shader also normalizes vectors that can be zero for coincident fragments/light positions, fragment/eye coincidence, and exactly opposed `L` and `V`. Spotlight ramp input with inner cosine no greater than outer silently collapses onto epsilon and cannot produce the prescribed smooth cone. Invalid light matrices from scene edits are a separate CPU issue. [Point attenuation](../../src/Shaders/deferred.frag#L110-L139) · [Spot attenuation and ramp](../../src/Shaders/deferred.frag#L145-L174) · [View direction](../../src/Shaders/deferred.frag#L259-L270) · [Forward duplicate](../../src/Shaders/forward.frag#L140-L203) · [Edit inputs](../../src/Engine/Systems/SRender.cpp#L1378-L1413)

**Verification and acceptance.** Set the point coefficients to zero, test a zero-length direction and a visible unlit-facing sample with a half-vector near zero, and use equal spot cutoffs. Require finite output with a documented neutral result or bounded attenuation, and define the equal-cutoff limit. **Direction and risk.** Small shader change with moderate policy work. Sanitize physical inputs at ingestion and use guarded length/denominator calculations consistently. Skipping invalid lights is one safe policy. Floored denominators alone can turn invalid inputs into very bright lights and pollute history. Coordinate with CPU spotlight projection validation.

<a id="ce-shd-016"></a>

## CE-SHD-016 — Bloom threshold controls violate the HDR extraction contract

**Classification** Confirmed parameter-domain and range defects, bloom extraction · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and specification confirmed.

The extractor multiplies scene color by `smoothstep(threshold, threshold + softThreshold, luma)`, while the UI permits `softThreshold = 0`. A hard-knee request then gives equal edges, outside GLSL's defined domain. The threshold slider also ends at 1 although bloom runs on HDR radiance before tone mapping. Once float intermediates preserve highlights, an operator cannot use the existing control to select only luma values above a higher HDR threshold. The current RGBA8 clipping and wrong ping-pong target each suppress or alter bloom independently of this formula. [Bloom extraction](../../src/Shaders/bloomextract.frag#L9-L19) · [Threshold uploads](../../src/Engine/Systems/SRender.cpp#L924-L936) · [Threshold editor](../../src/Engine/Systems/SRender.cpp#L1249-L1259) · [GLSL `smoothstep` contract](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#common-functions)

**Verification and acceptance.** Test ramps over the threshold at soft width zero, very small positive width and ordinary width. Require a deterministic hard knee at zero, finite output, and a controllable threshold above 1 for HDR input. **Direction and risk.** Small effort. Define hard-knee behavior explicitly or enforce a strictly positive softness range. Label threshold units and provide a suitable HDR control, possibly logarithmic for usability. Re-tune only after the source range and ping-pong routing are corrected.

<a id="ce-shd-017"></a>

## CE-SHD-017 — The same shader contracts are maintained in multiple incompatible forms

**Classification** Technical debt with confirmed coupling, C++ and GLSL ABI · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, source-confirmed.

Camera and light blocks, light bounds, sampler names/units, two-sided normal handling, BRDF functions and material evaluation live in multiple C++ and GLSL declarations. Startup linkage alone leaves the CPU-side meaning and offsets unchecked. This audit independently verified block sizes, bindings and selected member offsets on the local NVIDIA context. The engine has no repeatable contract check. One active workaround binds opacity via the constant named `DISPLACEMENT` because the actual shaders use unit 7 while `OPACITY` names 8. Additional evidence includes the G-buffer-only legacy reflectivity field, a corresponding raw location query for every material draw, and unused previous-clip varyings in forward. GLSL parity defects are tracked at their owners above. [C++ binding constants](../../src/Engine/Graphics/TextureSlots.hpp#L13-L33) · [Material uploads](../../src/Engine/Graphics/Material.cpp#L30-L83) · [C++ UBOs](../../src/Engine/Graphics/UniformStructs.hpp#L6-L73) · [Shader block examples](../../src/Shaders/deferred.frag#L6-L58) · [Forward vertex interface](../../src/Shaders/forward.vert#L9-L29)

**Verification and acceptance.** Validate required active uniforms, texture units, UBO bindings, block/member offsets and strides against the CPU definitions across linked programs. A deliberate mismatch in a fixture should be diagnosed independently of driver link success. Run the same scene with opaque and forward lighting and compare shared material results before compositing. **Direction and risk.** Moderate effort. Prefer a small shared declaration/layout check or shader include expansion once parity fixes are complete. A larger graph or code-generation framework has limited value at this project size. Keep shader hot-reload diagnostics and line mapping readable.

<a id="ce-shd-018"></a>

## CE-SHD-018 — Masked and blended color stages need derivatives after divergent discard

**Classification** Confirmed GLSL derivative precondition violation, material texture sampling · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source and specification confirmed, artifact magnitude unmeasured.

Both geometry color shaders decide coverage and `discard` using per-fragment alpha. They later use implicit-LOD `texture` for base, normal, metal/roughness, AO and emissive samples. GLSL does not define subsequent implicit derivatives when some fragments take the discard path and their neighbors survive. The importer generates mip chains and uses mipmapped minification for material textures. At cutout boundaries, derivative instability can therefore change the selected mip, and linking alone cannot find the failure. The directional and point mask shaders do the alpha sample before their discard and do not use implicit LOD afterward. [G-buffer mask and later samples](../../src/Shaders/gbuffer.frag#L67-L115) · [Forward alpha and later samples](../../src/Shaders/forward.frag#L260-L307) · [Imported texture filters](../../src/Engine/Graphics/Texture.cpp#L301-L319) · [GLSL jumps](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#jumps) · [GLSL texture functions](https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html#texture-functions)

**Verification and acceptance.** Render distant alpha-tested foliage with a color-coded mip chain at varying camera distances, resolutions and driver vendors. Fragments on either side of coverage transition should select the same expected mip behavior as an equivalent quad with no neighboring discard. **Direction and risk.** Small-to-moderate effort. Compute UV gradients before divergence and use explicit gradients for later material fetches, or fetch before making the cutoff decision. The latter can raise bandwidth on padded foliage. Coordinate with the [coverage policy](#ce-shd-002).

<a id="ce-shd-020"></a>

## CE-SHD-020 — Fullscreen filters repeat per-pixel samples and calculations

**Classification** Performance opportunity, TAA and bloom kernels · **Severity** Low · **Priority** P3 · **Confidence** High for repeated source work · **Status** Open, work-count analysis only.

TAA independently reads the same nine current texels for neighborhood clipping and gradients, on top of the initial center fetch. With valid history the source path requests 19 current-image samples before history and velocity. Actual GPU fetch count depends on driver optimization. Bloom blur computes a table of 2×radius+1 Gaussian values even though weights are symmetric and it subsequently divides by their total. The per-pixel Gaussian normalization constant cancels in that final ratio. Inner fetch loops duplicate almost identical horizontal and vertical logic. The center-dependent radius makes this a spatially varying blur rather than a fixed convolution whose weights can simply be precomputed once. [TAA neighborhood](../../src/Shaders/taa.frag#L32-L60) · [TAA edge footprint](../../src/Shaders/taa.frag#L66-L113) · [TAA main](../../src/Shaders/taa.frag#L128-L154) · [Bloom kernel and accumulation](../../src/Shaders/bloomblur.frag#L10-L114)

**Verification and acceptance.** Capture compiled instruction statistics and GPU timings in fixed-resolution Release runs with both effects correctly routed. Compare output images for a flat field, bright impulse and sharp temporal edge. **Direction and risk.** Small-to-moderate effort. Reuse the TAA neighborhood and shared luma work. In bloom, start with symmetric weights and a unified axis, then compare any lower-tap approximations. Retain tolerance for floating-point accumulation differences. Measure actual work before claiming speedup.

<a id="ce-shd-021"></a>

## CE-SHD-021 — Roughness-zero environment prefilter repeats a single lookup

**Classification** Performance opportunity, startup GGX bake · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, source and algebra confirmed, duration unmeasured.

The CPU bakes destination mip 0 at roughness 0 and the fragment shader evaluates 1,024 Hammersley iterations per output sample even at that value. With `a = roughness² = 0` and the sampled second Hammersley coordinate strictly below 1, the importance sampling cosine reduces to 1. The half-vector and reflected direction therefore reduce to the normal in every iteration, `NdotL` reduces to 1, and the branch selects source LOD 0 regardless of the already evaluated PDF. The 128×128×6 first destination level accounts for about 100.7 million nominal source loop iterations, subject to compiler optimization and raster coverage. A roughness-zero GGX distribution can form 0/0 inside the unused PDF calculation. This finding concerns the first-level kernel cost and numerical domain; the higher-mip sampling bug is independent. [Mip roughness](../../src/Engine/Graphics/EnvironmentMap.cpp#L175-L206) · [Hammersley and GGX](../../src/Shaders/prefilter.frag#L24-L60) · [Per-fragment loop and zero-roughness selection](../../src/Shaders/prefilter.frag#L64-L106)

**Verification and acceptance.** Compare mip-0 faces for a known HDR input against a one-lookup shader reference and profile startup bake time. Pixel differences should stay within agreed numerical tolerance with finite results. Higher mips should preserve their original roughness integration inputs. **Direction and risk.** Small effort. Bypass the loop for the exact mirror level and keep the generic path for positive roughness. Avoid claiming actual startup savings until an appropriately instrumented run.

## Cross-component dependencies

- [CE-REN-001, HDR intermediate format](renderer.md#ce-ren-001) and [CE-REN-005, bloom target](renderer.md#ce-ren-005) are prerequisites for HDR and bloom visual validation. [CE-REN-002, destination routing](renderer.md#ce-ren-002) and [CE-REN-003, history policy](renderer.md#ce-ren-003) are prerequisites for assessing shader reprojection.
- [CE-REN-010, front-face parity](renderer.md#ce-ren-010), [CE-RES-001, node matrices](resources.md#ce-res-001), and [CE-RES-004, texture semantics](resources.md#ce-res-004) affect normal, PBR and alpha tests.
- [CE-REN-006, caster list](renderer.md#ce-ren-006), [CE-REN-008, point shadow range](renderer.md#ce-ren-008), and [CE-REN-009, projection inputs](renderer.md#ce-ren-009) affect shadow sampling and light-domain tests.
- [CE-RES-008, framebuffer extent](resources.md#ce-res-008) and [CE-RES-009, source mips](resources.md#ce-res-009) affect IBL comparisons against references.

<a id="ce-shd-019"></a>

The draft seam finding CE-SHD-019 was merged into [CE-RES-019](resources.md#ce-res-019), which owns both panorama and cubemap boundary sampling. Its identifier is reserved.

## Coverage and interpretation

- Reviewed every vertex shader for attribute and varying compatibility, every fragment shader for data encoding, sampler and value-domain assumptions, and the point-depth geometry stage for layered face and cutout varying propagation. Quad-only vertex programs share a passthrough design. Point cube geometry assigns `gl_Layer`, position and UV for each emission, with no separate shader-stage defect identified there. Camera and light uniform layouts are tracked under [CE-SHD-017](#ce-shd-017).
- The previous [FXAA notes](../technical/shaders.md#bloom-tone-mapping-and-fxaa) marked axis and endpoint findings as suspected. The equation-level fixture here confirms the implementation inconsistencies. The actual artifact prevalence remains open. The earlier [SSR summary](../technical/shaders.md#screen-space-reflection) describes the capped iteration count without stating that capping also lengthens the stride and whole batches can exceed the cap. The [material and shader chapter](../technical/shaders.md#geometry-encoding-and-reconstruction) describes texture replacement as behavior. For glTF it violates the factor contract covered by [CE-SHD-001](#ce-shd-001).
- Current shader analysis used source and numerical checks on selected equations. It did not remeasure whole-frame timing, exhaust Nvidia/AMD/Intel floating-point behavior, or capture visually representative resize, cutout, near-plane, history-rejection or camera-motion fixtures. These tests appear at the owning issues.
