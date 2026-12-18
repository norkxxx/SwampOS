"""Start a private diskless VM. Exercise its emulated NIC against the local NAT gateway."""
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

NAME = "SwampOS-Guest-Net"
ISO = Path("build/Farkuad-Live.iso").resolve(strict=True)
OUT = Path(sys.argv[1]).resolve(strict=True)


def vbox(*args, check=True):
    return subprocess.run(["VBoxManage", *args], check=check, timeout=40,
                          stdout=subprocess.PIPE, text=True).stdout


def exercise(pipe):
    history = bytearray()

    def wait(marker, offset, boot=False):
        deadline = time.monotonic() + (80 if boot else 25)
        key_at = time.monotonic() + 1
        while marker not in history[offset:]:
            now = time.monotonic()
            if now > deadline:
                raise TimeoutError((marker, history[-400:]))
            if boot and now >= key_at and b"BOOT_OK" not in history:
                vbox("controlvm", NAME, "keyboardputscancode", "31", "b1")
                key_at = now + .8
            try:
                block = pipe.recv(4096)
            except TimeoutError:
                continue
            if not block:
                raise EOFError("Guest UART closed")
            history.extend(block)
            if b"KERNEL_TRAP" in history:
                raise RuntimeError(history[-400:])

    def command(line, expected):
        offset = len(history)
        # Leave space for the 16550 FIFO when headless scheduling is slow.
        for value in (line + "\n").encode():
            pipe.sendall(bytes([value]))
            time.sleep(.025)
        wait(b"swamp> ", offset)
        data = history[offset:].decode(errors="replace").strip()
        print(data, flush=True)
        if expected not in data:
            raise RuntimeError((line, expected))

    try:
        wait(b"swamp> ", 0, boot=True)
        if b"BOOT_OK" not in history or b"STORAGE_TEST_OK" not in history:
            raise RuntimeError("Missing kernel boot markers")
        command("", "")
        command("version", "Awakens")
        command("net-vbox on", "profile enabled")
        command("ipconfig", "82540EM IPv4 10.0.2.15")
        command("ping 10.0.2.2", "ICMP reply from 10.0.2.2")
        command("vpn-lock on", "Direct traffic blocked")
        command("ipconfig", "NETLAB_UNAVAILABLE")
        command("vpn-lock off", "VPN lock OFF")
        command("netstat", "flows=0")
        print("PASS: EFI optical boot, Intel 82540EM DHCP, local gateway and VPN lock")
    finally:
        (OUT / "serial.log").write_bytes(history)


with tempfile.TemporaryDirectory() as work:
    os.environ["VBOX_USER_HOME"] = work + "/config"
    uart = work + "/serial"
    vbox("createvm", "--name", NAME, "--ostype", "Other_64", "--basefolder", work, "--register")
    try:
        vbox("modifyvm", NAME, "--memory", "1024", "--vram", "128", "--firmware", "efi64",
             "--graphicscontroller", "vboxsvga", "--boot1", "dvd", "--boot2", "none",
             "--boot3", "none", "--boot4", "none", "--nic1", "nat", "--nictype1", "82540EM",
             "--cableconnected1", "on", "--uart1", "0x3f8", "4", "--uartmode1", "server", uart)
        vbox("storagectl", NAME, "--name", "SATA", "--add", "sata", "--controller", "IntelAhci")
        vbox("storageattach", NAME, "--storagectl", "SATA", "--port", "0", "--device", "0",
             "--type", "dvddrive", "--medium", str(ISO))
        (OUT / "machine.txt").write_text(vbox("showvminfo", NAME, "--machinereadable"))
        vbox("startvm", NAME, "--type", "headless")
        with socket.socket(socket.AF_UNIX) as pipe:
            pipe.settimeout(.15)
            pipe.connect(uart)
            exercise(pipe)
    finally:
        vbox("controlvm", NAME, "screenshotpng", str(OUT / "screen.png"), check=False)
        vbox("controlvm", NAME, "poweroff", check=False)
        vbox("unregistervm", NAME, check=False)
