#include "bootinfo.h"
#include "pci.h"
#include "fwcfg.h"
#include "../include/qemu_flag.h"
/* A guest operator opts in to whole-unit ownership with a QEMU fw_cfg file. */
int q35_live_option(const char *name){
 if(!boot_uefi||pci_config_read(0,0,0,0,0)!=0x29c08086)return 0;
 const struct swamp_bootinfo *b=(const void*)SWAMP_UEFI_INFO;
 if(b->reserved!=1||b->live_option!=0)return 0;
 return qemu_file_flag(name);
}
