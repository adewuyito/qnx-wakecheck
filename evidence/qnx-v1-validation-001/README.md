# Wakecheck v1.0 validation evidence

Collected December 12, 2026, on the existing Intel Mac, Ubuntu Docker build host and QNX OS 8.0.0 x86_64 guest. The QEMU 6.2.0 TCG guest used one vCPU and 512 MiB RAM. The QNX SDP compiler reported GCC 12.2.0.

- [`guest/`](guest/) is the final validation run. The [build log](guest/build-log.txt), [guest transcript](guest/guest-log.txt), [QEMU invocation](guest/qemu.txt) and [manifest](guest/results/comparison/manifest.txt) record commands and configuration. The [comparison directory](guest/results/comparison/) contains the two raw CSVs, JSON and text summaries, CLI exits and worker output. [Offline comparison](guest/report.html)
- [`guest-initial/`](guest-initial/) retains the first completed v1 guest run, before the final verification pass. It is a separate capture with the same requested settings. [Offline comparison](guest-initial/report.html)
- [CSV reconciliation](csv-json-verification.txt) records the independent cross-check of both guest pairs. Each used 200 scheduled releases, a 10 ms period, a 1 ms budget and one bounded worker in the loaded condition. The idle and loaded runs in both pairs returned exit 1. The harnesses returned exit 0 after collecting complete captures.
- [Historical `p10-02` demo report](historical-p10-02.html) was generated from the earlier [matrix](../qnx-qemu-matrix-001/README.md). Its labeled charts use the original captures. [Integrity check](historical-integrity.txt)
- [Host tests](host-tests.txt), [Linux Docker tests](linux-tests.txt) and [host sanitizer tests](sanitizers.txt) are separate from the guest run. The [size comparison](baseline-size.txt) and [processing benchmark](performance.txt) use a matched baseline. The processing benchmark is a synthetic fixture.

The short guest pairs exercise the updated CLI and export pipeline. Treat the timing values as observations from this emulated setup. See the [engineering report](../../docs/engineering-validation.md) for commands and limitations.
