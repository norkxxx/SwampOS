#!/usr/bin/env bash
# Register the extracted machine in a fresh registry and boot it as shipped.
set -eu
settings=$(realpath "${1:?supply the extracted Build 41 .vbox file}")
out=$(realpath "${2:?supply an existing evidence directory}")
session=$(mktemp -d)
export VBOX_USER_HOME="$session/config"
mkdir -p "$VBOX_USER_HOME"
vm=SwampOS-Build41-Live
VBoxManage registervm "$settings"
cleanup() {
    VBoxManage controlvm "$vm" poweroff 2>/dev/null || true
    local log="$(dirname "$settings")/Logs/VBox.log"
    if test -f "$log"; then cp "$log" "$out/VBox.log"; fi
    VBoxManage unregistervm "$vm" >/dev/null 2>&1 || true
    rm -rf "$session"
}
trap cleanup EXIT
VBoxManage showvminfo "$vm" --machinereadable > "$out/machine.txt"
VBoxManage startvm "$vm" --type headless
for (( i=0; i<25; i++ )); do
    sleep 4
    # EFI may not have selected a video mode on the first poll.
    if ! VBoxManage controlvm "$vm" screenshotpng "$out/screen.png" 2>"$out/capture-error.txt"; then continue; fi
    tesseract "$out/screen.png" "$out/screen" 2>/dev/null
    # These strings are drawn by SwampOS after the firmware handoff.
    if grep -Eiq 'GUARD.PAGE.PASS|STORAGE.TEST' "$out/screen.txt" &&
       grep -Eiq 'SECURITY.HAS.LA|[0O]VERLORD.TEST' "$out/screen.txt"; then
        cat "$out/screen.txt"
        echo "PASS: packaged VirtualBox VM reached the Build 41 desktop"
        exit 0
    fi
done
if test -f "$out/screen.txt"; then cat "$out/screen.txt" >&2; else cat "$out/capture-error.txt" >&2; fi
echo "Desktop markers missing from the VirtualBox framebuffer" >&2
exit 1
