"""Use real libslirp DHCP/ARP/TCP and an ordinary host echo socket on loopback."""
import argparse
import fcntl
import struct
import os
from live_session import login
from pathlib import Path
import select
import socket
import subprocess
import tempfile
import threading
import time
from ovmf_config import drives

def serve(sock,received,stop):
    sock.settimeout(.25)
    while not stop.is_set():
        try:
            conn,_=sock.accept()
        except TimeoutError:
            continue
        with conn:
            conn.settimeout(.25)
            while not stop.is_set():
                try:
                    chunk=conn.recv(1024)
                except TimeoutError:
                    continue
                if not chunk:break
                received.extend(chunk)
                conn.sendall(chunk)

def enable_loopback():
    if [line.split(':')[0].strip() for line in Path('/proc/net/dev').read_text().splitlines()[2:]]!=['lo']:
        raise SystemExit('Run inside a fresh network namespace with only loopback.')
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as ctl:
        flags=fcntl.ioctl(ctl,0x8913,struct.pack('16sH22x',b'lo',0))  # SIOCGIFFLAGS
        up=struct.unpack_from('H',flags,16)[0]|1
        fcntl.ioctl(ctl,0x8914,struct.pack('16sH22x',b'lo',up))  # SIOCSIFFLAGS


def datagram_echo(sock, stop):
    sock.settimeout(.25)
    while not stop.is_set():
        try:
            packet, address = sock.recvfrom(1024)
        except TimeoutError:
            continue
        sock.sendto(packet, address)


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--desktop',action='store_true')
    desktop=parser.parse_args().desktop
    enable_loopback()
    with tempfile.TemporaryDirectory() as tmp,socket.socket() as sock,socket.socket(type=socket.SOCK_DGRAM) as udp:
        sock.bind(('127.0.0.1',7));sock.listen(1)
        received=bytearray();stop=threading.Event()
        thread=threading.Thread(target=serve,args=(sock,received,stop),daemon=True)
        thread.start()
        udp.bind(("127.0.0.1",7))
        udp_thread=threading.Thread(target=datagram_echo,args=(udp,stop),daemon=True)
        udp_thread.start()
        args=['qemu-system-x86_64','-machine','q35,smm=on','-cpu','qemu64','-m','256M',
              '-drive','if=ide,media=cdrom,readonly=on,file=build/Farkuad-Live.iso',
              *drives(str(Path(tmp,'vars.fd')),explicit_secure_boot=True),
              '-fw_cfg','name=opt/swamp/netlab,string=1',
              '-netdev','user,id=n',
              '-device','virtio-net-pci,netdev=n,disable-modern=on,romfile=',
              '-display','gtk' if desktop else 'none','-monitor','none','-no-reboot']
        try:
            if desktop:
                print("Kernel: net-tcp 10.0.2.2 hello-swamp")
                for proto in ("udp","tcp"):
                    print(f"net-allow /bin/net-{proto} {proto} 10.0.2.2 7")
                    print(f"net-run /bin/net-{proto} hello-swamp")
                print("net-status",flush=True)
                subprocess.run(args,check=True)
                return
            with subprocess.Popen(args+['-serial','stdio'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as proc:
                log=bytearray()
                def until(marker,start=0):
                    deadline=time.monotonic()+50
                    while marker not in log[start:]:
                        if proc.poll() is not None or time.monotonic()>=deadline:
                            raise RuntimeError('missing '+repr(marker))
                        if select.select([proc.stdout],[],[],.2)[0]:
                            log.extend(os.read(proc.stdout.fileno(),4096))
                try:
                    login(proc,log,until,root=False)
                    proc.stdin.write(b'net-tcp 10.0.2.2 hello-swamp\n');proc.stdin.flush()
                    until(b'TCP echo: hello-swamp')
                    assert bytes(received)==b'hello-swamp'
                    print('PASS: real libslirp lease and TCP stream to loopback echo server')
                finally:
                    proc.kill();proc.wait()
                    Path('build/network-slirp.log').write_bytes(log)
        finally:
            stop.set()
            thread.join(2)
            udp_thread.join(2)
if __name__=='__main__':
    main()
