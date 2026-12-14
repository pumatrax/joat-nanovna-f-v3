/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
/* Board support for NanoVNA-F V3 Rev.D (AT32F403AVGT7). Pin map recovered from stock fw 0.6.0. */
#include "hal.h"
#define R32(a) (*(volatile uint32_t*)(a))
#define R16(a) (*(volatile uint16_t*)(a))
#define CRM     0x40021000u
#define IOMUX   0x40010000u
#define GPIOA   0x40010800u
#define GPIOC   0x40011000u
#define GPIOD   0x40011400u
#define GPIOE   0x40011800u
#define XMC_BCR1 0xA0000000u
#define XMC_BTR1 0xA0000004u
#define LCD_CMD 0x60000000u
#define LCD_DAT 0x60020000u
/* F1-style GPIO: cfg nibble in CTRL low (+0) / high (+4) */
static void pin_cfg(uint32_t port,int pin,uint32_t nib){
  volatile uint32_t*r=(volatile uint32_t*)(port+(pin<8?0:4)); int sh=(pin&7)*4;
  *r=(*r&~(0xFu<<sh))|(nib<<sh); }
#define AF_PP 0xBu   /* alt push-pull, 50 MHz */
#define OUT_PP 0x2u  /* output push-pull, 2 MHz */
#define IN_PULL 0x8u
static uint32_t cpu_hz=72000000u;
void delay_ms(uint32_t ms){            /* polled SysTick: exact milliseconds at the known core clock */
  R32(0xE000E014u)=cpu_hz/1000u-1u; R32(0xE000E018u)=0; R32(0xE000E010u)=5u;
  while(ms){ if(R32(0xE000E010u)&0x10000u) ms--; }
  R32(0xE000E010u)=0; }
uint32_t board_ms(void){                 /* milliseconds from the Cortex-M4 cycle counter (wraps every ~89 s at 48 MHz) */
  static int on; static uint32_t last, rem, acc;          /* accumulates, so the counter wrapping does not matter */
  if(!on){ R32(0xE000EDFCu)|=1u<<24; R32(0xE0001004u)=0; R32(0xE0001000u)|=1u; on=1; last=0; }
  uint32_t c=R32(0xE0001004u), k=cpu_hz/1000u; rem+=c-last; last=c; acc+=rem/k; rem%=k; return acc; }
void lcd_cmd(uint16_t reg){ R16(LCD_CMD)=reg; }
void lcd_dat(uint16_t v){ R16(LCD_DAT)=v; }
void board_lcd_id(uint16_t id[3]){
  for(int i=0;i<3;i++){ lcd_cmd((uint16_t)(0x0400+i)); id[i]=R16(LCD_DAT); }
}
uint32_t buttons(void){ uint32_t v=R32(GPIOC+0x08); return ((v>>9)&1u)|((v>>8)&1u)<<1|((v>>7)&1u)<<2; }  /* bit0 left(PC9) bit1 ok(PC8) bit2 right(PC7) */
int board_xtal;      /* 1 = core clock comes from the 12 MHz crystal (x4 PLL = 48 MHz); 0 = still on the internal RC oscillator */
/* The internal oscillator is only good to about 1 %, which smears the 150 kHz receive signal across the spectrum.
   Stock runs from the 12 MHz crystal (Y1); do the same, but at 48 MHz so every other timing in this firmware is unchanged. */
static int xtal_pll(void){
  uint32_t t;
  R32(CRM+0x00)|=(1u<<16); for(t=2000000;t&&!(R32(CRM+0x00)&(1u<<17));t--){}          /* HEXT on, wait stable */
  if(!(R32(CRM+0x00)&(1u<<17))) return 0;
  R32(CRM+0x00)&=~(1u<<24); for(t=200000;t&&(R32(CRM+0x00)&(1u<<25));t--){}           /* PLL off before reconfiguring */
  R32(CRM+0x04)=(R32(CRM+0x04)&~((1u<<17)|(0xFu<<18)|(3u<<29)|(1u<<31)))|(1u<<16)|(2u<<18);   /* PLL = HEXT x 4, low range */
  R32(CRM+0x00)|=(1u<<24); for(t=2000000;t&&!(R32(CRM+0x00)&(1u<<25));t--){}
  if(!(R32(CRM+0x00)&(1u<<25))) return 0;
  R32(CRM+0x04)=(R32(CRM+0x04)&~3u)|2u; for(t=200000;t&&((R32(CRM+0x04)>>2)&3u)!=2u;t--){}
  return ((R32(CRM+0x04)>>2)&3u)==2u; }
