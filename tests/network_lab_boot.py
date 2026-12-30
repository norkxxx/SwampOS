"""QEMU guest integration gate. Local TCP socket carries raw Ethernet only; no bridge/NAT."""
import argparse
from network_client_peer import run_client_gates
import os, select, shutil, socket, struct, subprocess, time
from live_session import login
from pathlib import Path
qemu=shutil.which('qemu-system-x86_64')
if not qemu: raise SystemExit('NOT RUN: qemu-system-x86_64 is not installed')
mac=bytes.fromhex('525400123456'); peer=bytes.fromhex('020000000002'); src=bytes([192,0,2,2]); dst=bytes([192,0,2,1])
def csum(b):
    if len(b)%2: b+=b'\0'
    s=sum(struct.unpack('!%dH'%(len(b)//2),b))
    while s>>16: s=(s&65535)+(s>>16)
    return (~s)&65535
def arp(): return b'\xff'*6+peer+b'\x08\x06'+struct.pack('!HHBBH',1,0x800,6,4,1)+peer+src+b'\0'*6+dst+b'\0'*18
def icmp():
    body=struct.pack('!BBHHH',8,0,0,17,1)+b'SwampOS connectivity'
    body=body[:2]+struct.pack('!H',csum(body))+body[4:]
    ip=struct.pack('!BBHHHBBH4s4s',0x45,0,20+len(body),0,0,64,1,0,src,dst)
    ip=ip[:10]+struct.pack('!H',csum(ip))+ip[12:]
    return (mac+peer+b'\x08\x00'+ip+body).ljust(60,b'\0')
def recvn(sock,n):
    b=bytearray()
    while len(b)<n:
        d=sock.recv(n-len(b))
        if not d: raise RuntimeError('network peer disconnected')
        b.extend(d)
    return bytes(b)
def exchange(sock,frame):
    sock.sendall(struct.pack('!I',len(frame))+frame)
    n=struct.unpack('!I',recvn(sock,4))[0]
    if not 14<=n<=1514: raise RuntimeError('unexpected frame length')
    return recvn(sock,n)
parser=argparse.ArgumentParser()
parser.add_argument('--client',action='store_true')
parser.add_argument('--live',action='store_true')
parser.add_argument('--deny',action='store_true')
parser.add_argument('--locked',action='store_true')
args_cli=parser.parse_args()
log=bytearray()
with socket.socket() as server:
    server.bind(('127.0.0.1',0));server.listen(1);server.settimeout(15)
    port=server.getsockname()[1]
    args=[qemu,'-machine','pc','-cpu','qemu64','-m','128M','-drive','if=ide,index=0,format=raw,file=build/SwampOS.img,snapshot=on','-netdev',f'socket,id=lab,connect=127.0.0.1:{port}','-device','virtio-net-pci,netdev=lab,disable-modern=on,mac=52:54:00:12:34:56','-display','none','-serial','stdio','-monitor','none','-no-reboot','-no-shutdown']
    if args_cli.live:
        from ovmf_config import drives
        args[args.index('pc')]='q35,smm=on'
        args[args.index('128M')]='256M'
        args[args.index('-drive')+1]='if=ide,media=cdrom,format=raw,readonly=on,file=build/Farkuad-Live.iso'
        args[args.index('-device')+1]+=',romfile='
        args+=drives('net-deny-vars.fd' if args_cli.deny else 'net-client-vars.fd',explicit_secure_boot=True)
        if not args_cli.deny:args+=['-fw_cfg','name=opt/swamp/netlab,string=1']
    with subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as p:
        def until(marker,start=0,timeout=35):
            end=time.monotonic()+timeout
            while marker not in log[start:]:
                if time.monotonic()>end: raise RuntimeError(f'timeout: {marker!r}')
                if select.select([p.stdout],[],[],0.1)[0]:
                    b=os.read(p.stdout.fileno(),4096)
                    if not b: raise RuntimeError('QEMU stopped')
                    log.extend(b)
                if any(x in log for x in (b'_FAIL',b'KERNEL_TRAP',b'NETLAB_DEVICE_ERROR',b'NET_DEVICE_ERROR')): raise RuntimeError('guest failure')
        try:
            with server.accept()[0] as link:
                link.settimeout(5)
                if args_cli.live:login(p,log,until)
                else:until(b'swamp> ')
                assert b'CONNECTIVITY_TEST_OK' in log
                if args_cli.locked:
                    def command(line, marker):
                        start=len(log)
                        p.stdin.write(line+b'\n');p.stdin.flush()
                        until(marker,start);until(b'swamp> ',start)
                    # Authorize the VM, then deny one app even with an explicit grant.
                    command(b'net-on',b'Network enabled')
                    command(b'vpn-dns',b'DNS direct.')
                    command(b'net-allow /bin/net-udp udp 10.0.2.3 53',b'Endpoint granted')
                    command(b'net-allow /bin/net-tcp tcp 10.0.2.3 53',b'Endpoint granted')
                    command(b'vpn-dns required',b'No tunnel, DNS blocked')
                    command(b'vpn-dns direct extra',b'Usage: vpn-dns')
                    command(b'vpn-dns',b'DNS requires VPN')
                    for line in (b'net-resolve swamp.test',b'nslookup swamp.test',b'ping swamp.test',
                                 b'net-echo swamp.test hello',b'net-tcp swamp.test hello',
                                 b'ping 10.0.2.2.example'):
                        command(line,b'DNS blocked by policy')
                    command(b'net-allow /bin/net-udp udp 10.0.2.3 53',b'Grant refused')
                    command(b'vpn-dns block',b'DNS blocked by policy')
                    command(b'net-allow /bin/net-tcp tcp 10.0.2.3 53',b'Grant refused')
                    command(b'vpn-dns direct',b'DNS direct.')
                    for app in (b'/bin/net-tcp',b'/bin/net-udp'):
                        command(b'net-show '+app,b'Network denied')
                    if select.select([link],[],[],.4)[0]:
                        raise AssertionError('DNS policy emitted a frame before the global lock')
                    print('PASS: denied hostname commands open no link, no automatic DNS regrant')
                    command(b'net-route /bin/net-tcp required',b'No tunnel')
                    command(b'net-allow /bin/net-tcp tcp 10.0.2.2 4243',b'Endpoint granted')
                    command(b'net-run /bin/net-tcp noleak',b'client slot=')
                    command(b'net-status',b'/bin/net-tcp denied')
                    command(b'vpn-lock on',b'Direct traffic blocked')
                    command(b'net-on',b'VPN lock blocks')
                    command(b'net-allow /bin/net-udp udp 10.0.2.2 4242',b'Endpoint granted')
                    command(b'net-run /bin/net-udp noleak',b'client slot=')
                    command(b'net-status',b'/bin/net-udp denied')
                    for line in (b'net-resolve swamp.test',b'ping 10.0.2.2',b'netlab',
                                 b'net-echo 10.0.2.2 test',b'ipconfig',b'net-tcp 10.0.2.2 check'):
                        command(line,b'NETLAB_UNAVAILABLE')
                    if select.select([link],[],[],.5)[0]:
                        raise AssertionError('Ethernet traffic escaped the lock')
                    command(b'vpn-lock off',b'VPN lock OFF')
                    start=len(log)
                    p.stdin.write(b'netlab\n');p.stdin.flush()
                    until(b'NETLAB_READY',start)
                    assert exchange(link,arp())[20:22]==b'\x00\x02'
                    print('PASS: authorized Live NIC, no Ethernet under required route or VPN lock, ARP after unlock')
                    raise SystemExit(0)
                if args_cli.deny:
                    for cmd,marker in ((b'net-on',b'No authorized VM profile'),(b'net-vbox on',b'VirtualBox Live profile unavailable')):
                        start=len(log);p.stdin.write(cmd+b'\n');p.stdin.flush()
                        until(marker,start);until(b'swamp> ',start)
                    start=len(log);p.stdin.write(b'net-resolve swamp.test\n');p.stdin.flush()
                    until(b'NETLAB_UNAVAILABLE',start)
                    for cmd, marker in [(b'net-allow /bin/net-udp udp 10.0.2.2 4242', b'Endpoint granted'),
                                        (b'net-run /bin/net-udp test', b'client slot='),
                                        (b'net-status', b'/bin/net-udp failed errno=19')]:
                        start=len(log)
                        p.stdin.write(cmd+b'\n');p.stdin.flush()
                        until(marker,start)
                    if select.select([link],[],[],0.4)[0]:raise AssertionError('unexpected network traffic')
                    print('PASS: default Live profile denied NIC ownership and emitted no packet')
                    raise SystemExit(0)
                if args_cli.client:
                    run_client_gates(link,p,until,log,csum,recvn)
                    raise SystemExit(0)
                start=len(log);p.stdin.write(b'netlab\n');p.stdin.flush();until(b'NETLAB_READY',start)
                a=exchange(link,arp());assert a[:14]==peer+mac+b'\x08\x06' and a[20:22]==b'\0\x02' and a[22:32]==mac+dst and a[32:42]==peer+src
                b=exchange(link,icmp());assert b[:14]==peer+mac+b'\x08\x00' and b[26:34]==dst+src and not csum(b[14:34]) and b[34]==0 and not csum(b[34:14+struct.unpack('!H',b[16:18])[0]])
                until(b'NETLAB_STOP replies=2',start);until(b'swamp> ',start)
                print('PASS: isolated QEMU virtio-net ARP/ICMP round-trip and explicit shutdown')
        finally:
            p.kill();p.wait();log.extend(p.stdout.read());Path('build/network-live-locked.log' if args_cli.locked else 'build/network-live-deny.log' if args_cli.deny else 'build/network-live-client.log' if args_cli.live else 'build/network-client.log' if args_cli.client else 'build/network-lab.log').write_bytes(log)
