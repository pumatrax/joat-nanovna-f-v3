/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
/* Minimal USB CDC-ACM device for the AT32F403 (its USB device block is register-compatible with the STM32F103 one,
   which is what stock fw 0.6.0 drives through the ST HAL: base 0x40005C00, packet memory 0x40006000, IRQ 20).
   One control endpoint, bulk IN/OUT on EP1, an unused interrupt endpoint on EP2. Interrupt driven. */
#include "usb.h"
#include "hal.h"

#define USBB   0x40005C00u
#define EPR(n) (*(volatile uint32_t*)(USBB+4u*(n)))
#define CNTR   (*(volatile uint32_t*)(USBB+0x40u))
#define ISTR   (*(volatile uint32_t*)(USBB+0x44u))
#define DADDR  (*(volatile uint32_t*)(USBB+0x4Cu))
#define BTABLE (*(volatile uint32_t*)(USBB+0x50u))
#define PMA    0x40006000u
#define BT(ep,k) (*(volatile uint32_t*)(PMA+((ep)*8u+(k))*2u))   /* k: 0 ADDR_TX, 2 COUNT_TX, 4 ADDR_RX, 6 COUNT_RX */
#define CRM    0x40021000u
#define R32(a) (*(volatile uint32_t*)(a))

#define ST_DIS 0u
#define ST_STALL 1u
#define ST_NAK 2u
#define ST_VALID 3u
#define I_CTR   0x8000u
#define I_RESET 0x0400u

#define EP0_TX 0x40u
#define EP0_RX 0x80u
#define EP1_TX 0xC0u
#define EP1_RX 0x100u
#define EP2_TX 0x140u
#define RX64   0x8400u                     /* COUNT_RX: 32-byte blocks x 2 = 64 bytes */

/* ---------- descriptors ---------- */
static const uint8_t dev_desc[18]={18,1,0x00,0x02,0x02,0x00,0x00,64,0x83,0x04,0x40,0x57,0x00,0x02,1,2,3,1};   /* VID 0483 PID 5740, as stock */
static const uint8_t cfg_desc[67]={
  9,2,67,0,2,1,0,0x80,50,
  9,4,0,0,1,0x02,0x02,0x01,0,                 /* interface 0: CDC control */
  5,0x24,0x00,0x10,0x01,                      /* header */
  5,0x24,0x01,0x00,0x01,                      /* call management */
  4,0x24,0x02,0x02,                           /* ACM: line coding + control line state */
  5,0x24,0x06,0x00,0x01,                      /* union: 0 controls 1 */
  7,5,0x82,0x03,8,0,255,                      /* EP2 IN interrupt (never sends) */
  9,4,1,0,2,0x0A,0x00,0x00,0,                 /* interface 1: CDC data */
  7,5,0x01,0x02,64,0,0,                       /* EP1 OUT bulk */
  7,5,0x81,0x02,64,0,0 };                     /* EP1 IN bulk */
static const uint8_t str0[4]={4,3,0x09,0x04};
static const uint8_t str1[10]={10,3,'J',0,'0',0,'A',0,'T',0};
static const uint8_t str2[34]={34,3,'J',0,'o',0,'A',0,'T',0,' ',0,'S',0,'D',0,'R',0,' ',0,'N',0,'a',0,'n',0,'o',0,'V',0,'N',0,'A',0};
static const uint8_t str3[18]={18,3,'J',0,'0',0,'A',0,'T',0,'V',0,'N',0,'A',0,'1',0};

/* ---------- state ---------- */
static volatile uint8_t cfg, dtr, tx_busy;
static uint8_t addr_pend, ep0_req, ep0_zlp;
static const uint8_t *ep0_p; static uint16_t ep0_n;
static uint8_t line[7]={0x00,0xC2,0x01,0x00,0,0,8};       /* 115200 8N1 (ignored) */
static uint8_t ep0_buf[8];
#define TXN 2048u
static uint8_t txb[TXN]; static volatile uint16_t t_head, t_tail;
#define RXN 128u
static uint8_t rxb[RXN]; static volatile uint16_t r_head, r_tail;

/* ---------- packet memory: 16 bits used in each 32-bit word ---------- */
static void pma_wr(uint16_t a,const uint8_t*s,int n){ volatile uint32_t*p=(volatile uint32_t*)(PMA+a*2u);
  for(int i=0;i<n;i+=2) *p++=(uint32_t)s[i]|((i+1<n)?(uint32_t)s[i+1]<<8:0u); }
static void pma_rd(uint16_t a,uint8_t*d,int n){ volatile uint32_t*p=(volatile uint32_t*)(PMA+a*2u);
  for(int i=0;i<n;i+=2){ uint32_t w=*p++; d[i]=(uint8_t)w; if(i+1<n) d[i+1]=(uint8_t)(w>>8); } }

