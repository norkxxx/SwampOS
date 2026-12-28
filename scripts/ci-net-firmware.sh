#!/bin/bash
# Stage Ubuntu's signed OVMF 2025.11 line for disposable Live network guests.
# Read only a separate APT index and extract the firmware as an unprivileged user.
set -euo pipefail
target=$(mktemp -d "$RUNNER_TEMP/swamp-ovmf.XXXXXX")
cd "$target"
mkdir -p lists/partial
cat > firmware.list <<'APT'
deb [signed-by=/usr/share/keyrings/ubuntu-archive-keyring.gpg] https://archive.ubuntu.com/ubuntu resolute main
deb [signed-by=/usr/share/keyrings/ubuntu-archive-keyring.gpg] https://archive.ubuntu.com/ubuntu resolute-updates main
APT
isolated=(-o "Dir::Etc::sourcelist=$target/firmware.list" -o Dir::Etc::sourceparts=-
          -o "Dir::State::lists=$target/lists" -o Dir::Cache::pkgcache=
          -o Dir::Cache::srcpkgcache= -o Acquire::Languages=none -o Acquire::Retries=3
          -o Acquire::https::Timeout=25)
apt-get "${isolated[@]}" update --error-on=any
apt-get "${isolated[@]}" download ovmf-generic
package=(ovmf-generic_*.deb)
test "${#package[@]}" = 1
version=$(dpkg-deb -f "${package[0]}" Version)
case "$version" in
  2025.11-*) echo "Network guest firmware $version" ;;
  *) echo "Review firmware change before use: $version" >&2; exit 1 ;;
esac
dpkg-deb -x "${package[0]}" extracted
fw=$(dirname "$(find "$target/extracted" -name OVMF_CODE_4M.secboot.fd -print -quit)")
test -r "$fw/OVMF_CODE_4M.secboot.fd" && test -r "$fw/OVMF_VARS_4M.fd"
sha256sum "$fw/OVMF_CODE_4M.secboot.fd" "$fw/OVMF_VARS_4M.fd"
echo "SWAMP_NET_FIRMWARE=$fw" >> "$GITHUB_ENV"
