#!/usr/bin/env bash
# Boot an isolated, diskless VM. Keep the screenshot, serial output and VBox log.
set -eu
iso=$(realpath "${1:?supply a Live ISO}")
out=$(realpath "${2:?supply an existing evidence directory}")
session=$(mktemp -d)
export VBOX_USER_HOME="$session/config"
vm=SwampOS-Optical-Test
VBoxManage createvm --name "$vm" --ostype Other_64 --basefolder "$session" --register
cleanup() {
    VBoxManage controlvm "$vm" screenshotpng "$out/screen.png" 2>/dev/null || true
    if test -f "$out/screen.png" && command -v tesseract >/dev/null; then
        tesseract "$out/screen.png" stdout 2>/dev/null || true
    fi
    VBoxManage controlvm "$vm" poweroff 2>/dev/null || true
    if test -f "$session/$vm/Logs/VBox.log"; then
        cp "$session/$vm/Logs/VBox.log" "$out/VBox.log"
        grep -iE 'efi:|boot from|vboxerr|guru meditation' "$out/VBox.log" | tail -45 || true
    fi
    VBoxManage unregistervm "$vm" --delete >/dev/null 2>&1 || true
    rm -rf "$session"
}
trap cleanup EXIT
VBoxManage modifyvm "$vm" --firmware efi64 --memory 1024 --vram 128 --graphicscontroller vboxsvga --cpus 1 --nic1 none --mouse ps2 --boot1 dvd --boot2 none --boot3 none --boot4 none --uart1 0x3f8 4 --uartmode1 file "$out/serial.log"
VBoxManage storagectl "$vm" --name SATA --add sata --controller IntelAhci --portcount 1
VBoxManage storageattach "$vm" --storagectl SATA --port 0 --device 0 --type dvddrive --medium "$iso"
VBoxManage showvminfo "$vm" --machinereadable > "$out/machine.txt"
VBoxManage startvm "$vm" --type headless
for (( i=0; i<60; i++ )); do
    if grep -q 'LIVE_DESKTOP_READY' "$out/serial.log" 2>/dev/null && grep -q 'BOOT_OK' "$out/serial.log"; then
        grep -E 'LIVE_DESKTOP_READY|SwampOS 0\.20|^BOOT_OK' "$out/serial.log"
        exit 0
    fi
    sleep 2
done
echo "Guest failed to reach desktop and kernel shell in 120 seconds" >&2
exit 1
