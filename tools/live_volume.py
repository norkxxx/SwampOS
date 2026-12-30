"""Deterministic, single-group EXT4 writer for the read-only Live demo only.

No disk or device access. Geometry matches tools/mkvolume.c. No journal,
metadata checksums or writable filesystem driver are required.
"""
from pathlib import Path
from struct import pack_into
import re

BLOCK=4096
BLOCKS=2048
INODES=128
STAMP=1767225600
APPS=("hello","sdk-demo","integration-demo","overlord-demo","gui-demo","resource-scan",
      "gui-wave","net-udp","net-tcp","net-stream","http")


def catalog_files():
    source=Path("tools/mkvolume.c").read_text()
    names=re.findall(r'"([a-zA-Z0-9_.-]+)"',source.split('names[]={',1)[1].split('};',1)[0])
    if len(names)<14 or len(set(names))!=len(names) or any(s.startswith('.') for s in names):
        raise ValueError("unexpected catalog inventory")
    return names


def volume(inputs, catalog=True):
    buf=bytearray(BLOCK*BLOCKS)
    sb=1024
    def put(offset,fmt,*fields):
        pack_into('<'+fmt,buf,offset,*fields)
    # Reserved inodes 1..10, block 0, group descriptor, two bitmaps and inode table.
    next_block=12
    next_inode=11
    children={}
    directory_blocks={}
    def add(parent,name,body=None):
        nonlocal next_block,next_inode
        folder=body is None
        if not parent:
            ino=2
        else:
            ino=next_inode
            next_inode+=1
            children[parent].append((ino,name,2 if folder else 1))
        if folder:
            children[ino]=[(ino,'.',2),(parent or ino,'..',2)]
            directory_blocks[ino]=next_block
            body=bytes(BLOCK)
        if not 0<len(body)<=65536 or ino>INODES:
            raise ValueError(name)
        pages=(len(body)+BLOCK-1)//BLOCK
        if next_block+pages>BLOCKS:
            raise ValueError("Live volume full")
        offset=4*BLOCK+(ino-1)*256
        put(offset,'HHIIII',0o40755 if folder else 0o100644,0,len(body),STAMP,STAMP,STAMP)
        put(offset+26,'HII',1,pages*8,0x80000) # i_links_count, i_blocks and EXTENTS
        put(offset+40,'HHHHIIHHI',0xf30a,1,4,0,0,0,pages,0,next_block)
        put(offset+128,'H',32)
        put(offset+144,'I',STAMP)
        buf[next_block*BLOCK:next_block*BLOCK+len(body)]=body
        next_block+=pages
        return ino
    root=add(0,'')
    folder=add(root,'bin')
    for i,name in enumerate(APPS):
        if i==6:
            add(root,'welcome.txt',b"SwampOS Vault: read-only EXT4 demo volume. NOT encrypted.\n")
            add(root,'pattern.bin',bytes((k*31+7)&255 for k in range(9000)))
        add(folder,name,(inputs/(name+'.elf')).read_bytes())
    if catalog:
        directory=add(root,'pkg')
        for name in catalog_files():
            add(directory,name,Path('applications/catalog',name).read_bytes())
    for ino,listing in children.items():
        ptr=directory_blocks[ino]*BLOCK
        end=ptr+BLOCK
        put(4*BLOCK+(ino-1)*256+26,'H',sum(row[2]==2 for row in listing))
        for i,(child,name,typ) in enumerate(listing):
            data=name.encode('ascii')
            size=end-ptr if i==len(listing)-1 else (8+len(data)+3)&~3
            if size<8+len(data) or ptr+size>end or len(data)>255:
                raise ValueError("directory too large")
            put(ptr,'IHBB',child,size,len(data),typ)
            buf[ptr+8:ptr+8+len(data)]=data
            ptr+=size
    free_blocks,free_inodes=BLOCKS-next_block,INODES+1-next_inode
    put(sb,'11I',INODES,BLOCKS,0,free_blocks,free_inodes,0,2,2,32768,32768,INODES)
    put(sb+48,'I',STAMP)
    put(sb+56,'HHHHI',0xef53,1,1,0,STAMP)
    put(sb+76,'I',1)
    put(sb+84,'IH',11,256)
    put(sb+96,'I',0x42) # FILETYPE | EXTENTS
    put(sb+104,'16s16s',b'SwampOSVault0001',b'SWAMPVAULT-RO')
    put(sb+264,'I',STAMP)
    put(sb+348,'HHI',32,32,1)
    put(BLOCK,'IIIHHH',2,3,4,free_blocks,free_inodes,len(children))
    put(BLOCK+28,'H',free_inodes)
    for index,used,total in ((2,next_block,BLOCKS),(3,next_inode-1,INODES)):
        start=index*BLOCK
        buf[start:start+BLOCK]=b'\xff'*BLOCK
        for bit in range(used,total):
            buf[start+bit//8]&=~(1<<(bit%8))
    return buf
