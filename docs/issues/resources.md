# Resource, import, and OpenGL wrapper issues

[Issue index](README.md) · [Resource architecture](../technical/resources.md) · [Historical verification](../technical/build-and-verification.md)

This pass retraced GL object construction, importer data, cache keys and resource consumers. Supporting evidence includes the installed Assimp 5.4.3 and stb sources, source-level counterexamples, OpenGL state contracts and metadata for all 77 bundled JPEG and PNG files. Prior smoke/probe results are attributed separately. Proposed regression fixtures mark verification still open.

<a id="ce-res-001"></a>

## CE-RES-001 — Assimp node transforms are transposed

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source-confirmed

**Behavior and evidence.** Model import should preserve the action of each affine node transform. In Assimp 5.4.3, position multiplication adds translation from `a4`, `b4`, and `c4`. GLM requires those entries in `mat[3][0..2]`. The conversion places them in `mat[0..2][3]`, changing homogeneous W instead of translating XYZ. An orthogonal rotation reverses sign and nested composition also changes. The renderer uses this matrix for vertices, motion transforms, and culling/bounds. Helmet contains a nonidentity quaternion and Glass contains a translated node. Blame places the change in commit `8b50b57`. [Conversion](../../src/Engine/Managers/GraphicsManager.cpp#L809) · [Hierarchy composition](../../src/Engine/Managers/GraphicsManager.cpp#L778) · [Bounds consumer](../../src/Engine/Systems/SRender.cpp#L272) · [Draw transform](../../src/Engine/Systems/SRender.cpp#L538) · [Historical change](https://github.com/CameronBryson/CamEngine/commit/8b50b57)

**Fix and acceptance.** A +2 Y translation maps the origin to `(0,2,0)` in Assimp and leaves it at the origin in the current conversion. Compare identity, translation, asymmetric rotation, and a parent/child pair against Assimp point multiplication. A low-effort assignment correction should preserve W=1 throughout. Recheck bundled model poses and shadow framing because they may have been adjusted around the earlier behavior. Treat this as prerequisite evidence for geometry culling and shadow bounds work.

<a id="ce-res-002"></a>

## CE-RES-002 — Material names and importer addresses alias unrelated resources

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, collision capability proven by key construction

**Behavior and evidence.** The first material with a given raw Assimp name wins globally. A second model using that name gets the first material before its own image references, alpha mode, or culling settings are read. Anonymous material names embed a temporary allocation address. Embedded texture keys contain the `aiScene*` address and local `*N` string and are looked up before verifying the supplied scene/index. The cache outlives the importer and can retain an entry after the allocator reuses its address. Both resources conflate display/transient identity with persistent ownership. A historical report describes grass textures appearing on the Vase, but several defects fit the observation and the precise cause remains unverified. [Embedded key](../../src/Engine/Managers/GraphicsManager.cpp#L121) · [Importer lifetime](../../src/Engine/Managers/GraphicsManager.cpp#L263) · [Material key](../../src/Engine/Managers/GraphicsManager.cpp#L422) · [Historical report](https://github.com/CameronBryson/CamEngine/commit/9994cac)

**Fix and acceptance.** Load two model fixtures using a material named `Material` with different colors, alpha modes, and embedded image 0. A fake importer or repeatable allocator fixture can force address reuse. Key material by stable asset/version and material index. Key embedded images by stable asset/version plus image index, then include storage semantics for the GPU representation. Preserve intentional sharing within assets. Medium effort with remaining invalidation policy to define. Related to CE-RES-004 and CE-RES-014.

<a id="ce-res-003"></a>

## CE-RES-003 — Tightly packed texture rows use an incompatible GL unpack stride

**Classification** Confirmed defect · **Severity** High · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed and isolated GL unpack reproduced

**Behavior and evidence.** Both stb byte decoders return contiguous rows and then pass their buffers to `glTexImage2D`. The engine leaves unpack alignment at the OpenGL default of 4. For a 3×2 RGB image the decoder's second row starts at byte 9 and OpenGL reads it from byte 12. This shifts the row and can read past the final decoded buffer. Equivalent cases exist for one channel at widths not divisible by four and for two channels at odd widths. Four channels are naturally aligned. All 77 current JPEG and PNG assets have widths divisible by four in file metadata, so the sample set avoids this case. [Disk upload](../../src/Engine/Graphics/Texture.cpp#L121) · [Embedded upload](../../src/Engine/Graphics/Texture.cpp#L270) · [GL wrapper](../../src/Engine/Graphics/Texture.cpp#L60) · [Khronos unpack rules](https://wikis.khronos.org/opengl/GLAPI/glPixelStore)

**Fix and acceptance.** Upload a 3×2 RGB fixture with distinctive rows, then inspect its six texels. A probe can pad the client allocation with sentinels to demonstrate row misreading safely. Repeat with odd-width R and RG. Scope explicit unpack state, restore the caller's value, or request a consistently aligned decode format. Low effort. Include row length and unpack-buffer conventions if asynchronous GPU upload is introduced.

<a id="ce-res-004"></a>

## CE-RES-004 — Embedded texture color space follows channel count instead of material role

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, source and dependency verified

**Behavior and evidence.** External RGB/RGBA paths accept a color-space decision. The Assimp texture constructor receives only `aiTexture*` and uploads RGB as linear and RGBA as sRGB, including uncompressed embedded data. This route affects ordinary disk images because Assimp's embed step creates compressed `aiTexture` blobs and substitutes `*N`. An sRGB JPEG albedo encoded at 0.5 is sampled near 0.5 instead of its linear value near 0.214. An RGBA normal or scalar map incurs the opposite role error. glTF defines sRGB decoding for base-color RGB, with linear data channels and alpha. [Import flag](../../src/Engine/Managers/GraphicsManager.cpp#L273) · [External roles](../../src/Engine/Managers/GraphicsManager.cpp#L192) · [Embedded constructor](../../src/Engine/Managers/GraphicsManager.cpp#L152) · [Format selection](../../src/Engine/Graphics/Texture.cpp#L284) · [Assimp embedding](https://github.com/assimp/assimp/blob/v5.4.3/code/PostProcessing/EmbedTexturesProcess.cpp#L58) · [glTF material definitions](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#metallic-roughness-material)

**Fix and acceptance.** Use one RGBA fixture in both color and data roles, from disk and from an embedded blob, and compare GL internal formats and sampled values. Apply a typed semantic in both constructors and use sized GPU storage formats. Preserve alpha as linear and key any distinct representation accordingly. Medium effort. Sample materials may require a visual baseline review once their inputs become physically meaningful. Related to CE-RES-002 and CE-RES-015.

<a id="ce-res-005"></a>

## CE-RES-005 — Failed image decoding can publish invalid textures and reuse deleted names

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Verified in R05 (Attempt 4). Restricted `src/Bindings/stb_image.h` at compile time to JPEG, PNG, BMP, TGA and Radiance HDR (compiling out PSD, PIC, GIF and PNM), hardened negative skips, 16-bit `short_read`, BMP/TGA palette bounds and HDR scanline fallback, and independently verified Debug and Release V01–V06 plus 81/81 bundled-asset byte-identical qualification. [Format contract](decisions.md#r05-third-escalation-proposal) · [Independent acceptance review](progress.md#r05-acceptance-2026-12-21)

**Original behavior and evidence.** On disk decode failure the constructor deletes its GPU name, keeps that numeric name, and continues after an assert that is inactive under `NDEBUG`. Channel count then has no defined value. Destruction or bind may eventually target a different image if the name is reused. Embedded failure leaves a name with no image. The HDR path also continues with uninitialized dimensions on failed decode and always uploads three float components despite requesting the source count. An accepted grayscale input can therefore expose an out-of-bounds read; a four-channel input receives an incorrect stride. The manager caches these allocations, while `isLoaded` and material-presence flags test the numeric name or pointer. [Disk failure](../../src/Engine/Graphics/Texture.cpp#L121) · [HDR decode/upload](../../src/Engine/Graphics/Texture.cpp#L190) · [Embedded failure](../../src/Engine/Graphics/Texture.cpp#L326) · [Validity query](../../src/Engine/Graphics/Texture.hpp#L134) · [Cache insertion](../../src/Engine/Managers/GraphicsManager.cpp#L152) · [Assertion macro](../../src/Engine/Util/Logging.hpp#L71)

**Fix and acceptance.** In a Release fixture, load missing/corrupt images and then allocate a valid texture. Assert an explicit failure or complete semantic fallback, no stale name/error, and no damage to the valid image. Repeat for an invalid HDR and a valid grayscale source. Validate decoded dimensions/components before allocating, request exactly three components for the panorama, manage decoded data and GL names via RAII, and publish only complete objects. Medium effort. Related to CE-RES-006 and CE-RES-016.

R05 now verifies completeness of flat and scanline-RLE Radiance payloads before passing them to stb. This prevents an incomplete buffer from passing the existing upload and admission gates when stb ignores a short read. [Input validation](../../src/Engine/Graphics/ImageInput.cpp) · [V06](verification.md#v06)

The second review demonstrated that incomplete non-Radiance input could still reach the cache. R05 now checks reads in the decoder itself and rejects incomplete compressed scans. V06 covers disk, compressed Assimp and panorama inputs, cache state and repaired pixels. [Decoder contract](../technical/resources.md#texture-upload-and-sampling) · [Split verification](progress.md#r05-split-2026-12-21)

<a id="ce-res-006"></a>

## CE-RES-006 — Asset validity is lost between loading and drawing

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Verified in R05 (Attempt 4). Independently verified that both ordinary executables reject complete and truncated 16-bit RLE PSD, short TGA/BMP/JPEG and corrupt/truncated HDR replacements at the required panorama path with exit `1`, resolved path and decode reason on stderr, and clean GL shutdown before frame entry; required geometry, shader and bake controls passed. [Format contract](decisions.md#r05-third-escalation-proposal) · [Independent acceptance review](progress.md#r05-acceptance-2026-12-21)

**Original behavior and evidence.** Startup discards required model-load results. A missing file returns null, and bounds/list construction dereferences the failed lookup. A model with zero usable meshes can still be registered and logged as successful. A mesh without a material can reach the active draw overload, which warns but continues with prior/default material uniforms and sampler state. An environment reports loaded when its pointers are set even if its image or subpass failed. Distinguish required-resource failure from optional texture and material substitution. [Discarded startup results](../../src/Engine/Managers/GraphicsManager.cpp#L41) · [Empty model publication](../../src/Engine/Managers/GraphicsManager.cpp#L288) · [Bounds lookup](../../src/Engine/Systems/SRender.cpp#L272) · [Render-list lookup](../../src/Engine/Systems/SRender.cpp#L529) · [Missing material draw](../../src/Engine/Graphics/Mesh.cpp#L120) · [Environment publish](../../src/Engine/Managers/GraphicsManager.cpp#L741) · [Environment validity](../../src/Engine/Graphics/EnvironmentMap.hpp#L37)

**Fix and acceptance.** Test a missing required glTF, a valid import with zero usable triangles, a mesh without a material, and an environment with a failed bake stage. Either fail startup with one actionable error before entering the frame or inject an explicit complete fallback. Draw the unmaterialed mesh in both ordering cases and compare output. Medium effort coupled to typed image and shader errors in CE-RES-005 and CE-RES-007.

R05 now requires successful static vertex/index storage and VAO setup during import and checks draw submission for each environment bake stage. Failed required resources report the path and underlying operation through the application startup boundary. [Resource loading](../../src/Engine/Managers/GraphicsManager.cpp) · [V06](verification.md#v06)

The float path detects format by content. Short TGA, BMP and JPEG replacements at the required panorama path now exit before frame entry. Complete counterparts start normally. Failed program setup, source binding, uniforms, attachments and draw submissions propagate to the bake owner before publication. [Bake setup](../../src/Engine/Graphics/BakeProgram.hpp) · [Split verification](progress.md#r05-split-2026-12-21)

<a id="ce-res-007"></a>

## CE-RES-007 — Shader reload builds removed files and publishes or retains the wrong programs

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Verified [R04 independent re-review](progress.md#r04-re-review-2026-12-08)

**Original behavior and evidence.** The reload list retained removed depth and motion-blur programs after `145723a`. The geometry-stage overload used `emplace` and returned a candidate while the cached `PointShadowMap` stayed old. Two-stage loads overwrote previous programs after compile or link errors in Release. A nonzero name passed `isCompiled`, and the wrapper logged success after failed status checks. Invalid Debug reloads could assert. The four bake-only programs were absent from reload. The fresh Release application reproduced the obsolete-path errors after one brief R press. [Historical delete](https://github.com/CameronBryson/CamEngine/commit/145723a) · [Reload evidence](audit-record.md#new-verification) · [Current shader contract](../technical/resources.md#shader-program-and-uniform-buffer-objects)

**Fix and acceptance.** Compile an invalid stage, link an invalid interface, and reload a valid changed geometry stage. Failure should leave the last good program selected and log the stage/path. Success should update the tracked ID and the draw. Consolidate descriptors, manage intermediate stage handles, and validate candidates before publication. Define whether bake-stage changes trigger a rebake or require an explicit action. Medium effort. Keep reload input debounce independent.

<a id="ce-res-008"></a>

## CE-RES-008 — Framebuffer mutation leaves attachment storage, owners, and viewports stale

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, wrapper behavior reproduced, startup image impact inferred

**Behavior and evidence.** `resize` sets width/height before testing whether the viewport matched the old size and performs no storage recreation. In the prefilter pass, the next bind, external attach, and clear restore the original 128×128 viewport after code requests a smaller mip extent. Each small destination receives a subregion of the intended face projection. `addAttachment` appends a specification and `setSamples` updates metadata. Neither changes live storage. `removeAttachment` does rebuild, but `cleanup` only deletes the FBO. Re-creation appends the new color owners behind the old vector. Accessor 0 can return the old texture even though the new FBO draws into another. Repeat rebuilds retain old color images, and removing the last depth spec can retain its old wrapper. [Prefilter loop](../../src/Engine/Graphics/EnvironmentMap.cpp#L181) · [Bind and resize](../../src/Engine/Graphics/FrameBuffer.cpp#L277) · [Mutators](../../src/Engine/Graphics/FrameBuffer.cpp#L373) · [Cleanup](../../src/Engine/Graphics/FrameBuffer.cpp#L263) · [Append](../../src/Engine/Graphics/FrameBuffer.cpp#L718)

**Fix and acceptance.** Read `GL_VIEWPORT` at prefilter draws and compare an analytic direction-color cube across mips 0–4. Add a color spec, resize, and then remove a different color spec, comparing each accessor to GL's attachment object query. Reset ownership consistently on each successful rebuild, preserve the prior target on failure, and distinguish owned extent changes from external mip viewport selection. Medium effort. Related to CE-RES-011/012 and renderer window/framebuffer resizing.

<a id="ce-res-009"></a>

## CE-RES-009 — IBL prefilter requests source mips the skybox never generates

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source allocation and shader sampling verified

**Behavior and evidence.** The skybox cube is baked at level zero with `GL_LINEAR` minification. The prefilter program requests a PDF-derived source mip, but that cube provides no usable higher mips. Expected output uses progressively coarser source sampling for broader lobes. The destination prefilter is a different cube and generates its own mip chain before overwriting five levels. Current material sampling addresses roughness levels 0–4. [Source cube and filtering](../../src/Engine/Graphics/Texture.cpp#L209) · [Destination allocation](../../src/Engine/Graphics/EnvironmentMap.cpp#L154) · [Source LOD request](../../src/Shaders/prefilter.frag#L81) · [Consumer LOD range](../../src/Shaders/deferred.frag#L221)

**Fix and acceptance.** Inspect source texture level sizes and compare radiance of a high-frequency environment sampled at different explicit LODs. Generate the source pyramid after all six faces render, use a mip-capable filter, and clamp shader requests to populated levels. Allocate only the destination levels drawn or explicitly initialize the full range. Low to medium effort. Start after CE-RES-008 establishes correct viewport mapping.


<a id="ce-res-010"></a>

## CE-RES-010 — BRDF LUT attaches normalized RG8 behind a float framebuffer specification

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, attachment format followed to its consumer

**Behavior and evidence.** The LUT pass creates an owned framebuffer color image specified as `RG16F`, then replaces its attachment with an external image created as `Texture::Format::RG`. The latter maps to `GL_RG8`. The BRDF integration shader's two floating-point outputs are quantized to 256 representable values per component and any values outside the normalized range clamp before lighting samples them. The float image allocation does no useful rendering after replacement. This is a storage mismatch, and the visibility of bands or other errors in the bundled scene has not been measured. [LUT texture and dummy FBO](../../src/Engine/Graphics/EnvironmentMap.cpp#L225) · [Attachment replacement](../../src/Engine/Graphics/EnvironmentMap.cpp#L244) · [Format translation](../../src/Engine/Graphics/Texture.cpp#L707) · [BRDF output](../../src/Shaders/brdf.frag#L111-L115) · [Lighting sample](../../src/Shaders/deferred.frag#L224)

**Fix and acceptance.** Query `GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME` and inspect the resulting image's internal format. Integrate to a single RG16F owned or external destination rather than allocating a second image. Read back a roughness/view-angle grid and compare with a float reference within a stated tolerance. Low effort with a small storage increase for the sampled LUT. Related to CE-RES-008.

<a id="ce-res-011"></a>

## CE-RES-011 — Optional stencil and multisample framebuffer paths are incomplete

**Classification** Confirmed defects · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, packed-type prerequisite reproduced on the local driver

**Behavior and evidence.** Standalone stencil moves a texture name into a block-local owner, attaches it, and deletes it at the end of that loop iteration. Deleting an object attached to the currently bound FBO detaches it. Combined single-sample depth/stencil sends `GL_DEPTH_STENCIL` with `GL_UNSIGNED_INT` or `GL_FLOAT`, both invalid format/type pairs for texture allocation. A fresh OpenGL probe reproduced the invalid operation and confirmed the packed type succeeds. MSAA allocates `GL_TEXTURE_2D_MULTISAMPLE` and wraps it as ordinary 2D with the wrong binding target. Requesting multisampled cubemap depth also falls through without a matching switch case, leaving an unowned texture name. Standard engine configurations use ordinary single-sample color/depth and the single-sample shadow cube. [Type mapping](../../src/Engine/Graphics/FrameBuffer.cpp#L71) · [Cube/multisampling branches](../../src/Engine/Graphics/FrameBuffer.cpp#L629) · [Stencil owner](../../src/Engine/Graphics/FrameBuffer.cpp#L779) · [Combined depth/stencil](../../src/Engine/Graphics/FrameBuffer.cpp#L806) · [Texture targets](../../src/Engine/Graphics/Texture.hpp#L31) · [New verification](audit-record.md#new-verification)

**Fix and acceptance.** Test all intended format/type/sample combinations, query live attachments and status, and clear/read stencil through every supported configuration. Delete unsupported branches or report invalid descriptors before allocation. Retain distinct attachment ownership, use the required packed types or immutable storage APIs, and introduce a multisample target and resolve contract only if the renderer needs it. Medium effort. Related to CE-RES-008 and CE-RES-012.

<a id="ce-res-012"></a>

## CE-RES-012 — Framebuffer helpers silently change bindings or proceed with invalid attachments

**Classification** Confirmed defects · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, split binding corruption reproduced with the real wrapper

**Behavior and evidence.** `isComplete` saves `GL_FRAMEBUFFER_BINDING`, the draw binding alias. It binds the FBO through `GL_FRAMEBUFFER`, then restores that one ID to both read and draw, trampling an independent read binding. A fresh wrapper probe confirmed read changed from 1 to 2 when draw was 2. `getColorAttachment` logs out-of-range requests and still dereferences a vector element, and `getDepthAttachment` unconditionally dereferences an optional pointer. `setDrawBuffers`/`setReadBuffer` continue if the underlying bind rejected a zero ID, so a moved-from object's call can change a different FBO. `attachExternalTexture` logs an incomplete FBO but returns no result by which a consumer can stop. [Status query](../../src/Engine/Graphics/FrameBuffer.cpp#L865) · [Accessors](../../src/Engine/Graphics/FrameBuffer.cpp#L466) · [Depth accessor](../../src/Engine/Graphics/FrameBuffer.hpp#L129) · [Bind guards](../../src/Engine/Graphics/FrameBuffer.cpp#L297) · [External attachment](../../src/Engine/Graphics/FrameBuffer.cpp#L544) · [New verification](audit-record.md#new-verification)

**Fix and acceptance.** Keep read and draw independently bound while asking completeness, then check both bindings. Verify invalid indices and missing depth produce a documented failure without dereferencing storage. Adopt named framebuffer checks/updates or explicit state restoration and use checked attachment access. Keep pass-level bind/clear behavior explicit so change does not reintroduce temporal ping-pong routing mistakes. Low-to-medium effort. Related to CE-RES-006/008/011.

<a id="ce-res-013"></a>

## CE-RES-013 — The element buffer is uploaded before its owning VAO is available

**Classification** Confirmed portability defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open for R06 review of the mesh admission change

**Original behavior and evidence.** `Mesh` built the `IndexBuffer` argument before `VertexArray` could bind its newly generated VAO. The EBO constructor used `GL_ELEMENT_ARRAY_BUFFER`, which modifies the currently bound VAO. At VAO 0 that conflicts with the requested OpenGL core profile. If another VAO was bound, the constructor overwrote its EBO binding. After a draw, `VertexArray::unbind` bound VAO 0 and then unbound the EBO. The NVIDIA probes accepted the calls in a forward-compatible core context. The R05 admission correction uses a neutral index upload target and directly sets the intended VAO's element buffer. The issue retains its R06 review assignment. [EBO upload](../../src/Engine/Graphics/IndexBuffer.cpp) · [VAO setup](../../src/Engine/Graphics/VertexArray.cpp) · [Khronos core profile section 10.3.1](https://registry.khronos.org/OpenGL/specs/gl/glspec46.core.pdf#page=373) · [Driver probe](audit-record.md#new-verification)

**Fix and acceptance.** Create/upload via DSA or a neutral upload target, then set the association on the intended VAO once. Test initializing while VAO 0 and while another VAO with a sentinel EBO are bound. Both fixtures should create the intended association without errors or altering the sentinel. Low effort and central to portable new context support.

<a id="ce-res-014"></a>

## CE-RES-014 — Shared texture mutation disables normal-map mipmaps and leaks sampler policy across roles

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed sampler mutation

**Behavior and evidence.** Regular image upload creates mipmaps and selects trilinear minification. `loadMaterialTextures` calls `setNormalSamplerParameters` after a successful load or cache lookup for normal/height/displacement roles. That method changes minification to `GL_LINEAR` and S/T to repeat on the same GL texture name. The mip pyramid is allocated but unused in the normal use case. Aliased material references observe the same mutation, including two linear data roles when they use the same external key. On cubemaps the method even enables shadow compare mode, despite its public normal-map name. Sampler parameters are also inferred from decoded channel count, overriding explicit asset sampler data where it exists. Possible consequences include distant normal-map shimmer, wrong wrapping, and load-order-dependent rendering across roles. [Texture post-load parameters](../../src/Engine/Graphics/Texture.cpp#L174) · [Role mutation on cached result](../../src/Engine/Managers/GraphicsManager.cpp#L707) · [Normal-map configuration](../../src/Engine/Graphics/Texture.cpp#L554)

**Fix and acceptance.** Bind independent sampler objects from imported sampler descriptors or key GL representations by sampler policy. Reuse common image storage where semantics permit and keep a mip-aware normal path. Verify two material references to the same bytes but different sampler settings produce distinct correct results in both import orders. Inspect minification at a grazing angle. Medium effort with visual risk. Implement with CE-RES-002/004 and coordinate importer descriptors in CE-RES-015.

<a id="ce-res-015"></a>

## CE-RES-015 — Material import discards glTF texture coordinates, scale and occlusion metadata

**Classification** Incomplete functionality · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, API and installed dependency contract traced

**Behavior and evidence.** Assimp 5.4.3 emits texture UV source, sampler metadata, transform data, and scale/strength properties for applicable glTF texture types. CamEngine requests only a path from `GetTexture` and imports UV0, so valid `TEXCOORD_1` or texture transforms cannot influence sampling. Normal scale and AO strength are ignored. Legacy fallbacks treat height maps as tangent-space RGB normals, and B/G packed detection beyond the glTF compatibility property assumes equal GPU texture IDs. Assimp's embed step can create a separate object for each external texture property. The installed glTF importer explicitly supplies the combined compatibility property, so failure of the identity heuristic is conditional on another importer/path with no semantic property, rather than an established current glTF regression. Only the first texture of each role is retained even though all are loaded. [UV0 import](../../src/Engine/Managers/GraphicsManager.cpp#L344) · [Height fallback](../../src/Engine/Managers/GraphicsManager.cpp#L552) · [Packed texture selection](../../src/Engine/Managers/GraphicsManager.cpp#L585) · [Path-only metadata read](../../src/Engine/Managers/GraphicsManager.cpp#L648) · [Assimp glTF importer](https://github.com/assimp/assimp/blob/v5.4.3/code/AssetLib/glTF2/glTF2Importer.cpp#L162) · [glTF texture metadata](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#textures)

**Fix and acceptance.** Define the supported material subset and report unsupported map semantics expressly. Use a UV1/UV transform fixture, distinct normal scale, AO strength zero, and packed B/G channels with unrelated R. Preserve source metadata on supported paths, decode each channel according to role, and avoid loading extra layers outside supported semantics. Medium-to-large effort depending on UV/tangent layout work. Shader factor math and pass alpha consistency remain separate concerns.


<a id="ce-res-016"></a>

## CE-RES-016 — GL handle ownership is wider than the lifetime of its context

**Classification** Architectural concern · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, main-path shutdown order verified

**Behavior and evidence.** Normal shutdown clears scene and manager owners before GLFW teardown. Public manager APIs return `shared_ptr` owners, which can keep GL wrappers alive beyond teardown or release them from a thread without the right context. Their destructors still issue GL deletions. Separately, quad/cube VAO/VBO and shadow fallback texture names live in function statics with no release or reset. The driver reclaims objects when the context is destroyed, but a second context in the same process can inherit stale numeric names instead of initializing replacements. Environment baking also saves only the viewport at its outer boundary. Its helper binds change read/draw FBOs, current program, and texture state, which makes the public generation methods unsafe as transparent operations inside later passes. The current app warms a single context and bakes before rendering. [Shutdown order](../../src/Engine/Managers/GameManager.cpp#L54) · [Owning cache lookups](../../src/Engine/Managers/GraphicsManager.hpp#L35) · [Texture destructor](../../src/Engine/Graphics/Texture.cpp#L394) · [Primitive statics](../../src/Engine/Util/OpenGLUtil.cpp#L289) · [Shadow fallback static](../../src/Engine/Graphics/Mesh.cpp#L145) · [Bake state boundary](../../src/Engine/Graphics/EnvironmentMap.cpp#L59)

**Fix and acceptance.** If context recreation or asynchronous loading is a requirement, make GPU objects and helper primitives context-owned and release them on that context thread. Use explicit handles or deferred deletion tied to the owner. Define a documented state boundary for environment generation. Recreate the window/context twice in one process and draw primitives, load assets and release them with validation. Medium-to-large effort. Keep this scoped to the project lifecycle being supported.

<a id="ce-res-017"></a>

## CE-RES-017 — Repeated mesh references cause duplicate uploads and retain full CPU vertex payloads

**Classification** Performance opportunity · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, repeated work established by source, savings unmeasured

**Behavior and evidence.** `processNode` calls `processMesh` for each reference to an Assimp mesh index. A mesh referenced by multiple nodes should share one CPU/GPU geometry resource while retaining per-node transforms. Current code reloads vertex/index vectors and allocates VBO/EBO/VAO owners per reference. It also copies each `aiFace` by value. Mesh keeps full vertices after upload because scene-bound calculation scans positions. Vertex layout is ordinarily 56 bytes per position/normal/UV/tangent/bitangent record before vector capacity, plus independently retained GPU data. Current source also imports the Glass model at startup even though the default scene does not instantiate it. The cost varies with model reuse and startup assets. [Node traversal](../../src/Engine/Managers/GraphicsManager.cpp#L772) · [Per-face copy](../../src/Engine/Managers/GraphicsManager.cpp#L360) · [Mesh upload and retained vertices](../../src/Engine/Graphics/Mesh.cpp#L14) · [Scene bounds vertex scan](../../src/Engine/Systems/SRender.cpp#L272) · [Default imports](../../src/Engine/Managers/GraphicsManager.cpp#L41)

**Fix and acceptance.** Cache built meshes by source index within each import and pass faces by reference. Keep a local AABB/sphere and transform enclosure corners for scene bounds, or retain positions only where exact bounds are required. Load unused demo assets on demand if useful. Build a fixture with two nodes referencing one mesh. Verify one geometry upload with two transforms and conservative bounds, and report CPU bytes and startup work before and after. Medium effort. Test shared-geometry behavior with per-instance material editing.

<a id="ce-res-018"></a>

## CE-RES-018 — Import path and embedded identifier APIs accept unsafe representations

**Classification** Confirmed defect · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Verified in R05 (Attempt 4). [Independent acceptance review](progress.md#r05-acceptance-2026-12-21)

**Behavior and evidence.** Public `loadModel` and texture constructors accept `std::string_view` but pass `.data()` to Assimp or stb C-string APIs. Substring views need not end at a terminator and can load a suffix or read beyond valid storage. For `*N` identifiers, the parser checks only characters under an assertion, then calls `std::stoi` before scene/range validation. Release malformed or oversized numbers can throw out of resource loading. Calling `isdigit` with a negative signed `char` also violates its library precondition. Compressed embedded byte length narrows unsigned `mWidth` to stb's signed `int` without a range check. These conditions require invalid or custom inputs, and paths/index strings generated by the standard bundled import are ordinary and small. [Model path use](../../src/Engine/Managers/GraphicsManager.cpp#L263) · [Embedded key parsing](../../src/Engine/Managers/GraphicsManager.cpp#L121) · [stb path calls](../../src/Engine/Graphics/Texture.cpp#L121) · [Embedded size cast](../../src/Engine/Graphics/Texture.cpp#L270)

**Fix and acceptance.** Test a nonterminated substring with a readable suffix, an empty `*` key, nonnumeric input, and a value too large for the destination length. Use an owning path or filesystem-compatible C-string conversion and a bounded ASCII/from_chars parse with exhaustion and range checks. Reject unsupported dimensions before allocation. Low effort. Also verify failure is published consistently under CE-RES-005/006.

<a id="ce-res-019"></a>

## CE-RES-019 — Environment sampling does not filter across periodic boundaries

**Classification** Confirmed sampling contract gap, visual effect unverified · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, requires a controlled environment capture

**Behavior and evidence.** The panorama shader maps longitude onto U and crosses 0↔1 at the azimuth seam. Panorama upload selects `GL_CLAMP_TO_EDGE` for U, so filtering at the seam cannot combine opposite edge texels. The context also never enables `GL_TEXTURE_CUBE_MAP_SEAMLESS`, leaving ordinary cube filtering within the chosen face. The visible magnitude depends on source texture edge values, cube mips, and current sampling magnification. Point shadow and lighting use cubemaps, so an engine-wide seamless toggle also changes their edge sampling. [Panorama sampler setup](../../src/Engine/Graphics/Texture.cpp#L190) · [Longitude mapping](../../src/Shaders/equirect_to_cubemap.frag) · [Context state](../../src/Engine/Util/OpenGLUtil.cpp#L88) · [Khronos seamless cube filtering](https://wikis.khronos.org/opengl/Seamless_Cubemap)

**Fix and acceptance.** Use a periodic analytic panorama whose first and last texel centers differ in a predictable smooth gradient. Sample around the seam and across adjacent output cube face edges at multiple LODs. Include a point-shadow caster crossing a cube edge. Set repeat for longitude, preserve edge clamping for latitude, and enable seamless cube sampling where intended. Low effort. Validate prefilter viewport and mip fixes from CE-RES-008/009 first so they cannot confound the comparison.

<a id="ce-res-020"></a>

## CE-RES-020 — Buffer update APIs cannot safely reject all bad subranges or null input

**Classification** Confirmed defect · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, dormant invalid-call conditions

**Behavior and evidence.** `UniformBuffer::setData` logs when data is null but then sends it to `glBufferSubData`. Checking `offset + size > mSize` with unsigned arguments can wrap and admit an out-of-range update. `VertexBuffer::setData` never checks size against the allocated byte count or handles a null pointer. Current UBO callers upload fixed typed snapshots with small known sizes, and no live VBO update caller was found. The types still expose a public subdata API that can make invalid GL calls or hand an invalid client address to the driver during later use. [UBO update](../../src/Engine/Graphics/UniformBuffer.cpp#L73) · [VBO allocation](../../src/Engine/Graphics/VertexBuffer.cpp#L5) · [VBO update](../../src/Engine/Graphics/VertexBuffer.cpp#L51) · [Current camera upload](../../src/Engine/Systems/SRender.cpp#L487)

**Fix and acceptance.** Validate `offset <= capacity` and then `size <= capacity - offset` before invoking GL. Prefer a byte span or other API with explicit data size. Reject null for positive sizes. If the dynamic VBO API is unnecessary, narrow it to the immutable upload usage. Low effort. Test zero-size, exact-boundary, overflow, and null inputs and confirm the current buffer contents remain unchanged on rejection.

<a id="ce-res-021"></a>

## CE-RES-021 — Grayscale-alpha image uploads lose alpha and misrepresent grayscale color

**Classification** Confirmed defect · **Severity** Medium · **Priority** P3 · **Confidence** High · **Status** Open, decoder and sampled-channel contract verified

**Behavior and evidence.** The installed stb decoder returns one byte per pixel for grayscale and two as grayscale plus alpha. File and compressed embedded constructors map those to `GL_RED` and `GL_RG` respectively without role-aware swizzle. The visible material path samples RGB and A, which yields red-only color for R and red/green with implicit alpha 1 for RG. `hasAlpha` classifies both as no alpha, which also influences legacy alpha classification. A true scalar/dual data map can use R/RG. Grayscale color and grayscale-alpha require expansion or swizzle where they are supported as color images. [Disk channel handling](../../src/Engine/Graphics/Texture.cpp#L133) · [Embedded channel handling](../../src/Engine/Graphics/Texture.cpp#L284) · [Alpha detection](../../src/Engine/Graphics/Texture.cpp#L471) · [Legacy classification](../../src/Engine/Managers/GraphicsManager.cpp#L607) · [Color/alpha sample](../../src/Shaders/gbuffer.frag#L71) · [stb output channel order](https://github.com/nothings/stb/blob/013ac3beddff3dbffafd5177e7972067cd2b5083/stb_image.h#L163)

**Fix and acceptance.** Use an aligned two-channel grayscale-alpha fixture and independently check displayed grayscale and alpha coverage. Expand color to RGBA or apply an appropriate swizzle with color-space handling. Retain compact R/RG storage for data roles and reflect alpha based on the actual semantic. Low effort when paired with CE-RES-003/004. Exercise file and embedded routes.

<a id="ce-res-022"></a>

## CE-RES-022 — Public graphics helpers expose stale contracts outside the main renderer

**Classification** Technical debt · **Severity** Low · **Priority** P4 · **Confidence** High · **Status** Open, inactive call paths identified

**Behavior and evidence.** `Model::draw(model)` delegates to the material's shader pointer, while normal import constructs materials without assigning shaders and `SRender` supplies the pass program explicitly. Calling the older convenience path on an ordinary loaded model therefore logs and skips geometry. `GraphicsManager::getTexture(path)` looks up a string verbatim even though external loads canonicalize paths and append a data suffix, and embedded loads require an internal key. Wrapping an existing GL texture also defaults `mFormat` to RGBA even for depth and cubemap images, so `hasAlpha` can return true for a wrapped image that lacks alpha. Current active engine calls usually construct materials directly from load results and do not use these convenience paths. [Model draw helper](../../src/Engine/Graphics/Model.cpp#L14) · [Missing shader return](../../src/Engine/Graphics/Mesh.cpp#L63) · [Explicit draw dispatch](../../src/Engine/Systems/SRender.cpp#L1211) · [Texture lookup/export](../../src/Engine/Managers/GraphicsManager.cpp#L192) · [GL texture adoption](../../src/Engine/Graphics/Texture.cpp#L388) · [Default format](../../src/Engine/Graphics/Texture.hpp#L170)

**Fix and acceptance.** Remove unused public compatibility helpers or align them with the actual owner/pass contract. A supported shader draw must consume the same explicit program selection as the live path. Lookup should resolve load equivalents and distinguish color from data. Wrapped texture metadata must match its storage. Low-to-medium effort. Related to CE-RES-002/006/014.