/* ---------- endpoint registers: toggle bits flip when written with 1, CTR bits clear when written with 0 ---------- */
static void ep_set(int ep,uint16_t ta,uint16_t rx,uint16_t tx){      /* type/addr, both STATs, both DTOGs back to 0 */
  uint32_t v=EPR(ep), want=((uint32_t)rx<<12)|((uint32_t)tx<<4); EPR(ep)=ta|0x8080u|((v^want)&0x7070u); }
static void stat_tx(int ep,uint16_t s){ uint32_t v=EPR(ep); EPR(ep)=((v&0x0F3Fu)^((uint32_t)s<<4))|0x8080u; }
static void stat_rx(int ep,uint16_t s){ uint32_t v=EPR(ep); EPR(ep)=((v&0x3F0Fu)^((uint32_t)s<<12))|0x8080u; }
static void clr_rx(int ep){ uint32_t v=EPR(ep); EPR(ep)=(v&0x0F0Fu)|0x0080u; }
static void clr_tx(int ep){ uint32_t v=EPR(ep); EPR(ep)=(v&0x0F0Fu)|0x8000u; }

/* ---------- control endpoint ---------- */
static void ep0_next(void){ uint16_t k=ep0_n>64?64:ep0_n; pma_wr(EP0_TX,ep0_p,k); BT(0,2)=k; ep0_p+=k; ep0_n-=k; stat_tx(0,ST_VALID); }
static void ep0_send(const uint8_t*p,uint16_t n,uint16_t wlen){ if(n>wlen) n=wlen; ep0_zlp=(n<wlen&&n&&(n%64)==0); ep0_p=p; ep0_n=n; ep0_next(); }
static void ep0_stall(void){ stat_tx(0,ST_STALL); }

static void configure(void){
  BT(1,0)=EP1_TX; BT(1,2)=0; BT(1,4)=EP1_RX; BT(1,6)=RX64; ep_set(1,0x0001u,ST_VALID,ST_NAK);   /* bulk */
  BT(2,0)=EP2_TX; BT(2,2)=0; BT(2,4)=0; BT(2,6)=0; ep_set(2,0x0602u,ST_DIS,ST_NAK);               /* interrupt */
  tx_busy=0; }

static void setup(void){
  static uint8_t two[2]; uint8_t*s=ep0_buf; pma_rd(EP0_RX,s,8);
  uint8_t rt=s[0], rq=s[1]; uint16_t val=(uint16_t)(s[2]|s[3]<<8), len=(uint16_t)(s[6]|s[7]<<8);
  ep0_req=0; two[0]=two[1]=0;
  if((rt&0x60)==0x00){                                           /* standard */
    switch(rq){
      case 6: { uint8_t t=(uint8_t)(val>>8), i=(uint8_t)val;     /* GET_DESCRIPTOR */
        if(t==1) ep0_send(dev_desc,sizeof dev_desc,len);
        else if(t==2) ep0_send(cfg_desc,sizeof cfg_desc,len);
        else if(t==3&&i==0) ep0_send(str0,sizeof str0,len);
        else if(t==3&&i==1) ep0_send(str1,sizeof str1,len);
        else if(t==3&&i==2) ep0_send(str2,sizeof str2,len);
        else if(t==3&&i==3) ep0_send(str3,sizeof str3,len);
        else ep0_stall(); break; }
      case 5: addr_pend=(uint8_t)(val&0x7F); ep0_send(0,0,0); break;         /* SET_ADDRESS: applied after the status stage */
      case 9: cfg=(uint8_t)val; if(cfg) configure(); ep0_send(0,0,0); break; /* SET_CONFIGURATION */
      case 8: two[0]=cfg; ep0_send(two,1,len); break;                        /* GET_CONFIGURATION */
      case 0: ep0_send(two,2,len); break;                                    /* GET_STATUS */
      case 10: ep0_send(two,1,len); break;                                   /* GET_INTERFACE */
      case 1: case 3: case 11: ep0_send(0,0,0); break;                       /* CLEAR/SET_FEATURE, SET_INTERFACE */
      default: ep0_stall(); }
  } else if((rt&0x60)==0x20){                                    /* class (CDC) */
    switch(rq){
      case 0x20: ep0_req=0x20; break;                            /* SET_LINE_CODING: 7 data bytes follow */
      case 0x21: ep0_send(line,7,len); break;                    /* GET_LINE_CODING */
      case 0x22: dtr=(uint8_t)(val&1); ep0_send(0,0,0); break;   /* SET_CONTROL_LINE_STATE */
      default: ep0_send(0,0,0); }                                /* SEND_BREAK etc: accept */
  } else ep0_stall();
  stat_rx(0,ST_VALID); }

static void bus_reset(void){
  BTABLE=0;
  BT(0,0)=EP0_TX; BT(0,2)=0; BT(0,4)=EP0_RX; BT(0,6)=RX64;
  ep_set(0,0x0200u,ST_VALID,ST_NAK);                              /* control */
  DADDR=0x80u; cfg=0; dtr=0; tx_busy=0; addr_pend=0; ep0_n=0; ep0_zlp=0; ep0_req=0; }

