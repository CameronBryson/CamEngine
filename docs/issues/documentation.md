# Corrections to the technical documentation

[Issue index](README.md) · [Original documentation](../technical/README.md)

<a id="ce-doc-001"></a>

## CE-DOC-001 — Startup success messages are weak shader-validation evidence

**Classification** Documentation defect · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, wording reconciled in this audit

The existing smoke write-up says application logs showed the 18 program combinations compiled and linked. Both shader constructors log success after the status-check helper even though its Release assertion path can continue on a failed status. The application smoke independently demonstrates execution, which is useful. Compile/link evidence comes from the probe querying GL status and failing explicitly, both in the previous investigation and the current audit. The same distinction applies to logs from unknown source/binary pairs. [Original write-up](../technical/build-and-verification.md#application-and-reload) · [Two-stage constructor](../../src/Engine/Graphics/Shader.cpp#L16) · [Geometry constructor](../../src/Engine/Graphics/Shader.cpp#L43) · [Status helper](../../src/Engine/Graphics/Shader.cpp#L216) · [New verification](audit-record.md#new-verification)

Clarify the technical chapter's wording and tighten production reporting when [CE-RES-007](resources.md#ce-res-007) is fixed. Low effort. Accept when reports label successful startup, logged creation, independent GL status, and pixel correctness as separate observations.

<a id="ce-doc-002"></a>

## CE-DOC-002 — SSR's documented step cap omits stride changes and partial batches

**Classification** Documentation defect · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, source and analytic examples

The previous technical findings describe SSR as capping the march at the configured count in groups of four. The code clamps `max_dist` before computing its reciprocal and uses that clamped count for the sample increment. A shorter max-step setting therefore changes the distance covered per sample. Each loop still attempts four candidates, including when the last group is incomplete. The difference matters when choosing values for an image or performance fixture. [Prior workload description](../technical/findings.md#performance-and-measurement) · [March source](../../src/Shaders/ssr.frag#L54) · [CE-SHD-008](shaders.md#ce-shd-008)

Record separate bounds for screen distance, sampling stride, iteration groups and candidate checks, and update the explanation once the marcher is corrected. Low effort. Accept when the technical chapter's examples agree with a short ray, a ray longer than the configured budget, and a final partial group.

<a id="ce-doc-003"></a>

## CE-DOC-003 — The resize description leaves GL clipping and rejected operations ambiguous

**Classification** Documentation debt · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, draw contract narrowed by the audit

The previous rendering chapter describes incompatible extents and an incomplete depth copy after resize. It does not distinguish a clipped or incomplete *region* from an incomplete framebuffer or an unsupported depth blit. The live blit passes equal rect sizes based on the drawable to both ends. Its FBO attachments remain fixed at equal sizes and formats, so that mismatch alone clips or underfills the copied region rather than establishing GL framebuffer incompleteness. The viewport used to present the final quad can remain at the fixed offscreen size. Related but separate, the wrapper probe confirmed that calling `FrameBuffer::resize` changes the reported dimensions while leaving attachment storage and the recorded viewport unchanged. [Existing resize description](../technical/rendering.md#attachments-dimensions-and-state) · [Depth blit call](../../src/Engine/Systems/SRender.cpp#L728) · [Wrapper](../../src/Engine/Graphics/FrameBuffer.cpp#L319) · [Khronos framebuffer blit](https://wikis.khronos.org/opengl/GLAPI/glBlitFramebuffer)

Describe the exact fixed-target and drawable extents, preserve actual GL error criteria, and update both technical chapters with the measured wrapper result. Low effort. Accept using unequal-size and minimized cases from [CE-REN-004](renderer.md#ce-ren-004) and [CE-RES-008](resources.md#ce-res-008).
