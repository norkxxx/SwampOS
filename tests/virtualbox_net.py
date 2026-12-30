"""Start a private diskless VM. Exercise its emulated NIC against the local NAT gateway."""
import os
from hashlib import sha256
import struct
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer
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


def package_samples():
    # Build small genuine inputs for the private NAT server. No third-party downloads.
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        def run(*cmd, **kw):
            subprocess.run(cmd, check=True, cwd=work, **kw)
        (root/"app/DEBIAN").mkdir(parents=True)
        (root/"app/DEBIAN/control").write_text(
            "Package: swamp-demo\nVersion: 1.0\nArchitecture: all\n"
            "Maintainer: Test <test@example.invalid>\nDescription: Guest inspection\n")
        (root/"app/readme").write_text("SwampOS-guest-package")
        run("dpkg-deb", "--root-owner-group", "-Zgzip", "--build", "app", "sample.deb")
        code = b".text\n.globl _start\n_start:\n xorl %eax,%eax\n ret\n"
        run("as", "--64", "-o", "start.o", input=code)
        run("ld", "-m", "i386pep", "-s", "-e", "_start", "start.o", "-o", "sample.exe")
        run("clang", "-target", "x86_64-apple-macos11", "-c", "-x", "assembler",
            "-o", "sample.o", "-", input=code)
        files = {"/"+p.name:p.read_bytes() for p in root.glob("sample.*")}
        assert len(files)==3 and max(map(len,files.values()))<=8192
        return files


class LocalHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != "/test" and self.path not in self.server.samples:
            self.send_error(404)
            return
        body = self.server.samples.get(self.path, b"SwampOS-VBox-HTTP")
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


def trace_summary(trace):
    # The disposable guest talks only to the local NAT gateway. Keep the
    # diagnostic summary limited to headers, never upload the packet capture.
    if not trace.exists():
        return
    with trace.open("rb") as f:
        header = f.read(24)
        if len(header) < 24:
            return
        endian = "<" if header[0] in (0xd4, 0x4d) else ">"
        while len(rec := f.read(16)) == 16:
            n = struct.unpack_from(endian+"I", rec, 8)[0]
            if n>65536:
                break
            b = f.read(n)
            if len(b)<42:
                continue
            if b[12:14] == b"\x08\x06":
                print("ARP", b[21], socket.inet_ntoa(b[28:32]), socket.inet_ntoa(b[38:42]))
            elif b[12:14] == b"\x08\x00" and b[23] == 17 and len(b) >= 285:
                print("DHCP", b[42], b[46:50].hex(), b[282:285].hex(), socket.inet_ntoa(b[58:62]))
            elif b[12:14] == b"\x08\x00":
                print("IPv4", b[23], socket.inet_ntoa(b[26:30]), socket.inet_ntoa(b[30:34]),
                      "len", len(b), "ICMP", (b[34], b[38:42].hex()) if b[23]==1 else "-",
                      "TCP flags", hex(b[47]) if b[23]==6 and len(b)>=54 else "-")


