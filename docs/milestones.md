# Build and review schedule

Target review readiness: December 14, 2026. Final deadline: December 15, 20:00 WAT (19:00 UTC). Dates are WAT. This file tracks work; no reminders or scheduled automation have been created.

- **December 8–9:** portable C CLI, deterministic tests, capture harness and draft documentation; inspect existing environment; prepare VM setup approval. Initial implementation is present. QNX setup remains blocked.
- **December 10 — first milestone / go-no-go:** supported x86 Linux host, licensed SDP 8.0/qcc and bootable QNX 8.0 target identified. Build and run `qnx-smoke` on that target; preserve exact command, SDP/compiler version, target version, output and exit status. A cross-build alone does not pass. If unavailable, report the blocker and recommend no-go on expanding the current entry scope until a working environment is supplied.
- **December 11:** run deterministic tests and CLI on QNX; resolve actual qcc/runtime incompatibilities. Capture target idle/load using identical settings, complete environment notes and retain raw files.
- **December 12:** reproduce from clean source; inspect raw data and missed-release accounting. Report the observations as they are. Make only fixes required for this CLI and capture flow.
- **December 13:** record a terminal demo under three minutes with visible target/version, idle/load outputs and verdicts. Include QEMU limitations and AI/materials disclosure. Save locally for review.
- **December 14:** owner reviews source, license, QNX evidence, submission text and local demo. Resolve any blockers. Obtain approval before creating/pushing a public repository, uploading a public YouTube video or submitting.
- **December 15:** owner-approved publication and submission, with time to check links before 19:00 UTC. Do not claim completion until the owner has actually submitted.

December 9 update: use the [Docker route](docker-setup.md) before a separate desktop VM. Docker Desktop and the Ubuntu development image work; Linux deterministic tests and paused QEMU TCG initialization passed. QNX's official macOS workflow supplies Linux host tools through QSC; owner licensing/install steps remain required. Original host evidence is preserved and all container tests remain distinct from QNX runtime.

Current missing evidence: QNX cross-build; successful QNX runtime smoke; QNX CLI and target test run; completed QNX idle/load capture; local recorded video. Public repository URL, public YouTube URL and Devpost submission are intentionally absent pending approval.

The owner authorized [a private GitHub development repository](https://github.com/adewuyito/qnx-wakecheck) for review and backup. This does not change the missing QNX evidence or authorize public visibility, video upload or entry submission.
