"""Independent DHCP, ARP, DNS and UDP peer for the private QEMU Ethernet socket."""
import ipaddress
import struct

MAC = bytes.fromhex('525400123456')
PEER = bytes.fromhex('020000000002')
BCAST = bytes([255])*6
def ip(s):
    return ipaddress.IPv4Address(s).packed
HOST, SERVER, REMOTE, GATEWAY = map(ip, ('192.0.2.9','192.0.2.2','198.51.100.42','192.0.2.1'))
GATEWAY_MAC = bytes.fromhex('020000000003')
TARGET_MAC = bytes.fromhex('020000000004')

def run_client_gates(link, process, until, log, checksum, recvn):
    def send(frame):
        link.sendall(struct.pack('!I',len(frame))+frame)
    def receive():
        length=struct.unpack('!I',recvn(link,4))[0]
        assert 14<=length<=1514
        return recvn(link,length)
    def command(line):
        process.stdin.write(line.encode()+b'\n')
        process.stdin.flush()
    def packet(srcmac,src,dst,sport,dport,body,eth=MAC):
        udp=struct.pack('!HHHH',sport,dport,8+len(body),0)+body
        check=checksum(src+dst+struct.pack('!BBH',0,17,len(udp))+udp) or 65535
        udp=udp[:6]+struct.pack('!H',check)+udp[8:]
        hdr=struct.pack('!BBHHHBBH4s4s',0x45,0,20+len(udp),0,0,64,17,0,src,dst)
        return eth+srcmac+b'\x08\x00'+hdr[:10]+struct.pack('!H',checksum(hdr))+hdr[12:]+udp
    def udp(frame):
        assert frame[6:12]==MAC and frame[12:14]==b'\x08\x00'
        hdr=frame[14:34]
        assert hdr[0]==0x45 and hdr[9]==17 and checksum(hdr)==0
        length=int.from_bytes(hdr[2:4],'big')
        msg=frame[34:14+length]
        ports=struct.unpack('!HHHH',msg[:8])
        assert ports[2]==len(msg) and ports[3]!=0
        assert checksum(hdr[12:20]+struct.pack('!BBH',0,17,len(msg))+msg)==0
        return hdr[12:16],hdr[16:20],ports[:2],msg[8:]
    def dhcp(frame,typ,last,dns):
        src,dst,ports,body=udp(frame)
        assert (frame[:6],src,dst,ports)==(BCAST,bytes(4),BCAST[:4],(68,67))
        assert body[:3]==b'\x01\x01\x06' and body[28:34]==MAC
        assert body[236:243]==bytes.fromhex('638253633501')+bytes([typ])
        xid=body[4:8]
        if typ==3:
            assert xid==last and b'\x32\x04'+HOST in body and b'\x36\x04'+SERVER in body
        ans=bytearray(body[:240]);ans[0]=2;ans[16:20]=HOST
        opts=b'\x35\x01'+bytes([2 if typ==1 else 5])+b'\x36\x04'+SERVER
        opts+=bytes.fromhex('3304000000780104ffffff00')+b'\x03\x04'+GATEWAY+b'\x06\x04'+dns+b'\xff'
        return xid,packet(PEER,SERVER,BCAST[:4],67,68,bytes(ans)+opts,BCAST)
    def arp(frame,target,mac):
        assert frame[:14]==BCAST+MAC+b'\x08\x06'
        assert frame[14:42]==bytes.fromhex('0001080006040001')+MAC+HOST+bytes(6)+target
        return MAC+mac+b'\x08\x06'+bytes.fromhex('0001080006040002')+mac+target+MAC+HOST
    def result(marker,start):
        until(marker,start)
        until(b'swamp> ',start)

    for offlink in (False,True):
        start=len(log)
        dns=ip('203.0.113.53') if offlink else SERVER
        resolved=REMOTE if offlink else ip('192.0.2.81')
        command('net-echo swamp.test two client bytes')
        discover=receive()
        if offlink: # Drop the first discover and require a bounded retransmission.
            assert receive()==discover
        xid,offer=dhcp(discover,1,None,dns)
        # A valid UDP envelope containing another transaction ID.
        altered=bytearray(offer[42:]);altered[4]^=1
        send(packet(PEER,SERVER,BCAST[:4],67,68,altered,BCAST))
        send(offer)
        _,ack=dhcp(receive(),3,xid,dns);send(ack)
        hop=GATEWAY if offlink else dns
        hop_mac=GATEWAY_MAC if offlink else PEER
        send(arp(receive(),hop,hop_mac))
        frame=receive()
        src,dst,ports,question=udp(frame)
        assert frame[:6]==hop_mac and (src,dst,ports[1])==(HOST,dns,53)
        assert question[12:]==b'\x05swamp\x04test\0\0\x01\0\x01'
        ans=question[:2]+bytes.fromhex('81800001000100000000')+question[12:]
        ans+=bytes.fromhex('c00c000100010000003c0004')+resolved
        # A valid message on the wrong UDP port cannot advance the transaction.
        send(packet(hop_mac,dns,HOST,54,ports[0],ans))
        send(packet(hop_mac,dns,HOST,53,ports[0],ans))
        if not offlink:send(arp(receive(),resolved,TARGET_MAC))
        frame=receive();src,dst,ports,data=udp(frame)
        mac=hop_mac if offlink else TARGET_MAC
        assert frame[:6]==mac and (src,dst,ports[1],data)==(HOST,resolved,7,b'two client bytes')
        send(packet(mac,resolved,HOST,7,ports[0],data+b'x'))
        send(packet(mac,resolved,HOST,7,ports[0],data))
        result(b'UDP echo: two client bytes',start)
        assert b'Lease 192.0.2.9 DNS '+str(ipaddress.IPv4Address(dns)).encode() in log[start:]
        print('PASS: DHCP DORA, route, ARP, DNS A and verified UDP echo', 'via gateway' if offlink else 'on-link')

    def tcp_trial(reset=False):
        start=len(log);command('net-tcp swamp.test reliable stream')
        xid,offer=dhcp(receive(),1,None,SERVER);send(offer)
        _,ack=dhcp(receive(),3,xid,SERVER);send(ack)
        send(arp(receive(),SERVER,PEER))
        _,_,ports,question=udp(receive())
        ans=question[:2]+bytes.fromhex('81800001000100000000')+question[12:]
        ans+=bytes.fromhex('c00c000100010000003c0004')+SERVER
        send(packet(PEER,SERVER,HOST,53,ports[0],ans))

        def segment():
            frame=receive();assert frame[:12]==PEER+MAC
            hdr=frame[14:34];size=int.from_bytes(hdr[2:4],'big')-20
            msg=frame[34:34+size]
            assert hdr[9]==6 and hdr[12:]==HOST+SERVER and checksum(hdr)==0
            assert checksum(HOST+SERVER+struct.pack('!BBH',0,6,len(msg))+msg)==0
            sport,dport,seq,ack,off,flags=struct.unpack('!HHIIBB',msg[:14])
            assert dport==7
            return sport,seq,ack,flags,msg[(off>>4)*4:]
        port,isn,_,flags,data=segment();assert flags==2 and not data
        def reply(seq,ack,flags,data=b'',window=512):
            tcp=struct.pack('!HHIIBBHHH',7,port,seq&0xffffffff,ack&0xffffffff,80,flags,window,0,0)+data
            crc=checksum(SERVER+HOST+struct.pack('!BBH',0,6,len(tcp))+tcp)
            tcp=tcp[:16]+struct.pack('!H',crc)+tcp[18:]
            hdr=struct.pack('!BBHHHBBH4s4s',0x45,0,20+len(tcp),0,0,64,6,0,SERVER,HOST)
            send(MAC+PEER+b'\x08\x00'+hdr[:10]+struct.pack('!H',checksum(hdr))+hdr[12:]+tcp)
        base=isn+1
        if reset:
            reply(100,base,0x14)
            result(b'Network request rejected.',start)
            return
        srv=0xfffffffc  # force receive-side sequence wrap
        reply(srv-1,base,0x12,window=5)
        first=segment()
        assert first==(port,base&0xffffffff,srv,0x18,b'relia')
        assert segment()==first  # lost ACK causes exact retransmission
        reply(srv,base+5,0x10,window=512)
        _,seq,ack,flags,data=segment()
        assert seq==(base+5)&0xffffffff and ack==srv and flags==0x19 and data==b'ble stream'
        end=base+len(b'reliable stream')+1
        reply(srv+5,end,0x18,b'ble stream')  # gap: duplicate ACK, no delivery
        _,_,ack,flags,_=segment();assert ack==srv and flags==0x10
        reply(srv,end,0x18,b'relia')
        _,_,ack,_,_=segment();assert ack==(srv+5)&0xffffffff
        reply(srv+2,end,0x19,b'liable stream')  # overlap with three delivered bytes
        _,_,ack,flags,_=segment();assert ack==(srv+16)&0xffffffff and flags==0x10
        reply(srv+5,end,0x19,b'ble stream')  # lost final ACK
        _,_,ack,flags,_=segment();assert ack==(srv+16)&0xffffffff and flags==0x10
        result(b'TCP echo: reliable stream',start)
    tcp_trial()
    tcp_trial(reset=True)
    print('PASS: TCP handshake, small window, dropped ACK, reordered data, sequence wrap, FIN replay and reset')

    start=len(log);command('net-resolve SWAMP.test')
    xid,offer=dhcp(receive(),1,None,SERVER);send(offer)
    _,ack=dhcp(receive(),3,xid,SERVER);send(ack);send(arp(receive(),SERVER,PEER))
    _,_,ports,question=udp(receive())
    ans=question[:2]+bytes.fromhex('81800001000100000000')+question[12:]
    ans+=bytes.fromhex('c00c000100010000003c0004')+REMOTE
    send(packet(PEER,SERVER,HOST,53,ports[0],ans))
    result(b'resolved SWAMP.test = 198.51.100.42',start)
    start=len(log);command('net-resolve absent.test')
    xid,offer=dhcp(receive(),1,None,SERVER);send(offer)
    _,ack=dhcp(receive(),3,xid,SERVER);send(ack);send(arp(receive(),SERVER,PEER))
    _,_,ports,question=udp(receive())
    send(packet(PEER,SERVER,HOST,53,ports[0],question[:2]+bytes.fromhex('81830001000000000000')+question[12:]))
    result(b'Network request rejected.',start)
    start=len(log);command('net-resolve timeout.test')
    first=receive()
    for _ in range(2):assert receive()==first
    result(b'Network request timed out.',start)
    start=len(log);command('net-resolve bad..test');result(b'Invalid host name.',start)
    print('PASS: NXDOMAIN, three-attempt timeout, NIC restart, invalid hostname')
