#include "e1000.h"
#include "net.h"
#include "vm.h"

/* Intel 82540EM legacy descriptors and uncached BAR0 registers.
 * One CPU, identity-mapped, coherent guest RAM, polled with interrupts masked.
 * No receive offload, VLAN, jumbo frames, EEPROM writes or hardware takeover. */
enum {
    CTRL=0, STATUS=8, IMC=0xd8, RCTL=0x100, TCTL=0x400, TIPG=0x410,
    RDBAL=0x2800, RDBAH=0x2804, RDLEN=0x2808, RDH=0x2810, RDT=0x2818,
    TDBAL=0x3800, TDBAH=0x3804, TDLEN=0x3808, TDH=0x3810, TDT=0x3818,
    RAL=0x5400, RAH=0x5404, NR=32, NT=8
};
struct rx_desc {
    uint64_t addr;
    uint16_t length,checksum;
    uint8_t status, errors;
    uint16_t special;
};
struct tx_desc {
    uint64_t addr;
    uint16_t length;
    uint8_t cso, cmd, status, css;
    uint16_t special;
};
_Static_assert(sizeof(struct rx_desc)==16&&sizeof(struct tx_desc)==16,"82540 descriptors");
static _Alignas(128) volatile struct rx_desc rx[NR];
static _Alignas(128) volatile struct tx_desc tx[NT];
static _Alignas(16) uint8_t rb[NR][2048],tb[NT][NET_MAX_FRAME];
static unsigned head,tail;
static int posted;

static uint32_t read_reg(uint32_t reg){
    return *(volatile uint32_t *)(VM_NIC_VIRT+reg);
}
static void write_reg(uint32_t reg,uint32_t value){
    *(volatile uint32_t *)(VM_NIC_VIRT+reg)=value;
}
void em_disable(void){
    write_reg(IMC,0xffffffff);
    write_reg(RCTL,0);write_reg(TCTL,0);
    (void)read_reg(STATUS);
    posted=0;
}

int em_prepare(uint32_t bar,uint8_t mac[6]){
    if(!vm_map_nic(bar))return 0;
    if(read_reg(STATUS)==0xffffffff||(read_reg(RCTL)&2)||(read_reg(TCTL)&2))return 0;
    uint32_t lo=read_reg(RAL),hi=read_reg(RAH);
    for(unsigned i=0;i<4;i++)mac[i]=lo>>(8*i);
    mac[4]=hi;mac[5]=hi>>8;
    if((mac[0]&1)||!(lo|(hi&65535)))return 0;
    em_disable();
    /* Some devices prefetch receive descriptors. Restarting RDH at zero
     * with a populated hardware cache can send new frames to old buffers.
     * Reset with bus mastering off before installing the new rings. */
    write_reg(CTRL,read_reg(CTRL)|(1u<<26));
    (void)read_reg(STATUS);
    unsigned spin=0;
    while(read_reg(CTRL)&(1u<<26)){
        if(++spin>=100000)return 0;
        __asm__ volatile("pause");
    }
    em_disable();
    write_reg(RAL,lo);
    head=0;tail=0;
    for(unsigned i=0;i<NR;i++)rx[i]=(struct rx_desc){.addr=(uintptr_t)rb[i]};
    for(unsigned i=0;i<NT;i++)tx[i]=(struct tx_desc){.addr=(uintptr_t)tb[i]};
    write_reg(CTRL,read_reg(CTRL)|(1u<<6));
    write_reg(RAH,(hi&65535)|0x80000000u);
    write_reg(RDBAL,(uint32_t)(uintptr_t)rx);
    write_reg(RDBAH,(uintptr_t)rx>>32);
    write_reg(RDLEN,sizeof rx);write_reg(RDH,0);write_reg(RDT,NR-1);
    write_reg(TDBAL,(uint32_t)(uintptr_t)tx);
    write_reg(TDBAH,(uintptr_t)tx>>32);
    write_reg(TDLEN,sizeof tx);write_reg(TDH,0);write_reg(TDT,0);
    write_reg(TIPG,10|(8<<10)|(6<<20));
    return read_reg(RDBAL)==(uint32_t)(uintptr_t)rx &&
           read_reg(RDBAH)==(uintptr_t)rx>>32 &&
           read_reg(TDBAL)==(uint32_t)(uintptr_t)tx &&
           read_reg(TDBAH)==(uintptr_t)tx>>32 &&
           read_reg(RDLEN)==sizeof rx&&read_reg(TDLEN)==sizeof tx;
}
void em_enable(void){
    write_reg(TCTL,2|8|(15<<4)|(64<<12));
    write_reg(RCTL,2|(1<<15)|(1<<26)); /* accept broadcast, strip FCS */
    (void)read_reg(STATUS);
}

int em_transmit(const uint8_t *frame,size_t n){
    if(posted||n<14||n>NET_MAX_FRAME)return 0;
    for(unsigned i=0;i<n;i++)tb[tail][i]=frame[i];
    tx[tail]=(struct tx_desc){.addr=(uintptr_t)tb[tail],.length=(uint16_t)n,
                             .cmd=1|2|8}; /* EOP, IFCS, RS */
    __asm__ volatile("sfence":::"memory");
    posted=1;tail=(tail+1)%NT;
    write_reg(TDT,tail);
    return 1;
}
int em_complete(void){
    if(!posted)return 0;
    uint8_t state=tx[(tail+NT-1)%NT].status;
    if(!(state&1))return 0;
    posted=0;
    return (state&14)?-1:1;
}

int em_receive(uint8_t *frame,size_t capacity){
    if(!(rx[head].status&1))return 0;
    __asm__ volatile("lfence":::"memory");
    if(rx[head].addr!=(uintptr_t)rb[head])return -1;
    size_t n=rx[head].length;
    if(!(rx[head].status&2)||rx[head].errors||n>capacity||n>NET_MAX_FRAME||n<14)n=0;
    for(unsigned i=0;i<n;i++)frame[i]=rb[head][i];
    rx[head]=(struct rx_desc){.addr=(uintptr_t)rb[head]};
    __asm__ volatile("sfence":::"memory");
    write_reg(RDT,head);
    head=(head+1)%NR;
    return (int)n;
}
