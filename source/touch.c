/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
/* XPT2046 resistive touch on SPI1 (remapped to PB3/PB4/PB5), CS = PD6, pen-down = PB6 low.
   Protocol and pins taken from stock fw 0.6.0 (0x0801c5a0 / 0x0801c5f8): commands 0xD0 and 0x90, 12-bit result. */
#include "touch.h"
#define R32(a) (*(volatile uint32_t*)(a))
#define CRM   0x40021000u
#define IOMUX 0x40010000u
#define GPIOB 0x40010C00u
#define GPIOD 0x40011400u
#define GPIOE 0x40011800u
#define SPI1  0x40013000u
static void pin_cfg(uint32_t port,int pin,uint32_t nib){ volatile uint32_t*r=(volatile uint32_t*)(port+(pin<8?0:4)); int sh=(pin&7)*4; *r=(*r&~(0xFu<<sh))|(nib<<sh); }
static void udelay(void){ for(volatile int i=0;i<150;i++){} }
static uint8_t xfer(uint8_t b){ uint32_t t=100000; R32(SPI1+0x0C)=b; while(!(R32(SPI1+0x08)&1u)&&--t){} return (uint8_t)R32(SPI1+0x0C); }
void touch_init(void){
  R32(CRM+0x18)|=(1u<<0)|(1u<<3)|(1u<<5)|(1u<<6)|(1u<<12);          /* IOMUX, GPIOB, GPIOD, GPIOE, SPI1 */
  /* every chip select on this bus must idle high before the bus is used: flash CS = PE1, touch CS = PD6 */
  R32(GPIOE+0x10)=(1u<<1); pin_cfg(GPIOE,1,0x2u);
  R32(GPIOD+0x10)=(1u<<6); pin_cfg(GPIOD,6,0x2u);
  R32(IOMUX+0x04)=(R32(IOMUX+0x04)&~(7u<<24))|(2u<<24)|1u;           /* keep SWD, free PB3/PB4, SPI1 -> PB3/4/5 */
  pin_cfg(GPIOB,3,0xBu); pin_cfg(GPIOB,5,0xBu); pin_cfg(GPIOB,4,0x4u);
  pin_cfg(GPIOB,6,0x8u); R32(GPIOB+0x10)=(1u<<6);                    /* pen line: input, pull-up */
  R32(SPI1+0x00)=0; R32(SPI1+0x00)=0x0304u|(5u<<3);                  /* master, software CS, clk/64, mode 0 */
  R32(SPI1+0x00)|=0x40u; }
int touch_pen(void){ return !(R32(GPIOB+0x08)&(1u<<6)); }
static int rd(uint8_t cmd){ R32(GPIOD+0x14)=(1u<<6); udelay(); xfer(cmd); udelay(); int v=xfer(0)<<8; v|=xfer(0); udelay(); R32(GPIOD+0x10)=(1u<<6); return (v>>3)&0xFFF; }
void touch_raw_any(int *rx,int *ry){ int sx=0,sy=0; rd(0xD0); rd(0x90);
  for(int i=0;i<8;i++){ sx+=4095-rd(0xD0); sy+=rd(0x90); }
  *rx=sx/8; *ry=sy/8; }
int touch_raw(int *rx,int *ry){ touch_raw_any(rx,ry); return touch_pen(); }
