# PNG screenshots

Press **F12** with the scene focused or click **Capture Frame** in Rendering Settings. Project builds save each capture in a timestamped folder under `screenshots/` at the repository root, even when launched from `src/`. Standalone builds use the working directory. Set `CAMENGINE_SCREENSHOT_DIR` before starting CamEngine to save elsewhere.

| Image | What it shows |
| --- | --- |
| `final.png` | The native-resolution scene after post-processing, before ImGui |
| `depth.png` | Bright foreground fading to dark distant objects, with a black background |
| `normals.png` | World-space surface directions in color |
| `albedo.png` | Unlit base colors converted from linear RGB to sRGB |
| `ambient_occlusion.png` | Contact shading after the final SSAO blur, with stronger contrast at the pass's native half resolution |

The final image is always included. The exporter skips disabled or solid-color intermediate passes. Each image is an opaque, lossless PNG. To capture more detail, increase the actual render resolution before taking a screenshot.

## How it works

[SRender](../../src/Engine/Systems/SRender.cpp) captures the geometry outputs, the finished ambient occlusion buffer and the back buffer before drawing the interface. [FrameCapture](../../src/Engine/Graphics/FrameCapture.cpp) queues pixel transfers and checks a GPU fence before downloading. It accepts one request at a time and limits uncompressed transfers to 1 GiB.

[CaptureWriter](../../src/Engine/Graphics/CaptureWriter.cpp) runs on a background thread. It maps logarithmic camera distance to grayscale using the central 98% of visible depths for contrast. This makes the depth picture adapt to each composition. It leaves the final display colors untouched.

Rendering Settings shows the destination or an error. A folder ending in `.partial` is still being written or failed to finish. Shutdown waits for outstanding writes.
