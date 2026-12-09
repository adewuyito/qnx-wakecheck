# Verification evidence

These files record real host validation and explicitly labelled simulated tests. **No successful QNX cross-build or QNX runtime test is included.** Linux-container execution and paused QEMU initialization are separate from a booted QNX target.

Before the initial private GitHub push, logs containing the developer's absolute home/workspace paths, Docker socket path or session identifier were copied to ignored local storage at `.local/evidence-originals/`, preserving their relative paths. The versioned copies carry a redaction banner and replace only those local identifiers with labelled placeholders. Timing values, toolchain/OS versions, commands apart from their redacted paths, and exit codes remain unchanged. Full originals remain on the owner's machine; they are not uploaded.

CSV samples and other logs without those identifiers are unchanged. `image-inspect.json` records image metadata only; the image, SDK, licenses and build artifacts are not bundled. The package list describes separately licensed Ubuntu development dependencies.

Consult [the environment record](../docs/environment.md) for the executed commands, results, limits and current QNX setup blocker. A failing timing verdict is an observation; a passing deterministic fixture is not target latency evidence.
