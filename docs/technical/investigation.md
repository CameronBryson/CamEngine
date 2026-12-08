# Investigation record

## Baseline and method

The primary evidence is the working tree on branch `AI-`, based on `c0125ef1dea820be49a88222152f7efa6e1fda9d`. The initial Git snapshot recorded 36 pre-existing tracked modifications across engine code, shaders, VS Code configuration, and logs. GitHub metadata identified the public default branch as `main` and its latest listed commit as the same SHA. Current source references use the working-tree layout and line numbers.

1. Inventory the Git-tracked tree, ignored local build inputs, and current edits.
2. Trace startup, registry and scene ownership, transform propagation, and frame execution.
3. Trace resource import, material and texture semantics, GPU object ownership, and buffer layouts.
4. Follow each CPU render pass into the active shader stages, their GL state, and downstream consumers.
5. Check representative historical diffs and compare the working tree with the public baseline.
6. Run feasible build and rendering checks in a scratch copy and record diagnostics, then reconcile source citations, coverage, and open questions.

## Completed work

- Mapped all 196 baseline tracked files, plus the generated solution and dependency inputs required for a build. Recorded why caches, binary internals, upstream dependency branches and exhaustive historical patch review were out of scope. [Coverage](coverage.md)
- Completed parallel source reviews for runtime and ECS, rendering and GLSL, and resources and assets. Reconciled shared contracts against current source and staged evidence from focused probes. [Architecture](architecture.md) · [Findings](findings.md)
- Queried the linked GitHub repository and branches, reviewed local history and selected milestones, and compared the committed baseline with the original working tree. [Evolution](history.md)
- Regenerated the solution from Premake and local Conan dependency metadata. Built both x64 configurations, ran isolated smoke and reload checks, compiled all 18 shaders in a second driver program, queried UBO bindings/sizes, tested normalized and floating-point format output, and documented the local driver's VAO-zero behavior. The scratch work lived under the ignored `build/` directory, with logs and ImGui state written there. [Verification](build-and-verification.md)
- Cross-checked asset metadata, every external glTF URI and declared buffer length, and current coverage against the original Git inventory. The final automated pass checked 855 relative links, all 196 baseline path entries and all 35 GLSL inventory entries. The 91 source and shader files matched both verification copies byte for byte.
- Local build, smoke, reload, and probe logs and the scratch probe source are retained under the ignored build directory referenced by `build/technical-audit-location.txt`. The copied assets and scratch binaries were removed after verification.

## Evidence conventions

- **Source** means directly established by the current files or a reproducible derivation from them.
- **Observed** means reproduced by the described build, tool, or runtime check with its stated scope.
- **Inference** means a design rationale or an expected effect based on reading the implementation.
- **Open** means a driver, asset, benchmark, or integration question remains to be tested.

## Open questions and next evidence

- **Pass output and visual baselines.** Capture a frame and a TAA reset from a known camera pose. Check the two history images before the blit, an above-one emissive patch immediately before and after SSR/TAA, and bloom with one, two and three blur passes. Compare static and moving geometry, and record both wrapped GL state and driver state at each draw. [Post-processing](rendering.md#post-processing-and-presentation)
- **Scene coverage.** The normal smoke scene draws Helmet and Sponza, uses directional and point lights, and only caches Glass. Add fixtures for glass layering, a spot light, an off-camera caster, an invalid model/cache key, and two material roles referring to the same embedded image. Compare camera translation with the Camera UI collapsed and expanded, plus FBO extents after resizing and DPI changes. [Runtime](runtime.md) · [Asset import](resources.md)
- **Environment and buffer integrity.** Read back a direction-coded environment across the six prefilter faces/mips. Compare packed material channels against known linear and sRGB values. Reflect member offsets, matrix strides, and block array offsets for active uniforms on a second GL implementation. Check the VAO-zero path under a stricter driver. [Shader data](shaders.md#vertex-layout-constant-data-and-texture-units) · [IBL](resources.md#environment-baking-and-image-based-lighting)
- **Performance.** Profile repeatable Release scenes and report CPU submission, GPU intervals, draw counts, bandwidth counters where available, and allocation/residency. Isolate full-screen effects, transparent geometry, and point shadows on separate runs. The reviewed source provides nominal memory and workload counts and identifies profiling observer effects. [Measurement](findings.md#performance-and-measurement)
- **Build coverage.** Test Conan package resolution with an isolated, empty cache on the local Windows machine. Check TRACE compilation and exercise any intended secondary platforms or GPU vendors when available. The current run used populated Conan packages and one NVIDIA driver. [Build dependencies](build-and-verification.md#dependency-roles-and-portability)
