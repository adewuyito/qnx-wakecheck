# Ubuntu VM proposal — awaiting owner approval

**Superseded as the preferred route:** the owner asked to try the existing Docker installation. See [Docker setup](docker-setup.md). This separate desktop VM remains an unapproved fallback. Its 80 GiB storage allowance applies only to this proposal, not to Docker.

Prepared December 8, 2026. The owner requested a proposal, not installation. Nothing has been downloaded, installed, purchased or accepted for this setup.

## Proposed configuration

- **Hypervisor:** UTM for macOS, free direct download from the official site, not the paid App Store route. Use its Intel x86_64 virtualization path. UTM is not currently installed. [Official macOS installation](https://docs.getutm.app/installation/macos/), [Ubuntu guide](https://docs.getutm.app/guides/ubuntu/).
- **Guest:** Ubuntu **Desktop 22.04.5 LTS amd64**, obtained from [Canonical](https://releases.ubuntu.com/22.04/); verify its ISO against the official SHA256SUMS before booting. Ubuntu Desktop 22.04 is listed in [QNX SDP 8.0 host release notes](https://myqnx.com/developers/docs/relnotes8.0/com.qnx.doc.release_notes/topic/sdp8_rn.html). Review the installed SDP update's notes when licensing it.
- **Resources:** 2 vCPUs, 4096 MiB RAM, 64 GiB growing virtual disk, NAT/shared networking. Host has 8 logical CPUs and 8 GiB RAM; close heavy apps before booting. No host disk repartitioning. Share only the Wakecheck project directory, not the home directory.
- **Storage prerequisite:** host discovery reports only about **17 GiB available**. Do not start a 64 GiB VM here. Provide a chosen external SSD location with at least **80 GiB free**, or free that much local space yourself. This is a planning allowance for the growing VM, ISO, SDK and target artifacts, not a measured SDK size. No files will be deleted automatically.
- **Toolchain:** install QNX Software Center for Linux, then QNX SDP 8.0 using the owner's entitlement. Owner performs myQNX login and accepts/deploys the license personally. No license files or secrets go into this repository.
- **Target:** a minimal headless x86_64 QNX 8.0 image generated with SDP's `mkqnximage`, running in Linux-hosted QEMU. Start with 1 vCPU and modest RAM (512 MiB if supported by the generated image). Record actual configuration. Avoid the much heavier graphical QSTI for this CLI demo.
- **Acceleration:** do not assume nested KVM is available through UTM on this Intel Mac. Check inside Linux. Use QEMU TCG software emulation if necessary, recording the full launch command and CPU model. TCG may be slow; it is sufficient for functionality evidence, not hardware latency conclusions.

## Approval requested

Approve this UTM + Ubuntu Desktop 22.04 amd64 configuration and specify a storage path with at least 80 GiB free. Approval would authorize downloading/installing the free hypervisor and Ubuntu guest plus the listed Linux development packages. It would not authorize spending, accepting QNX terms, publishing, or submission. Those remain separate owner actions.

## Execution after approval

1. Check the chosen volume's free space. Download UTM from its official macOS page and the amd64 ISO plus checksums from Canonical. Verify the checksum. Create the VM with the configuration above through UTM's Virtualize → Linux flow. Install into its new virtual disk only and eject the ISO after installation.
2. In Ubuntu, install the minimal development and QEMU packages:

   ```sh
   sudo apt update
   sudo apt install build-essential openssh-client qemu-system-x86 qemu-utils
   uname -a
   lscpu
   test -r /dev/kvm && test -w /dev/kvm && echo 'KVM usable' || echo 'Use TCG unless KVM access is configured'
   qemu-system-x86_64 --version
   ```

3. Owner: open [Get QNX](https://www.qnx.com/getqnx), sign in/create your myQNX account, request the non-commercial SDP 8.0 entitlement, then accept and deploy your license through myQNX. Install Linux QNX Software Center and SDP 8.0 in Ubuntu. Follow [QNX installation](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/install_host.html). No login is requested until that environment exists. If a command needs a password, use the private secret prompt, never paste it into chat or source.
4. Share/copy this repository into the guest. Source `~/qnx800/qnxsdp-env.sh` (adjust path), capture `qconfig`, `qcc -V`, compiler version and `make qnx` output using the README recipe. First require the tiny smoke sample to build.
5. Inspect the installed image generator's supported options:

   ```sh
   source "$HOME/qnx800/qnxsdp-env.sh"
   mkdir -p "$HOME/wakecheck-qnx-vm"
   cd "$HOME/wakecheck-qnx-vm"
   mkqnximage --help
   mkqnximage --type=qemu --arch=x86_64 --graphics=no
   mkqnximage --options
   mkqnximage --run=-h
   mkqnximage --getip
   ```

   These are documented setup commands, not commands already executed. Resolve memory/CPU/acceleration options against `--help` and the generated configuration before boot; do not assume the defaults match the proposed configuration. If KVM is required by the generated runner but unavailable, use the generated image's documented QEMU command with `-accel tcg` and preserve the exact command. [Image-generator reference](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/m/mkqnximage.html).
6. Deploy and execute `qnx-smoke` on QNX, saving command, QNX version, actual output and exit status. Then deploy Wakecheck, target tests and the harness. Capture idle and load with the same sampling/scheduling settings. Stop expanding scope until this works.

If any license/install/VM step blocks, preserve its exact error and continue only the local portable work. **December 10 gate:** without an actual QNX smoke run by the end of that day, recommend no-go on the current QNX runtime demo plan unless a working licensed host and target can immediately be supplied. The public repo and video must not imply a QNX runtime test occurred.
