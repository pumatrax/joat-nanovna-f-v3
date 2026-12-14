/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
/* Settings and calibration storage in the MCU's own flash.
   Area: 0x08070000..0x0807FFFF (32 slots of one 2 KB sector each). The stock 0.6.0 image ends at 0x08049B84 and never
   writes the internal flash (no unlock keys anywhere in it), so nothing of stock's lives here; the bootloader is at
   0x08000000..0x0800FFFF and is never touched: every address is checked against the area before any erase or write.
   The flash controller is STM32F1-style: unlock 0x40022004, status +0x0C, control +0x10, address +0x14. */
#include "store.h"
#include "hal.h"
#define R32(a) (*(volatile uint32_t*)(a))
#define FL 0x40022000u
#define BASE 0x08070000u
#define SECT 0x800u
#define NSLOT 32
static int wait(void){ for(uint32_t t=4000000;t;t--){ uint32_t s=R32(FL+0x0C); if(!(s&1u)){ int e=(s&(1u<<2))?2:(s&(1u<<4))?3:0; R32(FL+0x0C)=(1u<<2)|(1u<<4)|(1u<<5); return e; } } return 4; }
#define NSLOT2 8                 /* slots 32..39 live just below, 0x0806C000..0x0806FFFF (also never used by stock) */
static uint32_t slot_addr(int slot){ return slot<NSLOT?BASE+(uint32_t)slot*SECT:BASE-NSLOT2*SECT+(uint32_t)(slot-NSLOT)*SECT; }
const void* store_ptr(int slot){ return (slot<0||slot>=NSLOT+NSLOT2)?0:(const void*)slot_addr(slot); }
int store_write(int slot,const void*buf,unsigned len){      /* 0 ok, 1 bad request, 2 program error, 3 write-protected, 4 timeout, 5 verify failed */
  if(slot<0||slot>=NSLOT+NSLOT2||len>SECT||!buf) return 1;
  uint32_t a=slot_addr(slot); if(a<BASE-NSLOT2*SECT||a+SECT>BASE+NSLOT*SECT) return 1;
  const uint8_t*s=buf; int e;
  R32(0x40021000u)|=1u;                                     /* internal oscillator must be running for flash work */
  R32(FL+0x04)=0x45670123u; R32(FL+0x04)=0xCDEF89ABu;
  R32(FL+0x0C)=(1u<<2)|(1u<<4)|(1u<<5);
  R32(FL+0x10)|=(1u<<1); R32(FL+0x14)=a; R32(FL+0x10)|=(1u<<6); e=wait(); R32(FL+0x10)&=~(1u<<1);          /* erase the sector */
  if(!e){ R32(FL+0x10)|=1u;
    for(unsigned i=0;i<len&&!e;i+=2){ uint16_t v=(uint16_t)(s[i]|((i+1<len?s[i+1]:0xFF)<<8)); *(volatile uint16_t*)(a+i)=v; e=wait(); }
    R32(FL+0x10)&=~1u; }
  R32(FL+0x10)|=(1u<<7);                                    /* lock again */
  if(!e){ const uint8_t*r=(const uint8_t*)a; for(unsigned i=0;i<len;i++) if(r[i]!=s[i]){ e=5; break; } }
  return e; }
