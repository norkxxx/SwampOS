#pragma once
#include <stddef.h>
#include <stdint.h>
/* Virtual 82540EM only. Configure rings with PCI bus mastering still disabled. */
int em_prepare(uint32_t bar,uint8_t mac[6]);
void em_enable(void);
void em_disable(void);
int em_complete(void);
int em_transmit(const uint8_t *,size_t);
int em_receive(uint8_t *,size_t);
