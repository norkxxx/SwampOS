#include "swamp.h"

static void write_all(long fd,const uint8_t *p,size_t n) {
    while(n){
        long sent=swamp_stream_write(fd,p,n);
        if(sent==-11){swamp_yield();continue;}
        if(sent<=0)swamp_exit(5);
        p+=sent;n-=(size_t)sent;
    }
}

#ifdef HTTP_CLIENT
static void number(long fd,unsigned value){
    uint8_t digit[5];unsigned i=sizeof digit;
    do {digit[--i]='0'+value%10;value/=10;}while(value);
    write_all(fd,digit+i,sizeof digit-i);
}
#define LITERAL(text) write_all(fd,(const uint8_t *)text,sizeof(text)-1)
#endif

void _start(void){
    struct net_request r;
    long fd=swamp_socket(SWP_TCP);
    if(fd<0)swamp_exit(fd==-1?13:1);
    if(swamp_net_request(&r)!=sizeof r||!r.length||r.length>sizeof r.data)swamp_exit(2);
    if(swamp_connect(fd,r.peer.ip,r.peer.port))swamp_exit(3);
    if(swamp_stream_open(fd))swamp_exit(4);
#ifdef HTTP_CLIENT
    if(r.data[0]!='/')swamp_exit(9);
    for(size_t i=0;i<r.length;i++)if(r.data[i]<=32||r.data[i]>=127)swamp_exit(9);
    LITERAL("GET ");
    write_all(fd,r.data,r.length);
    LITERAL(" HTTP/1.0\r\nHost: ");
    for(int i=24;i>=0;i-=8){
        number(fd,(r.peer.ip>>i)&255);
        if(i)LITERAL(".");
    }
    if(r.peer.port!=80){LITERAL(":");number(fd,r.peer.port);}
    LITERAL("\r\nConnection: close\r\n\r\n");
#else
    write_all(fd,r.data,r.length);
#endif
    if(swamp_stream_shutdown(fd))swamp_exit(6);
    uint8_t chunk[193];
    for(;;){
        long n=swamp_stream_read(fd,chunk,sizeof chunk);
        if(n==-11){swamp_yield();continue;}
        if(n<0)swamp_exit(7);
        if(!n)break;
    }
    if(swamp_close(fd))swamp_exit(8);
    swamp_exit(0);
}
