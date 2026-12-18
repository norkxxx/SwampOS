#include "http_download.h"

/* One unambiguous response, no redirect, automatic decompression or execution.
 * The output name is supplied by the local operator, never by the peer. */
static int header(const uint8_t *p,size_t n,const char *key){
    for(size_t i=0;i<n;i++){
        uint8_t c=p[i];
        if(c>='A'&&c<='Z')c+=32;
        if(!key[i]||c!=(uint8_t)key[i])return 0;
    }
    return !key[n];
}

int http_save(struct ramfs *fs,const struct http_capture *c){
    if(c->overflow||c->used>sizeof c->bytes)return -90;
    const uint8_t *p=c->bytes;
    size_t at=0,length=0;
    int got_length=0;
    for(;;){
        size_t start=at;
        while(at<c->used&&at<HTTP_HEADER_BYTES&&p[at]!='\r'){
            if((p[at]<32&&p[at]!='\t')||p[at]>126)return -71;
            at++;
        }
        if(at+2>c->used||at+2>HTTP_HEADER_BYTES||p[at+1]!='\n')return -71;
        size_t end=at;at+=2;
        if(!start){
            if(end<13||(!header(p,13,"http/1.0 200 ")&&!header(p,13,"http/1.1 200 ")))return -71;
            continue;
        }
        if(end==start)break;
        size_t colon=start;
        while(colon<end&&p[colon]!=':'){
            if(p[colon]<=32)return -71;
            colon++;
        }
        if(colon==start||colon==end)return -71;
        if(header(p+start,colon-start,"transfer-encoding")||
           header(p+start,colon-start,"content-encoding"))return -95;
        if(!header(p+start,colon-start,"content-length"))continue;
        if(got_length)return -71;
        got_length=1;
        size_t i=colon+1;
        while(i<end&&(p[i]==' '||p[i]=='\t'))i++;
        while(end>i&&(p[end-1]==' '||p[end-1]=='\t'))end--;
        if(i==end)return -71;
        for(;i<end;i++){
            if(p[i]<'0'||p[i]>'9')return -71;
            length=length*10+p[i]-'0';
            if(length>RAMFS_BYTES)return -90;
        }
    }
    if(!got_length||length!=c->used-at)return -71;
    size_t old;
    int rc=ramfs_read(fs,c->name,0,0,&old);
    if(rc==RAMFS_INVALID)return -22;
    if(rc!=RAMFS_NOT_FOUND||ramfs_is_dir(fs,c->name))return -17;
    return ramfs_write(fs,c->name,p+at,length)==RAMFS_OK?0:-28;
}
