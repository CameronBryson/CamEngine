# Contract checks, measurement and scope

[Roadmap](../roadmap.md) · [Issue tracker](../tracker.md) · [Verification](../verification.md) · [Session handoff](../progress.md)

Each batch inherits the common start and finish procedure. Use the linked issue evidence and checks when making implementation decisions. Status belongs in the tracker.

<a id="r21"></a>

## R21 — Repeatable CPU and GLSL contract validation

**Prerequisites** [R14](surface.md#r14), [R18](effects.md#r18), [R19](effects.md#r19), [R20](effects.md#r20)

**Owns** [CE-SHD-017](../shaders.md#ce-shd-017)

**Change order.** Extend the early program validation with required active uniform/sampler interfaces and CPU/GLSL std140 block offset and stride checks. Make canonical binding declarations deliberate. Align placeholder and retired slots with actual behavior after reload and surface changes.

**Boundaries.** Start at UniformStructs.hpp, TextureSlots.hpp, Shader/Material wrappers and GLSL pass declarations. Test optional or optimized-out uniforms as such. Avoid a build-time code generation system unless a concrete repeated contract problem requires it.

**Exit check.** [V20](../verification.md#v20) must detect a synthetic ABI mismatch even if all shader stages compile and link. Recheck all supported stage combinations and actual binding names/points.

<a id="r22"></a>

## R22 — Asynchronous profiling and useful stats

**Prerequisites** [R06](foundations.md#r06)

**Owns** [CE-REN-017](../renderer.md#ce-ren-017), [CE-REN-020](../renderer.md#ce-ren-020)

**Change order.** Replace serialized queries with a bounded, delayed pool and unique scope identity. Report unavailable, pending and disabled timing distinctly, separate counts from durations, and use correct count types/formatting.

**Boundaries.** Start at OpenGLUtil timer functions and SRender HUD ranges/stats. Preserve headless and Release builds. R06 covers general GL errors. Group a test seam for query availability with this change so performance comparisons no longer rely on immediate reads or glFinish.

**Exit check.** [V21](../verification.md#v21) exercises nested or repeated names, pending/disabled query state, and large counts. Show through API trace or instrumentation that ordinary timing no longer blocks for immediate results.

<a id="r23"></a>

## R23 — Import and draw submission efficiency

**Prerequisites** [R11](surface.md#r11), [R15](surface.md#r15), [R18](effects.md#r18), [R22](quality.md#r22)

**Owns** [CE-RES-017](../resources.md#ce-res-017), [CE-REN-018](../renderer.md#ce-ren-018)

**Change order.** Measure repeated geometry import and working draw-list cost. If supported by counters, share uploaded geometry per source mesh index while retaining instance transforms, and avoid redundant mesh copies, frustum computation and needless state transitions.

**Boundaries.** Start at GraphicsManager::processNode/processMesh, Model/Mesh, Camera and SRender::buildRenderLists/drawRenderList. Hold alpha sorting, material cache identity, conservative bounds and caster lists constant. Separate storage retention changes from submission sorting so either can be reverted.

**Exit check.** [V21](../verification.md#v21) compares fixed-view submissions and repeated mesh nodes with identical bounds and output. Record measured improvement, or retain original code and record why optimization is deferred.

<a id="r24"></a>

## R24 — Post-processing traffic and kernel efficiency

**Prerequisites** [R18](effects.md#r18), [R19](effects.md#r19), [R20](effects.md#r20), [R22](quality.md#r22)

**Owns** [CE-REN-019](../renderer.md#ce-ren-019), [CE-SHD-020](../shaders.md#ce-shd-020), [CE-SHD-021](../shaders.md#ce-shd-021)

**Change order.** Measure post-chain draws, full-frame copies and memory first. Evaluate alias-safe target reuse and compact scalar AO independently from shader sample reuse. Evaluate the zero-roughness IBL branch separately as a startup optimization.

**Boundaries.** Start at SRender post-processing/FBO allocation, taa.frag, bloomblur.frag and prefilter.frag. Preserve linear HDR range, UI controls, bloom output, temporal history and data dependencies. Separate optional FXAA presentation changes from main effect routing.

**Exit check.** [V21](../verification.md#v21) requires reproducible Release comparisons for accepted changes, documented tolerance on synthetic and scene fixtures, and no unexpected memory or performance regression. Report null results and defer rather than claiming a speedup.

<a id="r25"></a>

## R25 — Optional framebuffer and graphics API scope

**Prerequisites** [R07](frame.md#r07), [R23](quality.md#r23)

**Owns** [CE-RES-011](../resources.md#ce-res-011), [CE-RES-016](../resources.md#ce-res-016), [CE-RES-022](../resources.md#ce-res-022)

**Change order.** Decide the supported format/sample matrix and make unsupported calls fail early or complete those paths only where a consumer warrants it. Enforce context lifetime for resource handles/helpers, then audit public convenience entry points for callers and equivalent behavior before narrowing them.

**Boundaries.** Start at FrameBuffer/Texture optional APIs, GraphicsManager handle publication, OpenGLUtil static draws and Model helpers. Default scope is current single-context OpenGL with no new MSAA feature. Commit a separate decision before expanding feature scope.

**Exit check.** [V05](../verification.md#v05), [V07](../verification.md#v07) and [V08](../verification.md#v08) cover invalid and supported format combos, scene shutdown/re-entry and explicit context teardown. Trace all supported callers for retired helpers.

<a id="r26"></a>

## R26 — Supported platform and dependency reproducibility

**Prerequisites** [R03](foundations.md#r03)

**Owns** [CE-BLD-007](../build.md#ce-bld-007), [CE-BLD-008](../build.md#ce-bld-008)

**Change order.** Capture the validated target/profile and hardware capability checks, then verify reproducible dependency resolution from a clean environment. Audit direct dependency and loader options against actual consumers before any removal.

**Boundaries.** Start at premake5.lua, conanfile.py, init.py and main/OpenGLUtil. Preserve the existing Win64 OpenGL target and avoid opening a cross-platform migration. Record compiler, SDK and Conan profile.

**Exit check.** [V01](../verification.md#v01) and [V22](../verification.md#v22) run supported Debug and Release builds on the local Windows machine using dependencies resolved from an isolated, empty Conan cache. Record any network or toolchain limitation that prevents cold verification.
