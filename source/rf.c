/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
/* Synthesizer control for NanoVNA-F V3. The stock firmware (0.6.0) reads PC12 at boot and supports two chipsets:
     strap 1: 2 x LMX2572 on SPI2 (PB13 clock, PB15 data), chip selects PE3 (source) and PE2 (LO)   <- Rev.D unit
     strap 0: 2 x MAX2870, bit-banged on port E
   24 MHz TCXO reference in both. Source at f, LO at f + 44.99 MHz. Register values and sequences follow stock
   (LMX: init 0x0801a370, set 0x0801a944; MAX: init 0x0801165c, set 0x0801dc9c; path 0x08011d78; sweep 0x0802f5b4). */
#include "rf.h"
#include "rx.h"
#include "hal.h"
extern const uint32_t lmx_init_tab[125];
#define R32(a) (*(volatile uint32_t*)(a))
#define CRM   0x40021000u
#define GPIOA 0x40010800u
#define GPIOB 0x40010C00u
#define GPIOC 0x40011000u
#define GPIOE 0x40011800u
#define SPI2  0x40003800u
#define SET(p,m) (R32((p)+0x10)=(m))
#define CLR(p,m) (R32((p)+0x14)=(m))
static int lmx, strap_pd, strap_pu;
static void pin_mode(uint32_t port,int pin,uint32_t nib){ volatile uint32_t*r=(volatile uint32_t*)(port+(pin<8?0:4)); int sh=(pin&7)*4; *r=(*r&~(0xFu<<sh))|(nib<<sh); }
#define pin_out(p,n) pin_mode(p,n,0x2u)
static void tick(void){ for(volatile int i=0;i<12;i++){} }

/* ---------------- LMX2572 ---------------- */
static void spi2_byte(uint8_t b){ uint32_t t=100000; R32(SPI2+0x0C)=b; while(!(R32(SPI2+0x08)&1u)&&--t){} (void)R32(SPI2+0x0C); }
static void lmx_write(int which,uint32_t w){            /* which: 1 = source (CS PE3), 2 = LO (CS PE2), 3 = both */
  uint32_t cs=((which&1)?(1u<<3):0)|((which&2)?(1u<<2):0);
  SET(GPIOE,cs); tick(); CLR(GPIOE,cs); tick();
  spi2_byte((uint8_t)(w>>16)); spi2_byte((uint8_t)(w>>8)); spi2_byte((uint8_t)w);
  tick(); SET(GPIOE,cs); tick(); }
static void lmx_off(void){ lmx_write(3,0x2C00E3u); lmx_write(3,0x00201Cu); }
static void lmx_init(void){
  R32(CRM+0x1C)|=(1u<<14); R32(CRM+0x18)|=(1u<<3);
  SET(GPIOB,1u<<12); pin_out(GPIOB,12);                 /* the other device on this bus stays deselected */
  pin_mode(GPIOB,13,0xBu); pin_mode(GPIOB,15,0xBu); pin_mode(GPIOB,14,0x4u);
  SET(GPIOE,(1u<<2)|(1u<<3)); pin_out(GPIOE,2); pin_out(GPIOE,3);
  R32(SPI2+0x00)=0; R32(SPI2+0x00)=0x0304u|(2u<<3); R32(SPI2+0x00)|=0x40u;     /* master, mode 0, clk/8, software CS */
  delay_ms(10);
  lmx_write(3,0x002012u); lmx_write(3,0x00201Cu);       /* reset, as stock */
  for(int i=0;i<125;i++) lmx_write(3,lmx_init_tab[i]);
  delay_ms(10); lmx_write(3,0x00201Cu);
  lmx_off(); }
