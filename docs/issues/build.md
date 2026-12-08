# Build, portability and regression coverage

[Issue index](README.md) · [Technical build chapter](../technical/build-and-verification.md) · [Audit evidence](audit-record.md#new-verification)

<a id="ce-bld-001"></a>

## CE-BLD-001 — Bootstrap can continue after dependency installation fails

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Baseline evidence** Source-confirmed

`init.py` runs Debug Conan, Release Conan and Premake with `subprocess.run` and ignores their exit codes. Failed installation can leave incomplete or stale `dependencies/`, followed by attempted generation and a successful Python exit. A missing executable instead raises an exception. The script looks for `premake5` through executable resolution even though the repo ships `premake5.exe`, and relative recipe and output paths depend on the invocation directory. The successful fresh generation in this audit used the bundled executable and the populated Conan cache. [Bootstrap](../../init.py#L1) · [Generated include dependency](../../premake5.lua#L1) · [VS Code setup task](../../.vscode/tasks.json#L61)

Resolve the project and bundled tool paths explicitly and propagate stage failures. Low effort. Accept with a temporary caller directory and fake Conan failing Debug and Release in separate cases. Generation must only run after successful setup, and a child failure must cause a nonzero exit with its configuration identified.

R01 stops at the failed stage and returns the reported child exit code. The review follow-up limits Conan lookup to absolute `PATH` directories and preserves Windows `PATHEXT` order. The runner checks that lookup, both Conan failures, Premake failure, and complete generation from an unrelated directory. [R01 evidence](progress.md#r01-review-2026-12-07)

<a id="ce-bld-002"></a>

## CE-BLD-002 — Editor builds embed one machine's SDK and compiler paths

**Classification** Technical debt · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed

Both VS Code tasks set `UseEnv` with absolute SDK and compiler directories in `INCLUDE`, `LIB` and `PATH`. They still look for `MSBuild` by name. IntelliSense independently declares a different SDK and language mode from the generated project. A fresh solution can build from Visual Studio or a developer shell while the editor build fails or silently selects different inputs. The audit's generated builds needed neither task's custom environment. [Task environments](../../.vscode/tasks.json#L5) · [IntelliSense](../../.vscode/c_cpp_properties.json#L2) · [Generator settings](../../premake5.lua#L7)

Use a selected Visual Studio installation/profile with shared generated settings and per-machine overrides. Low to moderate effort. Accept when the documented CLI and checked-in task commands build both configurations from the terminal on the local supported Windows machine and each generated compiler database matches its build's compiler, defines, SDK includes and language mode. [Verification](verification.md#v02)

R03 shares VS2022 MSBuild discovery across the CLI and Cursor tasks and generates per-configuration compiler commands and SDK include paths from the MSBuild project. It also corrects both invalid launch profiles. Local Debug and Release terminal checks passed. The generated compiler databases matched the builds. [Terminal evidence](progress.md#r03-terminal-acceptance-2026-12-08)

<a id="ce-bld-003"></a>

## CE-BLD-003 — Compile-time TRACE exposes invalid IndexBuffer access

**Classification** Confirmed defect · **Severity** Low · **Priority** P2 · **Confidence** High · **Baseline evidence** Reproduced with MSVC

`Mesh.cpp` treats `getIndexBuffer()` as an optional pointer in a TRACE argument. The getter returns `const IndexBuffer&` and has no pointer or truth-value interface. Default compiled logging discards the call even when runtime log configuration requests Trace. A targeted compile with `SPDLOG_ACTIVE_LEVEL=SPDLOG_LEVEL_TRACE` produced C2819 and C2232 at line 24 and a follow-on format diagnostic. [TRACE argument](../../src/Engine/Graphics/Mesh.cpp#L24) · [Getter](../../src/Engine/Graphics/VertexArray.cpp#L90) · [Logging macros](../../src/Engine/Util/Logging.hpp#L63) · [Compile probe](audit-record.md#new-verification)

Use the reference's count. Low effort. Accept with a Trace-enabled compile of all translation units and a runtime check of the effective level. Document compiled filtering separately from environment overrides. Related [CE-RUN-008](runtime.md#ce-run-008).

R01 uses the IndexBuffer reference and verifies both TRACE configurations, logger filtering, and the actual count emitted by the mesh log. [R01 evidence](progress.md#r01-2026-12-07)

<a id="ce-bld-004"></a>

## CE-BLD-004 — STransform header depends on an unrelated include order

**Classification** Confirmed defect · **Severity** Low · **Priority** P3 · **Confidence** High · **Baseline evidence** Reproduced with a standalone translation unit

`STransform.hpp` uses `CTransform` without including or declaring it. The ordinary source include order sees the type via `BaseScene.hpp` and its renderer headers. A translation unit with only `#include "Engine/Systems/STransform.hpp"` failed with C4430 and C2143 at line 16. [Header](../../src/Engine/Systems/STransform.hpp#L1) · [Include order](../../src/Engine/Scenes/BaseScene.hpp#L1) · [Compile probe](audit-record.md#new-verification)

Declare or include the defining type directly. Low effort. Accept with a standalone compile of the header under the intended flags and add a header-first compile check for externally included engine headers.

R01 forward-declares `CTransform` and checks the standalone header in the normal and TRACE builds with PCH disabled. [R01 evidence](progress.md#r01-2026-12-07)

<a id="ce-bld-005"></a>

## CE-BLD-005 — Runtime resources depend on the process working directory

**Classification** Confirmed defect · **Severity** Medium · **Priority** P2 · **Confidence** High · **Status** Open, source-confirmed with missing-asset failure evidence

Startup addresses shaders through `Shaders/...` and models and environments through `../assets/...`. Generated binaries go under `build/<configuration>/bin` and there is no deployment step or explicit search root. Logs and ImGui state also follow the active directory. VS Code happens to select `src/`. An independent launch or packaging only the executable loses ordinary resources, and unresolved models can crash during scene initialization. [Startup resource paths](../../src/Engine/Managers/GraphicsManager.cpp#L20) · [Output layout](../../premake5.lua#L7) · [Editor working directory](../../.vscode/launch.json#L9) · [CE-RES-006](resources.md#ce-res-006)

Define an explicit resource root and stage the shader/asset tree with the application. Put mutable state in a separately writable location. Moderate effort with a risk to development-time shader editing if overrides are lost. Accept launching from an editor, the repo root, the output directory and an installed fixture with identical resolution. A missing resource must produce a useful path diagnostic rather than an access violation. Related [CE-RUN-002](runtime.md#ce-run-002).

R03 stages resources beside the executable and validates the selected asset and shader directories before OpenGL. Startup reports an unavailable directory's resolved path and reason on stderr even when logging is off. Startup and reload share the absolute shader override used by the editor. R04 and R05 own invalid files and admission within a valid root. [Launch contract](../technical/build-and-verification.md#launch-and-distribution) · [Correction and evidence](progress.md#r03-correction-2026-12-08)

<a id="ce-bld-006"></a>

## CE-BLD-006 — Build coverage stops before runtime and CPU–GLSL contracts

**Classification** Technical debt · **Severity** Medium · **Priority** P1 · **Confidence** High · **Baseline evidence** Tracked build inventory confirmed

The audit baseline declared one executable with no test target, shader validation target or CI workflow. A successful C++ build can coexist with linked programs using incompatible bindings, broken target routing, and importer or temporal math errors. The default scene also leaves the loaded blended model uninstantiated. Small entry-point probes reproduced resource and GL state defects that an idle smoke run missed. [Default model instances](../../src/Engine/Scenes/TestScene.cpp#L34) · [Audit verification](audit-record.md#new-verification)

Build a layered verification path with CPU fixtures, an actual-GL driver fixture and a separately maintained capture suite. Moderate effort and driver/environment risk. Accept when the documented CI profile compiles and tests transform/import contracts, links all registered shader combinations, checks UBO and FBO contracts, and exposes graphics-runner configuration failures.

R01 adds the CPU and opt-in graphics runner. Both suites build the ordinary VS2022 solution in an isolated temporary workspace independent of checkout depth. The runner retains logs by default and can keep the workspace for diagnostics. The graphics fixture and ordinary smoke executable link the same Windows GPU preference exports. Leave this issue open until the CPU and graphics suites run in CI. Both CI jobs can use the same supported Windows machine. Later batches extend the fixtures to cover their own rendering contracts. [Runner documentation](../technical/build-and-verification.md#reproducible-verification) · [R01 evidence](progress.md#r01-workspace-review-2026-12-07)

<a id="ce-bld-007"></a>

## CE-BLD-007 — Hardware and platform requirements are implicit

**Classification** Portability concern · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, Windows x64 target verified

The recipe uses the VS2022 action, unconditional AVX2 and MSVC linker options. The entry point uses Windows types and native vendor exports, while context startup and all 35 stages require OpenGL 4.6/GLSL 4.60. This is a reasonable explicit contract for a Windows graphics project. The current setup gives little early guidance on unsupported toolchain, CPU or context combinations. [Toolchain flags](../../premake5.lua#L3) · [Native entry point](../../src/main.cpp#L8) · [GL context creation](../../src/Engine/Util/OpenGLUtil.cpp#L31)

Make the verified support floor explicit, gate target-specific switches, and add a fallback only for a supported platform decision. Low effort for documentation and diagnostics, larger for portable builds. Accept with a supported Windows launch and a controlled capability failure that explains the requested target.

<a id="ce-bld-008"></a>

## CE-BLD-008 — Dependency resolution is only partially reproducible

**Classification** Technical debt · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, source-confirmed, cold install untested

Conan pins direct versions and loader options but no tracked lockfile or reference profile records package revisions, settings or transitive resolution. Setup inherits the host profile. FreeType remains in the graph and linker settings after removal of the active text renderer. The populated cache supported the current builds. [Conan recipe](../../conanfile.py#L4) · [Install arguments](../../init.py#L3) · [Historical removal](https://github.com/CameronBryson/CamEngine/commit/ddcd0bd)

Publish a repeatable profile and dependency resolution for the supported target and review dependency options against actual consumers. Moderate effort, including cold install and link checks. Accept Debug and Release generation and linking with an isolated, empty Conan cache on the local Windows machine. Verify transitive dependencies before removing an unused direct requirement.

<a id="ce-bld-009"></a>

## CE-BLD-009 — Runtime logs and mutable ImGui state are tracked

**Classification** Technical debt · **Severity** Low · **Priority** P3 · **Confidence** High · **Status** Open, tracked inventory and new log writes confirmed

The expected working directory is `src/`. Startup truncates its tracked `logs/engine.log` and writes to the tracked rotation history. ImGui uses `src/imgui.ini` for runtime window positions. The earlier rotations occupy roughly 15 MiB and include prior-driver diagnostics. These files make ordinary execution dirty, and mixed run histories make it easy to attribute a driver warning to the current tree. [Sink paths](../../src/Engine/Util/Logging.cpp#L17) · [Retained layout seed](../../src/imgui-default.ini) · [Git rules](../../.gitignore) · [Earlier log inventory](../technical/coverage.md#logs-and-local-artifacts)

Redirect generated state to an untracked writable location. Preserve versioned UI defaults or diagnostic fixtures if they have a specific development role. Low effort. Accept when normal launch and close leave a clean checkout unchanged and retained examples document their producer and driver.

R03 moves mutable state to the Windows Local AppData known folder or an explicit state override. It preserves the tracked layout as a staged seed and removes historical logs from the checkout. The prior logs remain available at `244243d:src/logs`. [Persistence evidence](progress.md#r03-2026-12-08)
