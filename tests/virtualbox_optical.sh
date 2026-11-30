#!/usr/bin/env bash
# Boot an isolated, diskless VM. Keep the screenshot, serial output and VBox log.
set -eu
iso=$(realpath "${1:?supply a Live ISO}")
out=$(realpath "${2:?supply an existing evidence directory}")
session=$(mktemp -d)
export VBOX_USER_HOME="$session/config"
vm=SwampOS-Build41-Live
VBoxManage createvm --name "$vm" --ostype Other_64 --basefolder "$session" --register
cleanup() {
    VBoxManage controlvm "$vm" screenshotpng "$out/screen.png" 2>/dev/null || true
    if test -f "$out/screen.png" && command -v tesseract >/dev/null; then
        tesseract "$out/screen.png" stdout 2>/dev/null || true
    fi
    VBoxManage controlvm "$vm" poweroff 2>/dev/null || true
    if test -f "$session/relocated/$vm/Logs/VBox.log"; then
        cp "$session/relocated/$vm/Logs/VBox.log" "$out/VBox.log"
        grep -iE 'efi:|boot from|vboxerr|guru meditation' "$out/VBox.log" | tail -45 || true
    fi
    VBoxManage unregistervm "$vm" --delete >/dev/null 2>&1 || true
    rm -rf "$session"
}
trap cleanup EXIT
VBoxManage modifyvm "$vm" --firmware efi64 --memory 1024 --vram 128 --graphicscontroller vboxsvga --cpus 1 --nic1 none --mouse ps2 --boot1 dvd --boot2 none --boot3 none --boot4 none
VBoxManage storagectl "$vm" --name SATA --add sata --controller IntelAhci --portcount 1
# Place the ISO beside the native settings file so the optical attachment is relative.
local_iso="$session/$vm/$(basename "$iso")"
cp "$iso" "$local_iso"
VBoxManage storageattach "$vm" --storagectl SATA --port 0 --device 0 --type dvddrive --medium "$local_iso"
VBoxManage unregistervm "$vm"
mkdir "$session/relocated"
mv "$session/$vm" "$session/relocated/"
relocated="$session/relocated/$vm"
settings="$relocated/$vm.vbox"
python3 - "$settings" "$local_iso" <<'PY'
from pathlib import Path
import base64, sys, xml.etree.ElementTree as ET
settings, iso = map(Path, sys.argv[1:])
data = settings.read_bytes()
root = ET.fromstring(data)
images = root.findall('.//{*}DVDImages/{*}Image')
assert len(images) == 1 and images[0].get('location') == iso.name
assert len(root.findall('.//{*}AttachedDevice')) == 1
print("PORTABLE_VBOX_B64=" + base64.b64encode(data).decode("ascii"))
PY
VBoxManage registervm "$settings"
VBoxManage showvminfo "$vm" --machinereadable > "$out/portable-machine.txt"
# Add a test-only COM1 sink after registering the relocated settings.
VBoxManage modifyvm "$vm" --uart1 0x3f8 4 --uartmode1 file "$out/serial.log"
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