void board_init(void){
  /* run from internal 8 MHz oscillator: known state regardless of what the bootloader left */
  R32(CRM+0x00)|=1u; for(uint32_t t=200000;t && !(R32(CRM+0x00)&2u);t--){}
  R32(CRM+0x04)&=~3u; for(uint32_t t=200000;t && (R32(CRM+0x04)&0xCu);t--){}
  /* fixed bus clocks whatever the bootloader left: AHB /1, APB1 /2 (24 MHz), APB2 /1 (48 MHz), ADC clock = APB2/8 = 6 MHz */
  R32(CRM+0x04)=(R32(CRM+0x04)&~((0xFu<<4)|(7u<<8)|(7u<<11)|(3u<<14)|(1u<<28)))|(4u<<8)|(3u<<14);
  R32(CRM+0x14)|=(1u<<8);                                   /* AHB: XMC clock */
  R32(CRM+0x18)|=(1u<<0)|(1u<<2)|(1u<<4)|(1u<<5)|(1u<<6);   /* APB2: IOMUX, GPIOA, C, D, E */
  /* buttons PC7..PC9: input, pull-down */
  for(int p=7;p<=9;p++) pin_cfg(GPIOC,p,IN_PULL);
  R32(GPIOC+0x14)=(7u<<7);
  /* XMC 16-bit bus: D0-15, NOE=PD4, NWE=PD5, NE1=PD7, A16=PD11 */
  static const uint8_t pd[]={0,1,4,5,7,8,9,10,11,14,15};
  for(unsigned i=0;i<sizeof pd;i++) pin_cfg(GPIOD,pd[i],AF_PP);
  for(int p=7;p<=15;p++) pin_cfg(GPIOE,p,AF_PP);
  R32(IOMUX+0x1C)|=0x400u;                                  /* same remap bit the stock fw sets */
  int hick=((R32(CRM+0x04)>>2)&3u)==0;
  if(hick){ /* The internal oscillator is 48 MHz with an optional /6. Stock code (and evidently the bootloader) selects the
               undivided 48 MHz, which is why the 8 MHz assumption made every delay 6x short. Select it explicitly and
               read the bits back so the timebase always matches the real clock. */
    R32(CRM+0x30)|=(1u<<25);                 /* MISC1.HICKDIV: 48 MHz */
    R32(CRM+0x54)|=(1u<<9);                  /* MISC3.HICK_TO_SCLK */
    cpu_hz=((R32(CRM+0x30)>>25)&1u)&&((R32(CRM+0x54)>>9)&1u)?48000000u:8000000u; }
  R32(XMC_BTR1)=hick?0x0FF00211u:0x0FF00FF6u;                /* short bus cycle on the internal oscillator (proven at 48 MHz), stock timing otherwise */
  R32(XMC_BCR1)=0x00001091u;                                /* enable, 16-bit, write enable */
  /* LCD reset on PD13: low, high (as stock) */
  pin_cfg(GPIOD,13,OUT_PP);
  R32(GPIOD+0x14)=(1u<<13); delay_ms(20);
  R32(GPIOD+0x10)=(1u<<13); delay_ms(120);
  board_xtal=xtal_pll();
  /* backlight: PA2 (TMR2 CH3 PWM in stock, active high) - drive fully on */
  pin_cfg(GPIOA,2,OUT_PP); R32(GPIOA+0x10)=(1u<<2);          /* full on until the saved brightness is applied */
}

/* Backlight brightness, the way stock does it (0x0801b44c): TMR2 channel 3 PWM on PA2, period 2000 counts at about 1 kHz.
   Stock's own range tops out at 1000 of 2000 counts (its "pwm 1.0"), so level 5 here = stock maximum. */
#define TMR2 0x40000000u
void board_backlight(int level){             /* 1..5 */
  static const uint16_t duty[6]={0,150,300,500,750,1000};
  if(level<1) level=1; if(level>5) level=5;
  R32(CRM+0x1C)|=1u;                                                   /* TMR2 clock */
  R32(TMR2+0x28)=23u; R32(TMR2+0x2C)=1999u;                            /* 48 MHz / 24 / 2000 = 1 kHz */
  R32(TMR2+0x1C)=(R32(TMR2+0x1C)&~0xFFu)|0x68u;                        /* channel 3: PWM mode 1, preload */
  R32(TMR2+0x3C)=duty[level];
  R32(TMR2+0x20)|=(1u<<8); R32(TMR2+0x14)=1u; R32(TMR2+0x00)|=0x81u;   /* output on, load, run */
  pin_cfg(GPIOA,2,AF_PP); }
/* Battery voltage, the way stock's "vbat" does it (0x08023f9c): ADC2 channel 10 (PC0), half the cell voltage,
   mV = reading x 6600 / 4096 (stock: sum of 100 readings x 33 >> 11). */
#define ADC2 0x40012800u
unsigned board_batt_mv(void){
  static int up;
  if(!up){ R32(CRM+0x18)|=(1u<<4)|(1u<<10); pin_cfg(GPIOC,0,0x0u);     /* PC0 analog */
    R32(ADC2+0x08)=1u; delay_ms(2);
    R32(ADC2+0x08)|=(1u<<3); for(uint32_t t=100000;t&&(R32(ADC2+0x08)&(1u<<3));t--){}
    R32(ADC2+0x08)|=(1u<<2); for(uint32_t t=1000000;t&&(R32(ADC2+0x08)&(1u<<2));t--){}
    R32(ADC2+0x04)=0; R32(ADC2+0x0C)=7u; R32(ADC2+0x2C)=0; R32(ADC2+0x34)=10u;   /* channel 10, longest sampling time */
    R32(ADC2+0x08)=1u|(7u<<17)|(1u<<20); up=1; }
  uint32_t sum=0; int n=0;
  for(int i=0;i<16;i++){ R32(ADC2+0x00)=0; R32(ADC2+0x08)|=(1u<<22); uint32_t t=200000; while(!(R32(ADC2+0x00)&2u)&&--t){} if(!t) break; sum+=R32(ADC2+0x4C)&0xFFFu; n++; }
  if(!n) return 0;
  return (unsigned)((sum*6600u/(unsigned)n)>>12); }
