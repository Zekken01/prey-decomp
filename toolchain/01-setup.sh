#!/bin/bash
# Run as root inside the `prey-decomp` WSL distro (Ubuntu 18.04).
# Installs host build tools and fetches Apple's GCC sources.
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive

dpkg --add-architecture i386
apt-get update -q
apt-get install -y -q --no-install-recommends \
    build-essential gcc-4.8 g++-4.8 gcc-4.8-multilib g++-4.8-multilib \
    bison flex texinfo gawk git ca-certificates curl patch file \
    libc6-dev-i386 zlib1g-dev

# gcc-4.8 -m32 does not search the multiarch dir for kernel headers; the x86
# asm headers are bi-arch, so one link serves both.
[ -e /usr/include/asm ] || ln -s x86_64-linux-gnu/asm /usr/include/asm

mkdir -p /opt/src /opt/build /opt/applegcc
cd /opt/src
if [ ! -d gcc ]; then
    git clone https://github.com/apple-oss-distributions/gcc.git gcc
fi
cd gcc
git tag | grep -E '^gcc-53[0-9]{2}' | sort -V | tr '\n' ' '
echo
