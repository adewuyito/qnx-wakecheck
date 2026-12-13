# Verification evidence

- [Demo serial excerpts](demo-session.txt) show the 72-skip run.
- [Matched comparison matrix](qnx-qemu-matrix-001/README.md) includes the p10-02 comparison and the CSV verifier.
- [Version 1.0 validation](qnx-v1-validation-001/README.md) covers the probe, exports and gate.
- [Workload recipe checks](qnx-workload-recipes-001/README.md) cover the three example schedules.
- [Initial guest capture](qnx-qemu-001/README.md) records the earlier QNX setup and first comparison.

## Provenance

Before the initial private GitHub push, logs containing the developer's absolute home/workspace paths, Docker socket path or session identifier were copied to ignored local storage at `.local/evidence-originals/`, preserving their relative paths. The versioned copies carry a redaction banner and replace only those local identifiers with labelled placeholders. Timing values, toolchain/OS versions, commands apart from their redacted paths, and exit codes remain unchanged. Full originals remain on the owner's machine; they are not uploaded.

CSV samples and other logs without those identifiers are unchanged. `image-inspect.json` records image metadata only; the image, SDK, licenses and build artifacts are not bundled. The package list describes separately licensed Ubuntu development dependencies.

Consult [the environment record](../docs/environment.md) for the executed commands, results, limits and initial setup history. A failing timing verdict is an observation; a passing deterministic fixture is not target latency evidence.