def exercise(pipe, port):
    history = bytearray()

    def wait(marker, offset, boot=False):
        deadline = time.monotonic() + (80 if boot else 25)
        key_at = time.monotonic() + 1
        while marker not in history[offset:]:
            now = time.monotonic()
            if now > deadline:
                print("VirtualBox CPU state on time-out",
                      vbox("debugvm", NAME, "getregisters", "cs", "rip", "rflags", "cr3", check=False),
                      flush=True)
                raise TimeoutError((marker, history[-400:]))
            if boot and now >= key_at and b"SwampOS" not in history and b"_TEST_OK" not in history and b"BOOT_OK" not in history:
                vbox("controlvm", NAME, "keyboardputscancode", "31", "b1")
                key_at = now + 2.5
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
        if line=="swp exec /pkg/spin.elf":
            command("ticks", "\n")
        started = time.monotonic()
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
        if line=="swp exec /pkg/spin.elf":
            print("VirtualBox watchdog recovery in %.3fs" % (time.monotonic()-started), flush=True)
            command("ticks", "\n")

    try:
        wait(b"login: ", 0, boot=True)
        if b"BOOT_OK" not in history or b"STORAGE_TEST_OK" not in history:
            raise RuntimeError("Missing kernel boot markers")
        # The PS/2 queue can drain after the UART console is already ready.
        # Release N and discard any BIOS keystrokes before the first command.
        vbox("controlvm", NAME, "keyboardputscancode", "b1")
        time.sleep(2)
        vbox("controlvm", NAME, "screenshotpng", str(OUT / "login.png"))
        def keyboard(scancodes, marker):
            offset = len(history)
            for code in scancodes:
                vbox("controlvm", NAME, "keyboardputscancode", "%02x" % code, "%02x" % (code + 128))
                time.sleep(.08)
            wait(marker, offset)
        # Clear any residual menu keystrokes, then authenticate on the PS/2 keyboard.
        keyboard([1], b"login: ")
        keyboard([31,17,30,50,25,28], b"Password: ")
        keyboard([25,30,31,31,17,24,19,32,28], b"swamp> ")
        command("whoami", "\nswamp\n")
        command("net-vbox on", "Permission denied")
        command("display", "UEFI GOP")
        time.sleep(.4)
        vbox("controlvm", NAME, "screenshotpng", str(OUT / "desktop.png"))
        offset = len(history)
        pipe.sendall(b"su\n")
        wait(b"Password: ", offset)
        offset = len(history)
        for value in b"password\n":
            pipe.sendall(bytes([value]))
            time.sleep(.03)
        wait(b"root@swamp> ", offset)
        assert b"password" not in history
        command("id", "uid=0(root)")
        for attempt in range(3):
            command("", "")
            try:
                command("version", "0.20.0-dev.43.2 Awakens")
                break
            except RuntimeError:
                if attempt==2:
                    raise
                time.sleep(1)
        command("net-vbox on", "profile enabled")
        command("ipconfig", "82540EM IPv4 10.0.2.15")
        command(f"net-allow /bin/http tcp 10.0.2.2 {port}", "Endpoint granted")
        command("wget /test vbox.txt", "client slot=")
        deadline = time.monotonic()+26
        while b"/bin/http saved bytes=" not in history:
            command("net-status", "flows=")
            if b"/bin/http failed" in history or time.monotonic()>deadline:
                raise RuntimeError("HTTP download did not complete")
            time.sleep(.25)
        command("ramcat vbox.txt", "SwampOS-VBox-HTTP")
        for name, fmt in (("sample.deb","DEB"),("sample.exe","PE32+"),("sample.o","Mach-O 64")):
            command(f"wget /{name} {name}", "client slot=")
            deadline = time.monotonic()+26
            while True:
                offset = len(history)
                command("ramls", "vbox.txt")
                if (name+"  ").encode() in history[offset:]:
                    break
                if time.monotonic()>deadline:
                    raise RuntimeError("Package fetch failed: "+name)
                time.sleep(.25)
            command("swp inspect "+name, fmt)
            command("swp extract "+name+" 1 "+name+".bin", "Extracted to RAM.")
        command("ramcat sample.deb.bin", "SwampOS-guest-package")
        print("PASS: native guest imported DEB gzip, PE32+ and Mach-O object from local HTTP")
        command("swp stage sample.deb demo", "Unpacked to RAM. No code ran.")
        command("swp status", "Last RAM stage: demo  files 1")
        command("ramcat demo/readme", "SwampOS-guest-package")
        command("swp stage sample.deb demo", "Choose a new RAM directory.")
        command("swp undo demo", "Removed unchanged RAM tree.")
        command("ramcat demo/readme", "File not found")
        command("swp status", "No staged directory with undo.")
        command("swp stage sample.deb demo", "Unpacked to RAM.")
        command("ramappend demo/readme edited", "OK")
        command("swp undo demo", "Files changed. Keeping the entire directory.")
        command("ramcat demo/readme", "SwampOS-guest-packageedited")
        print("PASS: DEB stage, collision refusal, rollback and edited file protection")
        from catalog_guest import exercise
        exercise(command)
        command("vpn-dns required", "No tunnel, DNS blocked")
        command("nslookup swamp.test", "DNS blocked by policy")
        command("ping 10.0.2.2", "ICMP reply from 10.0.2.2")
        command("vpn-dns direct", "DNS direct.")
        command("vpn-lock on", "Direct traffic blocked")
        command("ipconfig", "NETLAB_UNAVAILABLE")
        command("vpn-lock off", "VPN lock OFF")
        command("netstat", "flows=0")
        command("settings", "swamp>")
        for key in b"vl\nv\x1b":
            pipe.sendall(bytes([key]))
            time.sleep(.12)
        command("vpn-dns", "DNS requires VPN")
        command("vpn-dns direct", "DNS direct.")
        print("PASS: elevated keyboard change through Settings / Network")
        def edit(keys, capture=False):
            command("settings", "swamp>")
            for key in b"vje"+keys:
                pipe.sendall(bytes([key]))
                time.sleep(.12)
            if capture:
                time.sleep(.5)
                vbox("controlvm", NAME, "screenshotpng", str(OUT / "endpoint.png"))
            for key in b"\x1bv\x1b":
                pipe.sendall(bytes([key]))
                time.sleep(.12)
        edit(b"10.0.2.2 4242\n", True)
        command("net-show /bin/net-udp", "udp 10.0.2.2 4242")
        edit(b"r")
        command("net-show /bin/net-udp", "Network denied")
        print("PASS: Settings endpoint applied and revoked on the mounted UDP executable")
        command("exit", "Returned to swamp")
        command("id", "uid=1000(swamp)")
        command("settings", "swamp>")
        def capture(tag, keys=b""):
            for key in keys:
                pipe.sendall(bytes([key]))
                time.sleep(.08)
            time.sleep(.6)
            vbox("controlvm", NAME, "screenshotpng", str(OUT / (tag + ".png")))
        capture("appearance")
        capture("network", b"vl\n")
        capture("compact", b"v2[")
        pipe.sendall(b"\x1b")
        command("vpn-dns", "DNS direct.")
        print("PASS: unprivileged Settings left DNS unchanged")
        command("display", "scale=75%")
        capture("editor", b"\t"+"int main() { return 0; }".encode())
        capture("calculator", b"\t19*23\n")
        capture("files", b"\t"*2)
        capture("packages", b"\tj\n")
        capture("quick", b"\x1b"+b"\t"*7)
        capture("studio", b"t")
        capture("studio-save", b"S")
        pipe.sendall(b"\x1b")
        command("ramls", "studio.swpaint")
        print("PASS: Paint Studio opened with lowercase t and saved its layered project")
        offset = len(history)
        for key in b"lock\n":
            pipe.sendall(bytes([key]))
            time.sleep(.05)
        wait(b"login: ", offset)
        capture("locked")
        print("PASS: Settings at 100%, Ultraviolet at 75%, display query and session lock")
        print("PASS: PS/2 login, UART su, exit, EFI optical boot, Intel 82540EM DHCP, local gateway and VPN lock")
    finally:
        (OUT / "serial.log").write_bytes(history)


