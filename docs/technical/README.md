# CamEngine technical documentation

CamEngine is a single-process C++ application with a GLFW OpenGL 4.6 core context, EnTT scene storage, and a hybrid deferred/forward renderer. Its executable opens one `TestScene` containing imported glTF models and editable lights. The graphics path spans image-based lighting precomputation, shadow maps, a deferred G-buffer, SSAO, forward transparency, and post-processing. The source includes active paths whose output is limited by confirmed implementation defects.

The documentation describes the local `AI-` working tree investigated on December 5, 2026, including its pre-existing edits on top of [public commit `c0125ef`](https://github.com/CameronBryson/CamEngine/commit/c0125ef1dea820be49a88222152f7efa6e1fda9d). Relative source links target that working tree.

## Reading guide

- [System architecture](architecture.md) maps the boundaries, data ownership, traversal order, and important implementation trade-offs.
- [Runtime and scene](runtime.md) explains process startup, frame scheduling, components, relationships, transforms, camera, input, debug UI, and teardown.
- [Rendering pipeline](rendering.md) follows the CPU pass sequence, render lists, light data, targets, bindings, and OpenGL state.
- [Frame capture](frame-capture-plan.md) covers the F12 screenshot shortcut, intermediate pass files and image formats.
- [Shaders and graphics algorithms](shaders.md) describes program interfaces, coordinate spaces, BRDF and shadow math, SSAO, SSR, anti-aliasing, bloom, and compositing.
- [Graphics resources and assets](resources.md) follows Assimp import, vertex layout, materials and textures, cache identity, wrapper lifetimes, and HDR environment preprocessing.
- [Build and verification](build-and-verification.md) records toolchain and dependency wiring, portability constraints, and reproducible checks.
- [Findings and priorities](findings.md) consolidates the cross-system defects, performance evidence, and maintenance options.
- [Repository evolution](history.md) distinguishes current implementation, local edits, and historical systems.
- [Source and asset coverage](coverage.md) maps the tracked inventory and explains exclusions.
- [Investigation record](investigation.md) preserves the evidence baseline, completed work, and open questions.

## Where to start a change

- For remediation work, use the current [issue tracker](../issues/tracker.md) and [batch roadmap](../issues/roadmap.md). This chapter set describes the audited implementation and supplies technical context for executing those batches.
- For a scene or control change, start at [`TestScene::init`](../../src/Engine/Scenes/TestScene.cpp#L15) and follow the [runtime](runtime.md) update order.
- For a visual defect, identify its producing pass and first consumer in [rendering](rendering.md). Check format, coordinate space, draw/read bindings, viewport, and shader sampler together.
- For an imported model defect, trace [`GraphicsManager::loadModel`](../../src/Engine/Managers/GraphicsManager.cpp#L264) into node transforms, per-mesh materials, and texture role handling.
- For a profiling change, read the [timing limitations](findings.md#performance-and-measurement) first. The built-in pass timings change the schedule they observe.
