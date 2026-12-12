#!/bin/sh
# Run inside the SDK container. Generated images stay under build/.
set -eu
cd /workspace
for name in qnx-smoke qnx-wakecheck wakecheck-load test-timing test-sleep fixture-wakecheck; do
    test -f "build/qnx/$name"
done
guest=build/qnx-guest
if [ "${WAKECHECK_QNX_MATRIX:-0}" = 1 ]; then guest=build/qnx-guest-matrix; fi
if [ "${WAKECHECK_QNX_VALIDATION:-0}" = 1 ]; then guest=build/qnx-guest-v1; fi
mkdir "$guest"
cd "$guest"
mkqnximage --help=brief > options.txt
mkdir -p image/local/snippets
cd image
{
    echo '[type=dir uid=0 gid=0 dperms=0755] home/root/wakecheck'
    for name in qnx-smoke qnx-wakecheck wakecheck-load test-timing test-sleep fixture-wakecheck; do
        printf '[uid=0 gid=0 perms=0755] home/root/wakecheck/%s=/workspace/build/qnx/%s\n' "$name" "$name"
    done
    printf '%s\n' \
        '[uid=0 gid=0 perms=0644] home/root/wakecheck/cli.sh=/workspace/tests/cli.sh' \
        '[uid=0 gid=0 perms=0644] home/root/wakecheck/release_gate.sh=/workspace/tests/release_gate.sh' \
        '[uid=0 gid=0 perms=0644] home/root/wakecheck/qualify.sh=/workspace/examples/release-gate/qualify.sh' \
        '[uid=0 gid=0 perms=0644] home/root/wakecheck/compare.sh=/workspace/scripts/compare.sh' \
        '[uid=0 gid=0 perms=0644] home/root/wakecheck/check.sh=/workspace/scripts/qnx-guest-check.sh'
} > local/snippets/data_files.custom
set -x
mkqnximage --type=qemu --arch=x86_64 --boot-mode=qemu --graphics=no --cpu=1 --ram=512M \
    --ssh-ident=none --noprompt
mkqnximage --options
qemu-img info output/disk-qemu.vmdk