(OUT / "iso.sha256").write_text(sha256(ISO.read_bytes()).hexdigest()+"  Farkuad-Live.iso\n")
with tempfile.TemporaryDirectory() as work, HTTPServer(("127.0.0.1",0),LocalHandler) as server:
    server.samples=package_samples()
    threading.Thread(target=server.serve_forever,daemon=True).start()
    trace = Path(work)/"nic.pcap"
    os.environ["VBOX_USER_HOME"] = work + "/config"
    uart = work + "/serial"
    vbox("createvm", "--name", NAME, "--ostype", "Other_64", "--basefolder", work, "--register")
    try:
        vbox("modifyvm", NAME, "--memory", "1024", "--vram", "128", "--firmware", "efi64",
             "--graphicscontroller", "vboxsvga", "--boot1", "dvd", "--boot2", "none",
             "--boot3", "none", "--boot4", "none", "--nic1", "nat", "--nictype1", "82540EM",
             "--nat-localhostreachable1", "on", "--nictrace1", "on", "--nictracefile1", str(trace),
             "--cableconnected1", "on", "--uart1", "0x3f8", "4", "--uartmode1", "server", uart)
        vbox("storagectl", NAME, "--name", "SATA", "--add", "sata", "--controller", "IntelAhci")
        vbox("storageattach", NAME, "--storagectl", "SATA", "--port", "0", "--device", "0",
             "--type", "dvddrive", "--medium", str(ISO))
        (OUT / "machine.txt").write_text(vbox("showvminfo", NAME, "--machinereadable"))
        vbox("startvm", NAME, "--type", "headless")
        with socket.socket(socket.AF_UNIX) as pipe:
            pipe.settimeout(.15)
            pipe.connect(uart)
            exercise(pipe, server.server_port)
    finally:
        vbox("controlvm", NAME, "screenshotpng", str(OUT / "screen.png"), check=False)
        vbox("controlvm", NAME, "poweroff", check=False)
        vbox("unregistervm", NAME, check=False)
        server.shutdown()
        trace_summary(trace)
