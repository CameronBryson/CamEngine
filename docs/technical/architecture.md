# System architecture

CamEngine concentrates application policy in `GameManager`, scene data in `BaseScene`, graphics resource construction in `GraphicsManager`, and frame rendering in `SRender`. These boundaries make the executable small and the render order easy to follow. Calls across them share process-wide manager pointers and OpenGL context state. Changing a target, material, or shader generally requires editing both sides of a runtime contract.

```mermaid
flowchart TD
    Entry["main"]
    Game["GameManager · window, scene, loop"]
    Graphics["GraphicsManager · named resource caches"]
    Context["GLFW window · current OpenGL context"]
    Scene["TestScene / BaseScene · camera and EnTT registry"]
    Transforms["STransform · entity world matrices"]
    Renderer["SRender · render lists, buffers, passes, ImGui"]
    Import["Assimp and stb_image · glTF, textures, HDR"]
    Programs["GLSL programs and GPU resources"]
    Display["Default framebuffer and swap"]

    Entry --> Game
    Game --> Context
    Game --> Graphics
    Game --> Scene
    Scene --> Transforms
    Scene --> Renderer
    Graphics --> Import
    Graphics --> Programs
    Scene -->|model names| Graphics
    Transforms -->|world matrices and history| Renderer
    Renderer -->|lookups and texture binding| Graphics
    Renderer -->|draw commands and UBO uploads| Programs
    Programs --> Display
    Context --> Display
```

## Startup and steady state

1. `main` resolves resource and user state locations, starts console logging with optional files, and checks the selected resource directories before asking `GameManager` to initialize the engine. It then creates the scene and enters the manager's loop. [Application entry](../../src/main.cpp) · [Runtime paths](../../src/Engine/Util/AppPaths.cpp)
2. [`GameManager::firstInit`](../../src/Engine/Managers/GameManager.cpp#L21) creates the window and context before constructing the graphics manager and loading resources. [`GraphicsManager::loadResources`](../../src/Engine/Managers/GraphicsManager.cpp#L20) registers 18 shader program combinations, three named models, and the default environment. OpenGL utility functions submit the screen quad and environment cube.
3. The active scene assembles its EnTT registry and camera. `SRender` allocates render targets, camera and light UBOs, temporal jitter and SSAO sample data, and the ImGui context and backends. Scene bounds computed by `lateInit` feed shadow projections and point shadow depth normalization. [Scene initialization](../../src/Engine/Scenes/TestScene.cpp#L13) · [Renderer initialization](../../src/Engine/Systems/SRender.cpp#L37)
4. The frame loop polls GLFW, begins the ImGui frame, and routes scene input using frame capture and the processed mouse events. It updates scene state and transforms, draws the scene and UI, and swaps the window buffers. `SRender` resolves each entity's model name, expands it to mesh instances, combines their imported node transforms with entity transforms, and produces opaque/masked and transparent lists. It uploads camera data and packs scene lights into fixed-size UBOs. [Frame loop](../../src/Engine/Managers/GameManager.cpp#L128) · [Input routing](runtime.md#input-events-and-camera-controls) · [Render-list construction](../../src/Engine/Systems/SRender.cpp#L520) · [CPU buffer structs](../../src/Engine/Graphics/UniformStructs.hpp)
5. The renderer draws light views, opaque geometry, fullscreen lighting and occlusion, sky and transparent geometry, and post-processing. The UI draws over the final output. The scene and graphics resources are released before the context is terminated. [Frame submission](../../src/Engine/Systems/SRender.cpp#L53) · [Post-processing](../../src/Engine/Systems/SRender.cpp#L818) · [Teardown](../../src/Engine/Managers/GameManager.cpp#L54)

## Data and ownership boundaries

- `BaseScene` stores the EnTT registry and camera. Components store entity relationships and transforms, model names, and light parameters. The three models are loaded up front, and entities select cached resources by string. Instances of the same cached model therefore share mesh and material state. [BaseScene declaration](../../src/Engine/Scenes/BaseScene.hpp) · [Components](../../src/Engine/Components.hpp)
- `GraphicsManager` stores named `shared_ptr` caches for resources. A `Model` holds mesh instances with per-instance node transforms. Mesh objects reference material and buffer state, and materials hold shared textures. The environment object groups cubemaps and the lookup texture behind one resource. [Cache declaration](../../src/Engine/Managers/GraphicsManager.hpp) · [Model](../../src/Engine/Graphics/Model.hpp) · [Mesh](../../src/Engine/Graphics/Mesh.hpp)
- `SRender` holds its scene pointer, framebuffer objects, uniform buffers, post-processing configuration, and frame lists. A list item combines a shared mesh with current and previous transforms and a sort distance. The resulting OpenGL draws use the context made current at initialization. [Render item and renderer members](../../src/Engine/Systems/SRender.hpp) · [Context setup](../../src/Engine/Util/OpenGLUtil.cpp#L23)
- The GPU receives persistent mesh uploads, per-frame camera/light UBO updates, and per-draw transform and material uniforms. Attachment formats, texture units, uniform bindings, color spaces, and coordinate conventions link independently compiled C++ and GLSL. [Texture slots](../../src/Engine/Graphics/TextureSlots.hpp) · [Uniform buffer](../../src/Engine/Graphics/UniformBuffer.cpp) · [Shader contracts](shaders.md)

## Engineering trade-offs

- The renderer uses deferred lighting for opaque and cutout surfaces and a forward path for blending. Deferred shading centralizes lighting evaluation once per covered pixel. Multiple full-resolution attachments, target traffic, and a separate forward BRDF implementation are the corresponding costs. At this scene's light counts, the value of deferred shading is workload-dependent. [Geometry and lighting](rendering.md) · [Forward shader](../../src/Shaders/forward.frag)
- Split-sum IBL moves diffuse convolution, roughness filtering, and BRDF integration out of the frame loop. It increases startup work and makes prefilter correctness dependent on explicit face and mip attachment setup. [EnvironmentMap](../../src/Engine/Graphics/EnvironmentMap.cpp) · [Asset and IBL lifetime](resources.md)
- Cached VAOs, mesh bounds, reused resources, half-resolution effects, and opaque material sorting address concrete costs. Their benefits depend on draw ordering and actual state suppression. The transform component exposes a dirty flag that the traversal currently ignores. [Performance and measurement](findings.md#performance-and-measurement) · [Transform traversal](../../src/Engine/Systems/STransform.cpp#L16)
- The direct OpenGL implementation makes state transitions visible and supports DSA in parts of the code. Bind-to-edit helpers can still overwrite viewport and framebuffer state as a side effect. The fixed pipeline and shared context make pass contracts and scoped restoration more immediately useful than a backend abstraction. [Framebuffer bind and clear](../../src/Engine/Graphics/FrameBuffer.cpp#L275) · [Graphics wrapper history](history.md)

## System boundaries in the current executable

Runtime, input, scene storage, transform propagation, model import, and rendering are integrated. Current input drives the sample camera and debug tools. `CText` and other residual declarations indicate earlier work, and the current scene does not schedule the historical collision, audio, gameplay scripting, or text rendering systems. [Current components](../../src/Engine/Components.hpp) · [History](history.md)
