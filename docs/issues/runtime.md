# Runtime, scene state, input and diagnostics

[Issue index](README.md) · [Technical runtime chapter](../technical/runtime.md) · [Audit evidence](audit-record.md#new-verification)

<a id="ce-run-001"></a>

## CE-RUN-001 — Camera translation leaves the cached view and frustum stale

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** Open, reproduced with production Camera code

Movement branches in `TestScene::update` write `mPosition`. Camera getters return cached matrices and frustum extraction reads the cached view and projection. The arrow and right-mouse rotation paths explicitly rebuild those caches. The Camera panel can also rebuild them when expanded, after scene draws for that frame. Pure translation can therefore leave a fixed viewpoint and culling while position-dependent lighting and transparent distance already use the new location. The constructor and update path also derive projection aspect from different sources if settings dimensions change before construction. [Translation](../../src/Engine/Scenes/TestScene.cpp#L123) · [Rotation](../../src/Engine/Scenes/TestScene.cpp#L154) · [Cached matrices](../../src/Engine/Graphics/Camera.cpp#L8) · [Per-frame consumers](../../src/Engine/Systems/SRender.cpp#L487) · [Panel update](../../src/Engine/Systems/SRender.cpp#L1228)

The fresh harness invoked the real `Camera` code. After a +30 X position mutation, a test point retained its original view-space X and remained inside the stale frustum. Explicit recomputation changed X to −30 and excluded the point. An end-to-end input case holds W with the Camera panel collapsed, then rotates once to surface the accumulated displacement. [Probe evidence](audit-record.md#new-verification)

Use one pose/projection update before culling and GPU extraction. Restrict mutable access to derived matrices and send edits through the same pose policy. Low to moderate effort. Preserve world-up versus local-up behavior and coordinate the camera resize and temporal history requirements in [CE-REN-004](renderer.md#ce-ren-004) and [CE-REN-003](renderer.md#ce-ren-003). Accept when pure translation changes view, inverse, visibility and UBO position in the same rendered frame with either panel state, and constructor/view-projection/inverse invariants pass at multiple extents.

<a id="ce-run-002"></a>

## CE-RUN-002 — Failed log setup causes a null logger access at startup

**Classification** Confirmed defect · **Severity** High · **Priority** P1 · **Confidence** High · **Status** [Central tracker](tracker.md#r02)

Before R02, `logging::init` attempted directory creation and sink construction before populating the global shared pointers. Its catch logged to stderr and returned normally. `main` then dereferenced the uninitialized engine logger through the enabled info macro. A fresh process with an ordinary file occupying `logs` emitted the filesystem error and returned Windows exception code `0xC0000005` before GLFW initialization. [Audit reproduction](audit-record.md#new-verification)

Publish a usable console logger first and attach file sinks independently, or return a clear startup result that `main` handles before logging through the pointers. Low effort. If adding a fallback, preserve enough context to diagnose the original sink failure. Accept when the fixture and a read-only log directory either run with console logging or exit with a controlled application code, and normal runs still write the two configured file sinks.

R02 registers console-backed loggers before filesystem setup and attaches both file sinks independently. `main` handles a core failure before calling logging macros. [Implementation](../../src/Engine/Util/Logging.cpp#L35) · [Application entry](../../src/main.cpp#L7) · [Verification](progress.md#r02-2026-12-08)

<a id="ce-run-003"></a>

## CE-RUN-003 — Inconsistent hierarchy links skip transforms, overwrite motion history or recurse indefinitely

**Classification** Confirmed defect · **Severity** High · **Priority** P2 · **Confidence** High · **Status** Open, skipped and duplicate cases reproduced

The system treats `CParent` as authority for matrix composition and `CChildren` as authority for traversal. Both are public and assembled by separate operations in the sample. The root view excludes anything with `CParent`; an orphaned child never updates. Duplicate children update twice and replace their single previous-frame snapshot with the current one. A reachable cyclic child link recurses without a guard. A destroyed or non-transform entity can be passed unchecked to EnTT's `get<CTransform>`. These are extension or malformed-scene failures. The shipped scene establishes its links consistently. [Components](../../src/Engine/Components.hpp#L73) · [Sample link writes](../../src/Engine/Scenes/TestScene.cpp#L28) · [Root and recursion](../../src/Engine/Systems/STransform.cpp#L16)

The real `STransform` fixture placed the child at world X = 3, moved the parent, and added a duplicate child edge. The second update produced previous/current X = 7/7 instead of 3/7. A separate entity with only a parent link stayed at identity. Cycles and dangling references were established by control flow; the probe avoided intentionally exhausting the process stack. [Probe evidence](audit-record.md#new-verification)

Centralize attach, reparent and destruction, enforce one logical parent, cover traversal once per frame, and use a checked or iterative walk. Moderate effort. Define whether reparenting preserves local or world TRS and what counts as a temporal discontinuity. Accept with valid nested TRS, duplicate link, unlinked parent, stale handle, reparent, deep tree and cycle cases, plus first/subsequent-frame history assertions.

<a id="ce-run-004"></a>

## CE-RUN-004 — Backend and scene startup lack a failure-safe unwind path

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Verified in R05 (Attempt 4) for V05 startup acquisition and unwind. [Independent acceptance review](progress.md#r05-acceptance-2026-12-21)

**Original behavior.** `SRender::initImGui` discards both backend status values. The bundled OpenGL backend can return false if its loader fails, before installing renderer backend data. The first `NewFrame` then asserts or accesses missing backend data. Framebuffer evaluation can also throw after ImGui is created, but `main` only calls shutdown after the loop returns normally and the renderer destructor does not run the explicit ImGui shutdown sequence. Conversely, `gl::shutdown` destroys the window without invalidating `mGameWindow`. This makes partial startup, future device recreation, and scene replacement failure difficult to recover from. The ordinary startup/shutdown path passed in both build configurations. [Startup and shutdown hooks](../../src/Engine/Systems/SRender.cpp#L37) · [Backend calls](../../src/Engine/Systems/SRender.cpp#L117) · [Backend fail path](../../src/Bindings/imgui_impl_opengl3.cpp#L278) · [Frame entry](../../src/Bindings/imgui_impl_opengl3.cpp#L401) · [Window lifecycle](../../src/Engine/Util/OpenGLUtil.cpp#L100) · [Main ownership](../../src/main.cpp#L25)

Make each owner track what it successfully created and unwind in reverse order with the right context current. Have first-init and scene replacement report errors at the boundary. Moderate effort with cleanup-order risks. Accept using injected GLFW/loader/backend/target failures and repeated close or scene replacement. Each acquired object must be released exactly once, app state must not publish a stale window, and failures must produce an actionable exit or deliberate fallback. Related [CE-RUN-002](#ce-run-002) and [resource admission failures](resources.md).

R05 now checks ImGui shader compilation and link, draw buffer creation, and font texture upload before scene initialization returns. Failed device acquisition releases its objects and enters the same backend and context unwind as failed initialization. [Device acquisition](../../src/Bindings/imgui_impl_opengl3.cpp) · [V05](verification.md#v05)

The second review isolated real allocation failures that the earlier completeness test missed. Initial GL state, uniform buffer storage and indexed binding, target storage and attachment, shadow sampler parameters and SSAO noise now report driver rejection to the owner. The scene releases previous acquisitions and restores callbacks with GL current. [Earlier evidence](progress.md#r05-escalation-2026-12-09) · [Split verification](progress.md#r05-split-2026-12-21)

<a id="ce-run-005"></a>

## CE-RUN-005 — Scene input competes with ImGui and loses press edges

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Verified. [Independent acceptance review](progress.md#r04-final-acceptance-2026-12-09)

**Original behavior and evidence.** The GLFW backend chained callbacks that updated held-state maps. The scene read those maps before the renderer started its ImGui frame. Arrow keys could rotate the camera during numeric edits, right-click could capture the cursor over the UI, and Escape closed the window from the GLFW callback. A press and release in one poll collapsed to one final level, and a held R repeated reload each frame. GLFW supplies synthetic releases on defocus. R04 adds explicit cancellation of pending and held scene input. [Original audit](audit-record.md#new-verification) · [Current input policy](../technical/runtime.md#input-events-and-camera-controls) · [GLFW input guide](https://www.glfw.org/docs/3.4/input_guide.html)

Buffer press/release events separately from held state and gate scene actions by UI capture in a defined frame phase. Make designated global controls explicit. Moderate effort, especially if switching cursor modes between viewports. Accept when a focused ImGui field owns relevant inputs, continued WASD still moves when uncaptured, one R press attempts one reload, and rapid taps and focus transitions deliver consistent edges.

The approved R04 revision correlates supported pointer transitions with their processed ImGui events and uses per-button ownership. The deferred-right regressions pass both entering and leaving an ImGui panel, and scene release remains immediate while other presses wait. Earlier numeric activation, reload edges and Escape behavior still pass. [V04](verification.md#v04) · [Current input policy](../technical/runtime.md#input-events-and-camera-controls)

The third independent review found that a UI primary click reserved keys even after a later scene click resolved with capture clear. Replacing the queue-wide rule with ordered pointer boundaries lets subsequent keys use the capture result for their part of the input stream. The mixed sequence now publishes one R edge and one real reload in Debug and Release. The same fixture verifies handoff into and out of the numeric editor and continued capture by an open modal. [Escalation evidence](progress.md#r04-third-escalation-2026-12-08) · [Implementation and evidence](progress.md#r04-ordered-routing-2026-12-08)

The ordinary-app harness now supplies focus notifications through the game window's native queue, so the scripted sequence exercises the focus gate even when Windows leaves the test window inactive. The blurred tap is discarded and the two focused presses reload once each. An independent control observed zero attempts during a separate blurred interval and one attempt after refocus in both configurations. [V04](verification.md#v04) · [Independent acceptance review](progress.md#r04-final-acceptance-2026-12-09)

<a id="ce-run-006"></a>

## CE-RUN-006 — OpenGL diagnostics misattribute errors and ignore the break toggle

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed

`GL_CHECK` drains the context error queue after a statement, so an unchecked earlier call can be reported as originating at the later checked call. It unconditionally calls `assert` when errors are pending. The GUI writes `g_BreakOnError`, which applies in the debug callback and validation paths but does not control that macro. `NDEBUG` removes the standard assertion while leaving the post-call drains and logs active. The unused `GL_VALIDATE` macro also names `error_handling::reportFatalError`, which has no declaration or definition in the checkout. [Macros](../../src/Engine/Util/OpenGLUtil.hpp#L12) · [State validation](../../src/Engine/Util/OpenGLUtil.cpp#L214) · [Driver callback](../../src/Engine/Util/OpenGLUtil.cpp#L495) · [GUI setting](../../src/Engine/Systems/SRender.cpp#L1434)

Separate validation and rendering diagnostics from resource failure handling. Prefer named objects and `KHR_debug` groups, use targeted checked regions where needed, and make break/log policy consistent across paths. Low to moderate effort, with risk of losing useful fault context if checks are simply disabled. Accept with a controlled invalid GL call in Debug and Release, correct attribution, the documented toggle taking effect, and no per-call polling in the default profile mode if it is gated. [CE-REN-017](renderer.md#ce-ren-017) covers timer-specific observer effects.

<a id="ce-run-007"></a>

## CE-RUN-007 — Frame pacing spends work during inactivity and exposes raw stalls as movement

**Classification** Architecture concern · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, source-confirmed scheduling, resource use unmeasured

GLFW swap interval is zero and the loop's 9,000 FPS cap targets about 0.111 ms. The frame loop uses raw elapsed time with movement proportional to `dt`, draws on each iteration even if the window is minimized, and checks close only at the next loop condition. The limiter excludes begin-frame query cleanup. Long debugger pauses or a slow shader reload can feed a large next movement step. Render cost while idle is workload and driver dependent. The current demo has no gameplay simulation requiring a fixed step. [Swap interval](../../src/Engine/Util/OpenGLUtil.cpp#L60) · [Default cap](../../src/Engine/Util/GameSettings.hpp#L7) · [Main loop](../../src/Engine/Managers/GameManager.cpp#L125) · [Movement](../../src/Engine/Scenes/TestScene.cpp#L116)

Use a monotonic application clock, define display pacing and iconified behavior, and bound or reset scene motion after long stalls. Low effort with usability trade-offs for uninterrupted background work. Accept with pause/resume, a long simulated frame, minimize/restore and close-request cases, and report CPU/GPU scheduling measurements if pacing is compared. Rendering a zero-size framebuffer is related to [CE-REN-004](renderer.md#ce-ren-004).

<a id="ce-run-008"></a>

## CE-RUN-008 — Log-level initialization ignores the requested level on the new loggers

**Classification** Confirmed defect · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** [Central tracker](tracker.md#r02)

Before R02, `init(level)` changed the global setting before registering its three standalone loggers. In the installed spdlog path, `registry::set_level` updates registered loggers and saves a global setting, and `register_logger` only inserts the object. With no environment override, the probe's `init(LogLevel::Warn)` set the registry to Warn and left all three named loggers at Info. The shipped caller's request for Info hid the defect. Compile-time filtering applies independently of environment levels. [spdlog initialization API](https://github.com/gabime/spdlog/wiki/Creating-loggers) · [Audit reproduction](audit-record.md#new-verification)

Set and verify effective levels after registration, or use a single initialization path that honors global and per-logger overrides. Low effort. Accept with a clean registry and an empty environment, assert all three levels after `init(Warn)`, then verify one named override. Coordinate with [CE-BLD-003](build.md#ce-bld-003) for compiled diagnostics.

R02 applies the requested level after registration, then loads the global and per-logger environment overrides. [Implementation](../../src/Engine/Util/Logging.cpp#L55) · [Verification](progress.md#r02-2026-12-08)