static void lmx_set(int which,uint32_t khz){
  static const uint32_t lim[8]={1600000u,800000u,400000u,200000u,100000u,50000u,25000u,12500u};
  static const uint8_t code[8]={0,1,3,5,7,9,12,14};
  uint32_t div=1,mux=1,chd=0;
  if(khz<=3200000u){ int i=0; while(i<7&&khz<=lim[i]) i++; div=2u<<i; chd=code[i]; mux=0; }
  uint32_t vco=khz*div;                                  /* kHz, 3.2 .. 6.4 GHz */
  /* VCO cores and partial-assist start values (same table stock uses) */
  static const struct { uint32_t f0,f1; int16_t cmin,cmax,amin,amax; uint8_t dly; } core[6]={
    {3200000u,3650000u,131,19,138,137,2},{3650000u,4200000u,143,25,162,142,2},{4200000u,4650000u,135,34,126,114,2},
    {4650000u,5200000u,136,25,195,172,3},{5200000u,5750000u,133,20,190,163,3},{5750000u,6400000u,151,27,256,204,3}};
  int c=0; while(c<5&&vco>core[c].f1) c++;
  int32_t d=(int32_t)(vco>core[c].f0?vco-core[c].f0:0), span=(int32_t)(core[c].f1-core[c].f0);
  int32_t cap=core[c].cmin-((core[c].cmin-core[c].cmax)*(d/100))/(span/100);
  int32_t dac=core[c].amin+((core[c].amax-core[c].amin)*(d/100))/(span/100);
  uint32_t n=vco/24000u, num=(vco%24000u)*1000u;         /* 24 MHz PFD, denominator 24,000,000 -> 1 Hz steps */
  lmx_write(which,0x4E0001u|((uint32_t)cap<<1));
  lmx_write(which,0x4B0800u|(chd<<6));
  lmx_write(which,0x2DC61Fu|(mux<<11));
  lmx_write(which,0x2B0000u|(num&0xFFFFu));
  lmx_write(which,0x2A0000u|(num>>16));
  lmx_write(which,0x273600u);
  lmx_write(which,0x250005u|((uint32_t)core[c].dly<<8));
  lmx_write(which,0x240000u|n);
  lmx_write(which,0x144048u|((uint32_t)(c+1)<<11));
  lmx_write(which,0x110000u|(uint32_t)dac);
  lmx_write(which,0x2C00A3u|(15u<<8));                   /* output A on, power step 15 (stock start-up value) */
  lmx_write(which,0x00201Cu); }                          /* start VCO calibration */

/* ---------------- MAX2870 (other board variant; untested here) ---------------- */
static void max_write(int which,uint32_t w){
  uint32_t clk=which==1?(1u<<4):(1u<<5), le=which==1?(1u<<2):(1u<<6);
  CLR(GPIOE,clk); CLR(GPIOE,le); tick();
  for(int i=0;i<32;i++){ if(w&0x80000000u) SET(GPIOE,1u<<3); else CLR(GPIOE,1u<<3); tick(); SET(GPIOE,clk); tick(); CLR(GPIOE,clk); tick(); w<<=1; }
  SET(GPIOE,le); tick(); }
static void max_set(int which,uint32_t khz){
  uint32_t div=1,dsel=0; static const uint32_t th[7]={3000000u,1500000u,750000u,375000u,187500u,93750u,46875u};
  while(dsel<7 && khz<th[dsel]){ dsel++; div<<=1; }
  uint32_t n=(khz*div)/10u, in=n/2400u, fr=n%2400u, r4=0x618E0034u;
  if(which==1){ if(khz<5300000u) r4-=0x10u; } else { if(khz<4300000u) r4-=0x8u; }
  r4=(r4&~0x00700000u)|(dsel<<20);
  max_write(which,(khz>=2569001u&&khz<2784000u)?0x10004EC2u:0x10005EC2u); max_write(which,r4); max_write(which,((in<<15)|(fr<<3))&0x7FFFFFF8u); }
static void max_off(void){ max_write(1,0); max_write(2,0); max_write(1,4); max_write(2,4); }
static void max_init(void){
  static const uint32_t init[6]={0x00400005u,0x618E0024u,0x0100800Bu,0x10005EC2u,0x20004B01u,0x00008000u};
  CLR(GPIOE,(1u<<2)|(1u<<4)|(1u<<5)|(1u<<6)); SET(GPIOE,1u<<3);
  { static const uint8_t pe[]={2,3,4,5,6}; for(unsigned i=0;i<sizeof pe;i++) pin_out(GPIOE,pe[i]); }
  for(int pass=0;pass<2;pass++){ for(int w=1;w<=2;w++) for(int i=0;i<6;i++) max_write(w,init[i]); delay_ms(20); }
  max_off(); }

/* ---------------- common ---------------- */
int rf_strap(void){ return lmx; }
int rf_strap_pd(void){ return strap_pd; }
int rf_strap_pu(void){ return strap_pu; }
unsigned rf_pins(void){ return ((R32(0x40011400u+0x08)>>3)&1u)|(((R32(0x40011400u+0x08)>>12)&1u)<<1)|(((R32(GPIOB+0x08)>>14)&1u)<<2); }  /* PD3, PD12, PB14 */
unsigned rf_lmx_readback(int which,unsigned reg){        /* only meaningful if the chip's MUXOUT pin is wired to PB14 */
  uint32_t cs=which==1?(1u<<3):(1u<<2), t; unsigned v;
  lmx_write(which,0x002010u);                              /* MUXOUT = register readback, no calibration */
  SET(GPIOE,cs); tick(); CLR(GPIOE,cs); tick();
  spi2_byte((uint8_t)(0x80u|reg));
  t=100000; R32(SPI2+0x0C)=0; while(!(R32(SPI2+0x08)&1u)&&--t){} v=(R32(SPI2+0x0C)&0xFFu)<<8;
  t=100000; R32(SPI2+0x0C)=0; while(!(R32(SPI2+0x08)&1u)&&--t){} v|=R32(SPI2+0x0C)&0xFFu;
  tick(); SET(GPIOE,cs); tick();
  lmx_write(which,0x002014u);                              /* MUXOUT back to lock detect */
  return v; }
