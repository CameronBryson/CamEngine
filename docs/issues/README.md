# CamEngine engineering backlog

The remediation plan covers **83 active issues** in **26 implementation batches**. The current planning baseline is `b07dcd26ad303625a2eedcac58066b84db26ee36` on `AI-`. The [original audit](audit-record.md) records measurements and source evidence for the equivalent December 5 working tree. The technical chapters describe the system and the topical issue chapters preserve evidence, rationale and detailed acceptance criteria.

## Start here

1. Open the [central tracker](tracker.md) for the issue owner, implementation status, severity, complexity, dependencies and verification criterion.
2. Use the [roadmap](roadmap.md#batch-order) to choose a ready batch and open its implementation card.
3. Follow the [session handoff](progress.md) to resume work and record changes. Use the [fixture playbook](verification.md) to reproduce and verify the selected issues.
4. Consult [revalidation and decisions](decisions.md) for confirmed shared causes, merged scope and design defaults. Read the [technical knowledge base](../technical/README.md) for code entry points and architecture.

## Central issue index

The [central tracker](tracker.md#active-issues) is the canonical issue index and state record. Its issue links lead to these topical chapters.

- [Runtime and scene](runtime.md) · 8 issues.
- [Renderer orchestration](renderer.md) · 21 issues.
- [Shader correctness](shaders.md) · 20 issues.
- [Graphics resources and import](resources.md) · 22 issues.
- [Build and portability](build.md) · 9 issues.
- [Documentation corrections](documentation.md) · 3 issues.

The audit retains 18 P1, 37 P2, 27 P3 and 1 P4 issue. The tracker carries the individual priority. Stable identifiers survive title changes. [CE-SHD-019](shaders.md#ce-shd-019) is a reserved alias of [CE-RES-019](resources.md#ce-res-019) and is excluded from active totals. Update implementation state in the tracker and add revision-bound results to the progress log.
