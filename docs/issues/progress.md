# Remediation progress and session handoff

[Start here](README.md) · [Issue tracker](tracker.md) · [Roadmap](roadmap.md) · [Decisions](decisions.md) · [Verification](verification.md)

## Current checkpoint

- **2026-12-07 · Planning complete.** Plan prepared against `b07dcd26ad303625a2eedcac58066b84db26ee36` on `AI-`. All 83 active issue IDs are assigned to 26 batches. Five performance opportunities begin at `Assess`. The reserved merge alias remains outside the active count.
- **Implementation** No batch has started. The first batch is [R01](batches/foundations.md#r01). It can make meaningful local progress with the supported Windows toolchain and a populated dependency cache. Graphics test runner setup belongs to R01 and cold dependency validation belongs to [R26](batches/quality.md#r26).
- **Evidence available** The [audit log](audit-record.md#new-verification) has known failures and the exact scope of its builds, probes and driver validation. The [revalidation record](decisions.md#baseline-revalidation) explains why those observations still map to this source baseline.

## Start a batch

1. Read the tracker and target batch card first. Inspect Git status and HEAD, then check the scope and nearest source entry points against the current branch. Use named functions if line numbers have moved. Keep any work already present in the checkout.
2. Check each prerequisite and any documented milestone exception. Read the linked issue rationale and acceptance criteria and the relevant technical chapter. If a source premise has changed, record its current evidence and update the affected dependency before editing code.
3. Mark the relevant tracker entries `In progress` and add the session entry below. Record the intended split when a batch needs more than one reviewable change. Work on one concern at a time when it touches shared files such as `SRender.cpp`, `GraphicsManager.cpp`, shader interfaces, or application startup.
4. Reproduce the baseline or establish the corresponding working control. Implement only the target slice and run the narrow check before dependent visual or performance comparisons. Update the issue's technical cross-references if the change alters a caller, data contract, or documented debug control.

## Finish, pause or transfer a batch

- Use `Implemented` when code is present and some acceptance evidence is pending. Use `Verified` only when the intended behavior is shown with the applicable checks. `Blocked` identifies the exact unavailable dependency/runner and what remains runnable. `Deferred` needs a reason and a return condition. Keep failed or unrun checks visible and record the actual revision and environment.
- Update the central tracker, the relevant technical passage and this log. Keep issue evidence sections as historical rationale and link the implementing revision and verification entry. Move or merge an issue using the same ID or a persistent alias.
- Check the smallest overlapping upstream and downstream regression cases before enabling dependent batches. If a defect fix intentionally changes an image, record the corrected invariant and unaffected comparisons. Keep measurements and architecture decisions separate from factual success claims.
- Leave a single next action that can be executed from the repository. For a running batch, include exact files/areas already touched and unresolved tests. Any commit or push follows the user's authorization for that session.

## Appendable session record

Copy this checklist into a dated entry here when work begins or when a meaningful status changes.

- **Date and revision** Working revision, branch, relevant dirty state.
- **Batch and issue IDs** Scope, slice, tracker transitions.
- **Baseline and change** Verified starting behavior, implementation or decision, related paths.
- **Checks and evidence** Commands/fixtures, environment, expected and actual results, artifact links or a description of how to recreate them.
- **Remaining work** Failed or unrun checks, known side effects and blocked dependencies.
- **Next action** One concrete scope-limited step for the next session.
