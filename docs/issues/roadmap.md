# Remediation roadmap

[Issue tracker](tracker.md) · [Verification playbook](verification.md) · [Progress and handoff](progress.md) · [Revalidation and decisions](decisions.md)

The order below protects the current hybrid renderer while separating changes that can be tested on their own. R01 passed its independent local acceptance milestone. R02, R03, R04 and R05 passed independent acceptance review. The tracker is authoritative for issue status. Each batch card identifies its implementation boundary, entry points and exit check. [Current checkpoint](progress.md#current-checkpoint)

## How to schedule

- Prerequisites express an implementation or verification dependency, including a necessary data producer or fixture. Recommended order also avoids conflicts in shared files. An otherwise ready batch can move earlier when its changes and verification do not conflict with ongoing work.
- One supported Windows machine is sufficient for local acceptance checks. R01's recorded local baseline suffices to start downstream local work if CI is unavailable. Keep the CI work tracked under CE-BLD-006.
- Keep intermediate changes independently buildable and revertible. Large batches may be split in the card's change order. An issue can be verified before the rest of its batch, but downstream work needs the particular producer or milestone named in its card.
- Serialize overlapping edits to `SRender.cpp`, `GraphicsManager.cpp`, `Texture.cpp`, common shader inputs and the app lifecycle. R06 and R09 can progress beside some startup/frame work subject to those touch points. R22 can start once R06 is stable, and R26 can start after R03. Do not use parallel edits to bypass an explicit dependency.

## Batch order

### Startup and resource foundations

- [R01](batches/foundations.md#r01) · Reproducible verification baseline · 4 issues. Local milestone accepted. CPU and graphics CI remain open.
- [R02](batches/foundations.md#r02) · Logging startup and configuration · 2 issues. Requires [R01](batches/foundations.md#r01). [Independent acceptance review](progress.md#r02-acceptance-2026-12-08)
- [R03](batches/foundations.md#r03) · Build, launch and writable state · 3 issues. Requires [R02](batches/foundations.md#r02). **Accepted.** [Independent acceptance review](progress.md#r03-final-acceptance-2026-12-08)
- [R04](batches/foundations.md#r04) · Validated shader reload and input ownership · 3 issues. Requires [R03](batches/foundations.md#r03). **Accepted.** [Independent acceptance review](progress.md#r04-final-acceptance-2026-12-09)
- [R05](batches/foundations.md#r05) · Resource admission and startup unwind · 4 issues. Requires [R04](batches/foundations.md#r04). **Accepted.** Approved 5-format image contract (`JPEG`, `PNG`, `BMP`, `TGA`, `Radiance HDR`; `PSD`, `PIC`, `GIF`, `PNM` compiled out), scoped decoder hardening and startup unwind independently verified in Debug and Release V01–V06. [Independent acceptance review](progress.md#r05-acceptance-2026-12-21) · [Format contract](decisions.md#r05-third-escalation-proposal) · [Revised plan](decisions.md#r05-revised-acceptance-plan)
- [R06](batches/foundations.md#r06) · OpenGL diagnostics, VAOs and buffer safety · 3 issues. Requires [R02](batches/foundations.md#r02).

### Frame state and HDR correctness

- [R07](batches/frame.md#r07) · Framebuffer ownership and state · 2 issues. Requires [R05](batches/foundations.md#r05), [R06](batches/foundations.md#r06).
- [R08](batches/frame.md#r08) · HDR, temporal reset and bloom routing · 4 issues. Requires [R07](batches/frame.md#r07).
- [R09](batches/frame.md#r09) · Camera and scene transforms · 4 issues. Requires [R05](batches/foundations.md#r05).
- [R10](batches/frame.md#r10) · Drawable resize and frame scheduling · 3 issues. Requires [R07](batches/frame.md#r07), [R09](batches/frame.md#r09).

### Surface and shadow correctness

- [R11](batches/surface.md#r11) · Texture identity, storage and sampler policy · 5 issues. Requires [R05](batches/foundations.md#r05).
- [R12](batches/surface.md#r12) · Material inputs and coverage parity · 4 issues. Requires [R11](batches/surface.md#r11).
- [R13](batches/surface.md#r13) · Facing and tangent frames · 2 issues. Requires [R09](batches/frame.md#r09), [R12](batches/surface.md#r12).
- [R14](batches/surface.md#r14) · Light admission and projection · 5 issues. Requires [R09](batches/frame.md#r09).
- [R15](batches/surface.md#r15) · Shadow caster coverage and lookup · 4 issues. Requires [R13](batches/surface.md#r13), [R14](batches/surface.md#r14).

### Temporal, screen-space and environment effects

- [R16](batches/effects.md#r16) · Temporal snapshots, motion and sky · 4 issues. Requires [R08](batches/frame.md#r08), [R10](batches/frame.md#r10).
- [R17](batches/effects.md#r17) · SSR ray and compositing correctness · 4 issues. Requires [R08](batches/frame.md#r08), [R10](batches/frame.md#r10).
- [R18](batches/effects.md#r18) · Transparent composition and history confidence · 3 issues. Requires [R12](batches/surface.md#r12), [R16](batches/effects.md#r16), [R17](batches/effects.md#r17).
- [R19](batches/effects.md#r19) · SSAO and FXAA sampling · 3 issues. Requires [R10](batches/frame.md#r10), [R13](batches/surface.md#r13).
- [R20](batches/effects.md#r20) · Environment bake and split-sum IBL · 4 issues. Requires [R07](batches/frame.md#r07), [R12](batches/surface.md#r12).

### Verification, measurement and scope

- [R21](batches/quality.md#r21) · Repeatable CPU and GLSL contract validation · 1 issue. Requires [R14](batches/surface.md#r14), [R18](batches/effects.md#r18), [R19](batches/effects.md#r19), [R20](batches/effects.md#r20).
- [R22](batches/quality.md#r22) · Asynchronous profiling and useful stats · 2 issues. Requires [R06](batches/foundations.md#r06).
- [R23](batches/quality.md#r23) · Import and draw submission efficiency · 2 issues. Requires [R11](batches/surface.md#r11), [R15](batches/surface.md#r15), [R18](batches/effects.md#r18), [R22](batches/quality.md#r22).
- [R24](batches/quality.md#r24) · Post-processing traffic and kernel efficiency · 3 issues. Requires [R18](batches/effects.md#r18), [R19](batches/effects.md#r19), [R20](batches/effects.md#r20), [R22](batches/quality.md#r22).
- [R25](batches/quality.md#r25) · Optional framebuffer and graphics API scope · 3 issues. Requires [R07](batches/frame.md#r07), [R23](batches/quality.md#r23).
- [R26](batches/quality.md#r26) · Supported platform and dependency reproducibility · 2 issues. Requires [R03](batches/foundations.md#r03).

## Integration checkpoints

- **Startup integration.** After R05 and R06, rerun Debug and Release, missing log/asset failure handling, bad-link reload, valid geometry reload, focus/navigation controls, and legal GL setup. Check the same normal demo from an independent working directory.

- **Frame integration.** After R10, compare first/reset and stationary frames, movement with UI open and closed, viewport/depth after resize, and HDR samples before tone mapping. Include all combinations of SSR and TAA and multiple blur counts. Use the post targets rather than only a final screenshot.

- **Scene integration.** After R15, verify one imported glTF fixture through color, normals, and shadow coverage. Include backside and mirrored geometry, a sheared hierarchy, off-camera casters, invalid lights, and the known default scene.

- **Effects integration.** After R21, capture active pass data for controlled motion, disocclusion, transparency, an SSR ray leaving the visible frustum, AO/FXAA edge fixtures and analytic environment bake. Recheck CPU/GLSL layouts and intended display encoding.

- **Completion.** Verify each issue in its accepted scope or record a concrete evidence-based defer/merge decision. Rerun the relevant integration suite at one exact revision. Record any unrun driver, cold-build or measurement work explicitly. Prefer controlled regressions over comparing untracked historical images.

## Preservation rules

- Keep fixes local to the validated contract. Maintain existing resource names, scene content, visible controls and the supported OpenGL/EnTT design unless a batch documents an intentional change. A correctness fix can change the old visual output where a fixture demonstrates the old behavior was wrong.
- Treat texture formats, transform conventions, draw/read targets, sample counts, shader interfaces and supported platforms as shared contracts. Do not update one side without the counterpart check. Use conservative intermediate behavior when a later quality fix is still pending.
- Raise an alternative architecture only when a documented invariant cannot be preserved by extending the existing code. Same-image framebuffer feedback, invalid history and mandatory-asset states must have explicit policies. [OpenGL framebuffer feedback rules](https://registry.khronos.org/OpenGL/specs/gl/glspec46.core.pdf#page=347)