void rf_init(int mode){                                    /* mode: -1 = follow the strap, 0 = MAX2870, 1 = LMX2572 */
  R32(CRM+0x18)|=(1u<<2)|(1u<<3)|(1u<<4)|(1u<<5)|(1u<<6);
  /* Stock main() (0x08029cf6) drives PC10 high once, right after peripheral init, and never touches it again:
     the supply enable for the RF section. Without it nothing downstream is powered. */
  SET(GPIOC,1u<<10); pin_out(GPIOC,10); delay_ms(100);
  /* stock start-up pulse (0x0801a1a4): PB12 high, PA9 high-low-high 10 ms each, left high */
  SET(GPIOB,1u<<12); pin_out(GPIOB,12);
  SET(GPIOA,1u<<9); pin_out(GPIOA,9); delay_ms(10); CLR(GPIOA,1u<<9); delay_ms(10); SET(GPIOA,1u<<9); delay_ms(10);
  SET(GPIOC,1u<<12); pin_mode(GPIOC,12,0x8u); delay_ms(2); strap_pu=(R32(GPIOC+0x08)>>12)&1u;
  CLR(GPIOC,1u<<12); delay_ms(2); strap_pd=(R32(GPIOC+0x08)>>12)&1u;       /* stock reads it with the pull-down */
  lmx=mode<0?strap_pd:mode;
  CLR(GPIOE,1u<<0); pin_out(GPIOE,0);
  CLR(GPIOA,(1u<<1)|(1u<<5)|(1u<<7)|(1u<<8)); { static const uint8_t pa[]={1,5,7,8}; for(unsigned i=0;i<sizeof pa;i++) pin_out(GPIOA,pa[i]); }
  CLR(GPIOC,0x3Eu); for(int p=1;p<=5;p++) pin_out(GPIOC,p);
  if(lmx) lmx_init(); else max_init(); }
void rf_gain(int n){ if(n&2) SET(GPIOC,1u<<1); else CLR(GPIOC,1u<<1); if(n&1) SET(GPIOC,1u<<2); else CLR(GPIOC,1u<<2); }   /* stock 0x08011e18: PC1 = bit 1, PC2 = bit 0 */
static int low;
int rf_carrier(unsigned khz){
  if(khz<50u||khz>6300000u){ rx_lowsrc(0); low=0; if(lmx) lmx_off(); else max_off(); CLR(GPIOA,1u<<8); return 0; }
  CLR(GPIOE,1u<<0);
  CLR(GPIOC,(1u<<1)|(1u<<2));                         /* gain selector 0 (stock 0x08011d78 uses 0 at every frequency) */
  SET(GPIOC,1u<<3); CLR(GPIOC,(1u<<4)|(1u<<5)); CLR(GPIOA,(1u<<1)|(1u<<5));   /* stock "phase 1" switch state */
  SET(GPIOA,1u<<8);                                   /* stock raises PA8 when a sweep starts */
  if(khz<23500u){                                     /* low band (stock 0x0802e160): source = clock generator B, both synthesizer outputs off, then LO back on */
    CLR(GPIOA,1u<<7);
    if(!low){ if(lmx) lmx_off(); else max_off(); low=1; }
    rx_lowsrc(khz);
    if(lmx) lmx_set(2,khz+44990u); else max_set(2,khz+44990u);
    return 1; }
  if(low){ rx_lowsrc(0); low=0; }
  SET(GPIOA,1u<<7);                                   /* synthesizer path (stock: PA7 high at and above 23.5 MHz) */
  if(lmx){ lmx_set(1,khz); lmx_set(2,khz+44990u); } else { max_set(1,khz); max_set(2,khz+44990u); }
  return 1; }

int rf_listen(unsigned lo){                           /* drone scan: first LO only; the source stays switched off */
  if(lo<23500u||lo>6400000u) return 0;
  if(low){ rx_lowsrc(0); low=0; }
  CLR(GPIOE,1u<<0); SET(GPIOA,1u<<8); SET(GPIOA,1u<<7);
  if(lmx){ lmx_write(1,0x2C00E3u); lmx_set(2,lo); } else { max_write(1,0); max_write(1,4); max_set(2,lo); }
  return 1; }
