# Build, startup and GL entry points

[Roadmap](../roadmap.md) · [Issue tracker](../tracker.md) · [Verification](../verification.md) · [Session handoff](../progress.md)

Each batch inherits the common start and finish procedure. Use the linked issue evidence and checks when making implementation decisions. Status belongs in the tracker.

<a id="r01"></a>

## R01 — Reproducible verification baseline

**Prerequisites** Clean baseline and supported Windows toolchain.

**Owns** [CE-BLD-001](../build.md#ce-bld-001), [CE-BLD-003](../build.md#ce-bld-003), [CE-BLD-004](../build.md#ce-bld-004), [CE-BLD-006](../build.md#ce-bld-006)

**Change order.** Build a small CPU fixture target and a separate hidden-GL validation path using the existing Windows toolchain. Hook ordinary build/smoke, header-first, TRACE, explicit driver status and reflection into the supported runner. Make init.py propagate child failures and find its tools from the project root. Correct the stale trace expression with the real IndexBuffer type and make STransform.hpp self-contained.

**Boundaries.** Start from premake5.lua, init.py, Mesh.cpp and STransform.hpp. Configure the fixture against the real production objects and program inventory. Record known baseline defects as named reproductions or expected failures and switch each to a positive regression at its owning batch. Keep an explicit opt-in GPU runner separate from CPU-only jobs.

**Exit check.** Run [V01](../verification.md#v01) and record the driver and runner. If CI is unavailable, record the local baseline milestone and keep CE-BLD-006 open for CI. Downstream local work can use that milestone.

<a id="r02"></a>

## R02 — Logging startup and configuration

**Prerequisites** [R01](foundations.md#r01)

**Owns** [CE-RUN-002](../runtime.md#ce-run-002), [CE-RUN-008](../runtime.md#ce-run-008)

**Implementation.** Register the console-backed loggers before file setup and publish all three together when startup succeeds. A core registration failure rolls back names reserved by the current attempt and returns failure to `main`. The plain and rotating file sinks are optional independently. The requested level applies after registration, then `SPDLOG_LEVEL` applies its global and named overrides.

**Boundaries.** Own logging establishment and level semantics. Keep resource paths and app-state placement for R03. Initialization during an active session is idempotent. Shutdown flushes and releases the loggers before another session can initialize.

**Exit check.** The logging cases in [V02](../verification.md#v02) verify that each available sink receives messages, including under directory and individual file failures. A fresh Warn run reaches all named loggers and honors environment overrides in separate scenarios. The fixture checks duplicate registration, repeated initialization and shutdown, and restart. Both ordinary builds must complete startup and shutdown with and without the log directory available.

<a id="r03"></a>

## R03 — Build, launch and writable state

**Prerequisites** [R02](foundations.md#r02)

**Owns** [CE-BLD-002](../build.md#ce-bld-002), [CE-BLD-005](../build.md#ce-bld-005), [CE-BLD-009](../build.md#ce-bld-009)

**Change order.** Define the app's immutable resource root and writable state root, then implement staging for existing relative shader/model references and a development override. Wire the GLFW/ImGui launch, VS Code tasks and install/launch paths to use the contract. Keep fresh generated state out of tracked inputs while preserving any seed layout useful to the demo.

**Boundaries.** Start at GraphicsManager shader/model registration, main, Logging.cpp, SRender::initImGui, premake5.lua and .vscode. Keep developer hot reload pointed at the intended source root. Use MSBuild discovery instead of committing a person's SDK path. Limit packaging to the existing asset/shader tree.

**Exit check.** [V01](../verification.md#v01) and [V02](../verification.md#v02) pass on the local supported Windows machine using the checked-in build commands and launch settings from the terminal. Git status remains free of app-generated edits. [Terminal evidence](../progress.md#r03-terminal-acceptance-2026-12-08)

<a id="r04"></a>

## R04 — Validated shader reload and input ownership

**Prerequisites** [R03](foundations.md#r03)

**Owns** [CE-RES-007](../resources.md#ce-res-007), [CE-RUN-005](../runtime.md#ce-run-005), [CE-DOC-001](../documentation.md#ce-doc-001)

**State** Accepted. Independent Debug and Release runs satisfied V01–V04 and verified all three issues. The ordinary-app runner and a separate focus control confirmed the input gate. [Independent acceptance review](../progress.md#r04-final-acceptance-2026-12-09)

**Change order.** Consolidate program descriptors and validate explicit GL compile/link status before replacing a cache entry. Test both shader overloads and retain the prior good program after failure. Define whether precomputed IBL programs reload with an explicit rebake or remain startup-only. In a separate change, derive press/release edges and route UI-captured events before scene input consumes them.

**Boundaries.** Start at Shader.cpp, GraphicsManager::loadResources/reloadShaders, EngineUtil.cpp, TestScene::update and the GLFW/ImGui callback chain. Preserve continuous movement, deliberate Escape policy and program names consumed by scene/IBL.

**Exit check.** [V03](../verification.md#v03) proves ordinary and geometry reload actually change the active program. Invalid stages keep it. [V04](../verification.md#v04) proves one reload per press and correct UI, focus and repeat behavior. Update the technical build chapter's evidence wording under CE-DOC-001.

<a id="r05"></a>

## R05 — Resource admission and startup unwind

**Prerequisites** [R04](foundations.md#r04)

**Owns** [CE-RES-018](../resources.md#ce-res-018), [CE-RES-005](../resources.md#ce-res-005), [CE-RES-006](../resources.md#ce-res-006), [CE-RUN-004](../runtime.md#ce-run-004)

**State** Accepted (Review Attempt 4). Independent Debug and Release runs satisfied V01–V06, the approved 5-format image contract (`JPEG`, `PNG`, `BMP`, `TGA`, `Radiance HDR`; `PSD`, `PIC`, `GIF`, `PNM` compiled out), no-`stb` build task checks and 81/81 bundled-asset upstream qualification, verifying all four owned issues. [Independent acceptance review](../progress.md#r05-acceptance-2026-12-21) · [Format contract](../decisions.md#r05-third-escalation-proposal)

**Change order.** Normalize and validate path and embedded identifiers first. Make decoded image/object ownership and error propagation atomic. Admit required models and environment only after their valid outputs exist, and choose explicit optional material fallbacks. Use application/scene/backend initialization that can clean up partial progress in reverse order while GL is still current.

**Boundaries.** Start at Texture.cpp, GraphicsManager::loadTexture/loadModel/loadEnvironmentMap, main, GameManager::firstInit, OpenGLUtil and SRender::initImGui/viewport-target init. Surfaces, texture representation and cache identity remain in R11/R12. R25 addresses long-lived context-bound handles beyond startup unwind.

**Exit check.** [V02](../verification.md#v02), [V05](../verification.md#v05) and [V06](../verification.md#v06) verify mandatory versus optional resources, intentional return codes, malformed resources and cleanup. The normal scene must still link all programs, import existing resources and shut down. [Acceptance criteria and implementation record](../progress.md#r05-2026-12-09)

<a id="r06"></a>

## R06 — OpenGL diagnostics, VAOs and buffer safety

**Prerequisites** [R02](foundations.md#r02)

**Owns** [CE-RUN-006](../runtime.md#ce-run-006), [CE-RES-013](../resources.md#ce-res-013), [CE-RES-020](../resources.md#ce-res-020)

**Change order.** Define debug callback/checked-call behavior and error attribution before changing GL entry points. Then attach an EBO to its owning VAO exactly once and make buffer subrange validation overflow-safe.

**Boundaries.** Start at OpenGLUtil.hpp/.cpp, IndexBuffer.cpp, VertexArray.cpp, VertexBuffer.cpp and UniformBuffer.cpp. Keep profiling/timestamp refactor in R22 and framebuffer attachment semantics in R07. Do not suppress a known GL error merely to pass smoke.

**Exit check.** [V07](../verification.md#v07) exercises invalid calls in both configs, VAO 0 and foreign VAO invariants, and exact-bound, zero-size, null and overflow upload cases. Preserve the original indexed mesh output.
