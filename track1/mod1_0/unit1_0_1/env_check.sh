#!/usr/bin/env bash
# 1-shot WSL2 environment discovery check for Track 1.
# Run once and record results in progress_tracker.md (Section 2).

set -u

echo "=== OS & Kernel ==="
lsb_release -ds 2>/dev/null || grep PRETTY_NAME /etc/os-release
uname -r

echo "=== CPU ==="
echo "Logical cores: $(nproc)"
lscpu | grep -m1 'Model name'

echo "=== Memory ==="
free -h | head -n2

echo "=== Disk (WSL2 ext4 ~) ==="
df -h ~ | tail -n1

echo "=== Tools ==="
for c in g++ cmake ninja gdb strace readelf clang-tidy cppcheck pytest; do
    if command -v "$c" >/dev/null 2>&1; then
        echo "FOUND: $c -> $($c --version 2>&1 | head -n1)"
    else
        echo "MISSING: $c"
    fi
done

echo "=== /dev/kvm ==="
if [ -e /dev/kvm ]; then
    ls -l /dev/kvm
else
    echo "NOT PRESENT (needed later in Module 1.3/1.4)"
fi
