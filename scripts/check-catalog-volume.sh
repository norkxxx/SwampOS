#!/bin/sh
# Host test of an assembled Live volume. Run at repository root.
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
gcc -DFOREIGN_HOST -Wall -Wextra -Werror -O1 -fsanitize=undefined -fno-sanitize-recover=all \
  -Ithird_party/monocypher/src tests/catalog_volume.c kernel/block.c kernel/ext4.c kernel/elf.c \
  kernel/depot.c kernel/swp_verify.c kernel/pkg_format.c kernel/pkg_stage.c kernel/unpack.c \
  kernel/foreign_loader.c kernel/foreign_vm.c filesystem/ramfs/ramfs.c \
  third_party/monocypher/src/monocypher.c third_party/monocypher/src/optional/monocypher-ed25519.c \
  third_party/sha-2/sha-256.c -o "$tmp/check"
"$tmp/check" "$1"
