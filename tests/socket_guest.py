"""Ring-3 application transport and revocation tests on a loopback-only host."""
import argparse
import os
from live_session import login
from pathlib import Path
import select
import socket
import subprocess
import tempfile
import threading
import time

from network_slirp import enable_loopback
from ovmf_config import drives


def exercise(proc, log, received, seen, release, waiting, live):
    def wait(marker, offset=0):
        deadline = time.monotonic() + 50
        while marker not in log[offset:]:
            if proc.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError(f"missing {marker!r}, tail: {log[-400:]!r}")
            if select.select([proc.stdout], [], [], .1)[0]:
                part = os.read(proc.stdout.fileno(), 4096)
                if not part:
                    raise RuntimeError("guest exited")
                log.extend(part)
                if b"KERNEL_TRAP" in log or b"_FAIL" in log:
                    raise RuntimeError(f"guest failed: {log[-300:]!r}")

    def command(line, expected=""):
        start = len(log)
        proc.stdin.write(line.encode()+b"\n")
        proc.stdin.flush()
        wait(b"swamp> ", start)
        result = log[start:].decode(errors="replace").replace("\r", "")
        if expected not in result:
            raise AssertionError((line, expected, result))
        return result

    def status(*required):
        deadline = time.monotonic() + 12
        while True:
            result = command("net-status")
            if all(word in result for word in required):
                return result
            if time.monotonic() > deadline:
                raise AssertionError((required, result))
            time.sleep(.15)

    if live: login(proc, log, wait)
    else: wait(b"swamp> ")
    assert b"BOOT_OK" in log and b"STORAGE_TEST_OK" in log
    udp, tcp = "/bin/net-udp", "/bin/net-tcp"
    grant_udp = f"net-allow {udp} udp 10.0.2.2 4242"
    grant_tcp = f"net-allow {tcp} tcp 10.0.2.2 4243"
    command(f"net-run {udp} denied", "client slot=")
    status(f"{udp} denied")
    assert not received
    command("ipconfig", "IPv4 10.0.2.15 mask 255.255.255.0 gateway 10.0.2.2")
    command("ping 10.0.2.2", "ICMP reply from 10.0.2.2")
    command("netstat", "flows=0")
    command("net-off", "Network stopped")
    command("ipconfig", "NETLAB_UNAVAILABLE")
    command("net-on", "Network enabled")
    print("PASS: IPv4 configuration and ICMP gateway round trip")
    command(grant_tcp, "Endpoint granted")
    command(f"net-run {tcp} first", "client slot=")
    status(f"{tcp} completed reply=TCP:FIRST", f"{udp} denied")
    assert received == [b"first"], received
    print("PASS: ring-3 default deny, independent TCP request, transformed reply and close")
    command(grant_udp, "Endpoint granted")
    command(f"net-show {udp}", "udp 10.0.2.2 4242")
    command(f"net-run {udp} pending", "client slot=")
    assert seen.wait(4), "first UDP datagram did not arrive"
    command(f"net-run {tcp} second", "client slot=")
    status(f"{udp} waiting", f"{tcp} waiting", "flows=2 peak=2 leases=1")
    command(f"guard-set {udp} 0", "policy updated")
    command(f"guard-reset {udp}", "policy updated")
    command(f"net-show {udp}", "Network denied")
    status(f"{udp} revoked", f"{tcp} completed reply=TCP:SECOND")
    assert received.count(b"second") == 1
    print("PASS: both processes resident, cancel active UDP while concurrent TCP completes")
    command(grant_udp, "Endpoint granted")
    command(f"net-run {udp} hold", "client slot=")
    status(f"{udp} waiting")
    command(f"net-run {tcp} cancel", "client slot=")
    status(f"{tcp} waiting", "flows=2")
    command(f"net-run {udp} excess", "slots full")
    command(f"net-revoke {tcp}", "Endpoint revoked")
    release.set()
    status(f"{tcp} revoked", f"{udp} completed reply=released")
    command(f"net-run {tcp} forbidden", "client slot=")
    status(f"{tcp} denied")
    assert b"forbidden" not in received
    print("PASS: revoke concurrent TCP, active UDP receives original response without a restart")
    command(grant_tcp, "Endpoint granted")
    stream = "/bin/net-stream"
    command(f"net-allow {stream} tcp 10.0.2.2 4243", "Endpoint granted")
    command(f"net-run {stream} long", "client slot=")
    assert waiting.wait(5), "stream request missing"
    command(f"net-run {tcp} paired", "client slot=")
    status("peak=2 leases=1", f"{tcp} completed reply=TCP:PAIRED",
           f"{stream} completed bytes=16384 reply=STREAM:")
    assert b"long" in received and b"paired" in received
    print("PASS: concurrent TCP, same peer, shared DHCP lease, 16384-byte stream in 193-byte reads")
    command("net-allow /bin/http tcp 10.0.2.2 4243", "Endpoint granted")
    command("http-get /about", "client slot=")
    status("/bin/http completed bytes=", "reply=HTTP/1.0 200 OK", "SWAMP-HTTP")
    request = b"GET /about HTTP/1.0\r\nHost: 10.0.2.2:4243\r\nConnection: close\r\n\r\n"
    assert request in received, received
    print("PASS: native ring-3 HTTP GET, Host header, response and EOF")
    command("wget /about result.txt", "client slot=")
    status("/bin/http saved bytes=")
    command("ramcat result.txt", "SWAMP-HTTP")
    command("wget /about result.txt", "client slot=")
    status("/bin/http save-failed errno=17")
    command("wget /short bad.txt", "client slot=")
    status("/bin/http save-failed errno=71")
    command("ramcat bad.txt", "File not found")
    print("PASS: HTTP to RAMFS, no clobber and no truncated files")
    command(f"net-run {udp} packet", "client slot=")
    status(f"{udp} completed reply=UDP:PACKET")
    # Only conventional DNS is denied. Numeric UDP and TCP remain live.
    command("vpn-dns block", "DNS blocked by policy")
    command("net-resolve swamp.test", "DNS blocked by policy")
    command(f"net-allow {udp} udp 10.0.2.3 53", "Grant refused")
    command(f"net-run {udp} numeric", "client slot=")
    status(f"{udp} completed reply=UDP:NUMERIC")
    command(f"net-run {tcp} numeric", "client slot=")
    status(f"{tcp} completed reply=TCP:NUMERIC")
    command("vpn-dns direct", "DNS direct.")
    # Changing a route while active invalidates the previous grant.
    command(f"net-run {udp} pending", "client slot=")
    status(f"{udp} waiting")
    command(f"net-route {udp} required", "No tunnel")
    status(f"{udp} revoked")
    command(grant_udp, "Endpoint granted")
    command(f"net-run {udp} must-not-leak", "client slot=")
    status(f"{udp} denied")
    command(f"net-run {tcp} survivor", "client slot=")
    status(f"{tcp} completed reply=TCP:SURVIVOR")
    command(f"net-route {udp} block", "Route blocked")
    command(grant_udp, "Endpoint granted")
    command(f"net-run {udp} blocked", "client slot=")
    status(f"{udp} denied")
    command(f"net-route {udp} direct", "Direct route")
    command(f"net-show {udp}", "Network denied")
    command(grant_udp, "Endpoint granted")
    command(f"net-run {udp} pending", "client slot=")
    status(f"{udp} waiting")
    command("vpn-lock on", "Direct traffic blocked")
    status(f"{udp} locked errno=13", "flows=0")
    command("net-on", "VPN lock blocks")
    command("ipconfig", "NETLAB_UNAVAILABLE")
    command("nslookup swamp.test", "NETLAB_UNAVAILABLE")
    command("ping 10.0.2.2", "NETLAB_UNAVAILABLE")
    command(f"net-run {tcp} locked", "client slot=")
    status(f"{tcp} denied")
    command("vpn-lock off", "VPN lock OFF")
    assert not {b"must-not-leak", b"blocked", b"locked"}.intersection(received)
    print("PASS: fail-closed per-app routing, unrelated app survives and live global lock blocks direct paths")
    command(f"net-run {udp} pending", "client slot=")
    status(f"{udp} waiting")
    command(f"net-revoke {udp}", "Endpoint revoked")
    command(grant_udp, "Endpoint granted")
    status(f"{udp} revoked")
    command(f"net-run {udp} pending", "client slot=")
    status(f"{udp} waiting")
    command("umount", "unmounted")
    status(f"{udp} revoked")
    if b"LIVE_DESKTOP_READY" in log:
        command("mount-live", "Live EXT4 mounted")
        command(f"net-show {udp}", "Network denied")
        command(f"net-show {tcp}", "Network denied")
        print("PASS: same-volume Live remount discards all endpoint grants")
    else:
        command("storage","No supported EXT4 volume")
    print("PASS: UDP response, direct revoke + regrant and volume detach")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--live", action="store_true")
    parser.add_argument("--e1000", action="store_true")
    options = parser.parse_args()
    live = options.live
    enable_loopback()
    with tempfile.TemporaryDirectory() as tmp, socket.socket() as tcp, socket.socket(type=socket.SOCK_DGRAM) as udp:
        tcp.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        tcp.bind(("127.0.0.1",4243))
        tcp.listen(4)
        udp.bind(("127.0.0.1",4242))
        received = []
        seen, stop, release = threading.Event(), threading.Event(), threading.Event()

        waiting, paired = threading.Event(), threading.Event()

        def respond_tcp(conn):
            with conn:
                conn.settimeout(6)
                msg = bytearray()
                while chunk := conn.recv(1024):
                    msg.extend(chunk)
                received.append(bytes(msg))
                if msg == b"long":
                    waiting.set()
                    if not paired.wait(5):
                        return
                    conn.sendall(b"STREAM:" + b"x" * (16384-7))
                elif msg == b"cancel":
                    release.wait(5)
                elif msg.startswith(b"GET /short "):
                    conn.sendall(b"HTTP/1.0 200 OK\r\nContent-Length: 42\r\n\r\nshort")
                elif msg.startswith(b"GET "):
                    conn.sendall(b"HTTP/1.0 200 OK\r\nContent-Length: 10\r\n\r\nSWAMP-HTTP")
                else:
                    if msg == b"paired":
                        paired.set()
                    conn.sendall(b"TCP:"+msg.upper())

        def respond():
            while not stop.is_set():
                for peer in select.select([udp,tcp],[],[],.1)[0]:
                    if peer is udp:
                        msg, address = udp.recvfrom(1024)
                        received.append(msg)
                        if msg == b"hold":
                            if release.wait(5):
                                udp.sendto(b"released",address)
                        elif msg == b"pending":
                            seen.set()
                        else:
                            udp.sendto(b"UDP:"+msg.upper(),address)
                    else:
                        conn, _ = tcp.accept()
                        threading.Thread(target=respond_tcp, args=(conn,), daemon=True).start()

        thread = threading.Thread(target=respond, daemon=True)
        thread.start()
        args = ["qemu-system-x86_64", "-cpu", "qemu64", "-m", "256M", "-display", "none",
                "-netdev", "user,id=n", "-device", ("e1000,netdev=n,romfile=" if options.e1000 else "virtio-net-pci,netdev=n,disable-modern=on,romfile="),
                "-serial", "stdio", "-monitor", "none", "-no-reboot"]
        if live:
            args += ["-machine", "q35,smm=on", "-drive", "if=ide,media=cdrom,format=raw,readonly=on,file=build/Farkuad-Live.iso",
                     *drives(str(Path(tmp,"vars.fd")),explicit_secure_boot=True),
                     "-fw_cfg", "name=opt/swamp/netlab,string=1"]
        else:
            args += ["-machine","pc","-drive","if=ide,index=0,format=raw,snapshot=on,file=build/SwampOS.img",
                     "-drive","if=ide,index=2,format=raw,snapshot=on,file=build/vault.ext4"]
        log = bytearray()
        with subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as proc:
            try:
                exercise(proc,log,received,seen,release,waiting,live)
            finally:
                proc.kill()
                proc.wait()
                stop.set()
                thread.join(4)
                name = "live" if live else "bios"
                if options.e1000:
                    name += "-e1000"
                Path(f"build/socket-{name}.log").write_bytes(log)


if __name__ == "__main__":
    main()