/* ---------- bulk IN: feed the host from the ring ---------- */
static void kick(void){                                          /* call with the USB IRQ masked or from the ISR */
  if(!cfg||tx_busy) return; uint16_t h=t_head, t=t_tail; if(h==t) return;
  uint8_t pk[64]; int k=0; while(t!=h&&k<64){ pk[k++]=txb[t]; t=(uint16_t)((t+1u)%TXN); }
  pma_wr(EP1_TX,pk,k); BT(1,2)=(uint32_t)k; t_tail=t; tx_busy=1; stat_tx(1,ST_VALID); }

void USB_LP_IRQHandler(void){
  for(int guard=0;guard<16;guard++){
    uint32_t s=ISTR;
    if(s&I_RESET){ ISTR=(uint16_t)~I_RESET; bus_reset(); continue; }
    if(!(s&I_CTR)) break;
    int ep=(int)(s&0xFu); uint32_t v=EPR(ep);
    if(v&0x8000u){                                               /* OUT / SETUP */
      if(ep==0){ if(v&0x0800u){ clr_rx(0); setup(); }
        else { uint16_t n=(uint16_t)(BT(0,6)&0x3FFu); clr_rx(0);
          if(ep0_req==0x20&&n>=7){ pma_rd(EP0_RX,line,7); ep0_req=0; ep0_send(0,0,0); }
          stat_rx(0,ST_VALID); } }
      else if(ep==1){ uint8_t b[64]; uint16_t n=(uint16_t)(BT(1,6)&0x3FFu); if(n>64) n=64; pma_rd(EP1_RX,b,n); clr_rx(1);
        for(uint16_t i=0;i<n;i++){ uint16_t nh=(uint16_t)((r_head+1u)%RXN); if(nh==r_tail) break; rxb[r_head]=b[i]; r_head=nh; }
        stat_rx(1,ST_VALID); }
      else clr_rx(ep); }
    if(v&0x0080u){                                               /* IN done */
      clr_tx(ep);
      if(ep==0){ if(addr_pend){ DADDR=0x80u|addr_pend; addr_pend=0; }
        if(ep0_n||ep0_zlp){ if(!ep0_n) ep0_zlp=0; ep0_next(); } }
      else if(ep==1){ tx_busy=0; kick(); } } }
  ISTR=(uint16_t)~(0x4000u|0x2000u|0x1000u|0x0800u|0x0200u|0x0100u); }   /* clear the event flags we do not use */

/* ---------- API ---------- */
#define NVIC_ISER0 (*(volatile uint32_t*)0xE000E100u)
#define NVIC_ICER0 (*(volatile uint32_t*)0xE000E180u)
static void irq_off(void){ NVIC_ICER0=(1u<<20); __asm__ volatile("dsb\nisb"); }
static void irq_on(void){ NVIC_ISER0=(1u<<20); }

void usb_init(void){
  /* 48 MHz USB clock: the PLL already runs at 48 MHz on the crystal (divider /1); on the internal oscillator use HICK 48 MHz */
  if(board_xtal) R32(CRM+0x04)=(R32(CRM+0x04)&~((1u<<23)|(1u<<27)))|(1u<<22);
  else R32(CRM+0x54)|=(1u<<8);                                   /* MISC3.HICK_TO_USB */
  /* pull D+ low for 20 ms so the host sees a disconnect after the bootloader (fixed pull-up on the board) */
  uint32_t c=R32(0x40010804u); R32(0x40010804u)=(c&~(0xFu<<16))|(0x2u<<16); R32(0x40010814u)=(1u<<12);
  delay_ms(20); R32(0x40010804u)=(R32(0x40010804u)&~(0xFu<<16))|(0x4u<<16);
  R32(CRM+0x1C)|=(1u<<23); R32(CRM+0x10)|=(1u<<23); R32(CRM+0x10)&=~(1u<<23);   /* USB clock on, block reset */
  CNTR=1u; delay_ms(1);                                          /* power up (PDWN off), still in reset */
  CNTR=0u; ISTR=0u; BTABLE=0u;
  CNTR=I_CTR|I_RESET;
  irq_on(); __asm__ volatile("cpsie i"); }

int usb_ready(void){ return cfg&&dtr; }
int usb_tx_empty(void){ return t_head==t_tail&&!tx_busy; }
int usb_write(const uint8_t*b,int n){
  uint16_t h=t_head, t=t_tail, used=(uint16_t)((h+TXN-t)%TXN);
  if(!cfg||n>(int)(TXN-1u-used)) return 0;
  for(int i=0;i<n;i++){ txb[h]=b[i]; h=(uint16_t)((h+1u)%TXN); }
  t_head=h;
  irq_off(); kick(); irq_on();
  return 1; }
int usb_getc(void){ if(r_tail==r_head) return -1; int c=rxb[r_tail]; r_tail=(uint16_t)((r_tail+1u)%RXN); return c; }
