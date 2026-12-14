/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#include "hal.h"
#include "gfx.h"
#include "ui.h"
#include "touch.h"
#include "rf.h"
#include "rx.h"
#include "store.h"
#include "usb.h"
#include "otm8009a_init.h"
#define POLL_MS 5
#define DEBOUNCE 4
#define REPEAT_FIRST 700
#define REPEAT_NEXT 300
#define BG RGB(14,18,24)
#define TXT RGB(235,240,245)
#define ACC RGB(0,230,120)
#define WARN RGB(255,120,40)
/* defaults measured on the Rev.D unit (2026-11-10); Menu > Touch Calibration overrides them until power-off */
static int cal_ok=1, cal_swap=0, cx0=315, cxd=3538, cy0=473, cyd=3186;   /* raw value at pixel 40, raw span for 720 / 400 px */
typedef struct { uint32_t magic; int32_t swap,x0,xd,y0,yd; uint32_t sum; } tcal_t;       /* touch calibration, storage slot 31 */
#define TC_MAGIC 0x4A544348u
static uint32_t tsum(const tcal_t*t){ return t->magic^(uint32_t)t->swap^(uint32_t)t->x0*3u^(uint32_t)t->xd*5u^(uint32_t)t->y0*7u^(uint32_t)t->yd*11u^0xA5A5u; }
static void tcal_load(void){ const tcal_t*t=store_ptr(31); if(t->magic!=TC_MAGIC||t->sum!=tsum(t)) return;
  if((t->xd>300||t->xd<-300)&&(t->yd>300||t->yd<-300)){ cal_swap=t->swap?1:0; cx0=t->x0; cxd=t->xd; cy0=t->y0; cyd=t->yd; } }
static int tcal_save(void){ tcal_t t={TC_MAGIC,cal_swap,cx0,cxd,cy0,cyd,0}; t.sum=tsum(&t); return store_write(31,&t,sizeof t); }
static char* put_i(char*p,int v){ char t[12]; int n=0; unsigned u; if(v<0){*p++='-';u=(unsigned)-v;} else u=(unsigned)v; do{t[n++]=(char)('0'+u%10);u/=10;}while(u); while(n)*p++=t[--n]; return p; }
static char* put_s(char*p,const char*s){ while(*s)*p++=*s++; return p; }
static void cross(int x,int y,uint16_t c){ gfx_fill(x-20,y-1,41,3,c); gfx_fill(x-1,y-20,3,41,c); }
static void status(int rx,int ry){ char t[40]; char*e=put_s(t,"PEN "); e=put_i(e,touch_pen()); e=put_s(e,"  RAW X "); e=put_i(e,rx); e=put_s(e,"  Y "); e=put_i(e,ry); e=put_s(e,"      "); *e=0; gfx_text(150,300,t,2,TXT,BG); }
/* wait for a steady press and return its raw reading; returns 0 if a button was pressed instead */
static int get_point(int*rx,int*ry){
  for(int n=0;;n++){ if(buttons()) { while(buttons()) delay_ms(10); return 0; }
    if(n%40==0){ int a,b; touch_raw_any(&a,&b); status(a,b); }          /* live readout, even if the pen line never fires */
    if(touch_pen()){ delay_ms(60); if(touch_pen()&&touch_raw(rx,ry)){ status(*rx,*ry); while(touch_pen()) delay_ms(10); delay_ms(150); return 1; } }
    delay_ms(5); } }
static void calibrate(void){
  static const int px[3]={40,760,760}, py[3]={40,40,440}; int rx[3],ry[3];
  gfx_fill(0,0,LCD_W,LCD_H,BG);
  gfx_text(150,180,"TOUCH CALIBRATION",4,ACC,BG);
  gfx_text(150,230,"TOUCH EACH CROSS AS IT APPEARS",2,TXT,BG);
  gfx_text(150,256,"USE A FINGERNAIL OR STYLUS. ANY BUTTON = SKIP",2,TXT,BG);
  for(int i=0;i<3;i++){ cross(px[i],py[i],ACC); if(!get_point(&rx[i],&ry[i])) return;   /* skipped: keep the current calibration */
    cross(px[i],py[i],RGB(60,70,80)); }
  int dx=rx[1]-rx[0], dy=ry[1]-ry[0]; int sw=(dx<0?-dx:dx)<(dy<0?-dy:dy);
  if(sw) for(int i=0;i<3;i++){ int t=rx[i]; rx[i]=ry[i]; ry[i]=t; }
  int nx0=rx[0], nxd=rx[1]-rx[0], ny0=ry[1], nyd=ry[2]-ry[1];
  int good=(nxd>300||nxd<-300)&&(nyd>300||nyd<-300);
  int saved=-1; if(good){ cal_swap=sw; cx0=nx0; cxd=nxd; cy0=ny0; cyd=nyd; cal_ok=1; saved=tcal_save(); }
  char t[64]; char*e;
  gfx_fill(0,170,LCD_W,150,BG);
  gfx_text(150,180,good?"CALIBRATION OK":"FAILED - KEPT OLD VALUES",4,good?ACC:WARN,BG);
  e=put_s(t,"SWAP "); e=put_i(e,cal_swap); e=put_s(e,"  X0 "); e=put_i(e,cx0); e=put_s(e,"  XD "); e=put_i(e,cxd); *e=0; gfx_text(150,236,t,3,TXT,BG);
  e=put_s(t,"Y0 "); e=put_i(e,cy0); e=put_s(e,"  YD "); e=put_i(e,cyd); *e=0; gfx_text(150,268,t,3,TXT,BG);
  if(good) gfx_text(150,312,saved?"NOT SAVED - STORAGE ERROR":"SAVED - KEPT AFTER POWER OFF",2,saved?WARN:ACC,BG);
  gfx_text(150,356,"TOUCH THE SCREEN OR PRESS A BUTTON",2,TXT,BG);
  int a,b; get_point(&a,&b); }
static int map_touch(int*x,int*y){ int rx,ry; if(!cal_ok||!touch_raw(&rx,&ry)) return 0;
  if(cal_swap){ int t=rx; rx=ry; ry=t; }
  *x=40+(rx-cx0)*720/cxd; *y=40+(ry-cy0)*400/cyd; return *x>=0&&*x<LCD_W&&*y>=0&&*y<LCD_H; }
static unsigned last_khz; static int last_err;
static int rf_off(unsigned khz){ last_khz=0; return rf_carrier(khz); }      /* UI calls this with 0 when a band screen closes */
static int meas(unsigned khz,float*re,float*im){                             /* tune, let the synthesizers settle, take one reading */
  unsigned d=khz>last_khz?khz-last_khz:last_khz-khz; int first=!last_khz||khz<last_khz||d>50000u;   /* long wait only when jumping back to the start or a big step (was: any step over 2 MHz, which slowed every point on wide bands) */
  if(!rf_carrier(khz)) return 9;
  int fast=ui_fast(); last_khz=khz; delay_ms(first?12:fast?1:3);
  int e=rx_ratio_n(re,im,fast); if(e==3) e=0;                                       /* clipping is not fatal */
  last_err=e; return e; }
static int scan_meas(unsigned khz,int side,int gain,float*db){   /* side 0: LO above (f + 44.99 MHz), 1: LO below */
  static unsigned last; unsigned lo=side?khz-44990u:khz+44990u;
  rf_gain(gain); if(!rf_listen(lo)) return 9;
  unsigned d=lo>last?lo-last:last-lo; last=lo; delay_ms(d>20000u?10:3);
  last_khz=0;                                                 /* the VNA screens must re-tune from scratch afterwards */
  return rx_power(db); }
static int drv_mode=-1;
static const char* rfdrv(int press){
  if(press){ drv_mode=drv_mode<0?1:drv_mode==1?0:-1; rf_off(0); rf_init(drv_mode); }
  return drv_mode<0?(rf_strap()?"RF DRIVER: AUTO (LMX)":"RF DRIVER: AUTO (MAX)"):drv_mode?"RF DRIVER: FORCE LMX":"RF DRIVER: FORCE MAX"; }
static char* put_h4(char*p,unsigned v){ for(int i=12;i>=0;i-=4){ unsigned d=(v>>i)&15u; *p++=(char)(d<10?'0'+d:'A'+d-10); } return p; }
static void diag(void){
  char t[64]; char*e;
  gfx_fill(0,0,LCD_W,LCD_H,BG); gfx_text(20,14,"JOAT SDR - V1.5 DIAGNOSTICS",3,ACC,BG);
  e=put_s(t,"STRAP PC12   PULL-DOWN "); e=put_i(e,rf_strap_pd()); e=put_s(e,"   PULL-UP "); e=put_i(e,rf_strap_pu()); *e=0; gfx_text(20,70,t,3,TXT,BG);
  e=put_s(t,"DRIVER IN USE  "); e=put_s(e,rf_strap()?"LMX2572":"MAX2870"); e=put_s(e,drv_mode<0?"  (AUTO)":"  (FORCED)"); *e=0; gfx_text(20,110,t,3,TXT,BG);
  if(rf_strap()){ unsigned a=rf_lmx_readback(1,44), b=rf_lmx_readback(2,44), c=rf_lmx_readback(1,125);
    e=put_s(t,"LMX READBACK  R44 "); e=put_h4(e,a); *e++=' '; e=put_h4(e,b); e=put_s(e,"  R125 "); e=put_h4(e,c); *e=0; gfx_text(20,150,t,3,TXT,BG); }
  else gfx_text(20,150,"LMX READBACK  (MAX DRIVER ACTIVE)",3,TXT,BG);
  e=put_s(t,"CLOCK GEN A "); e=put_s(e,(rx_ack()&1)?"OK":"NO ACK"); e=put_s(e,"   B "); e=put_s(e,(rx_ack()&2)?"OK":"NO ACK"); e=put_s(e,board_xtal?"   XTAL OK":"   XTAL FAIL"); *e=0; gfx_text(20,230,t,3,TXT,BG);
  e=put_s(t,"LAST RECEIVER STATUS "); e=put_i(e,last_err); e=put_s(e,"  (0 OK, 1 ADC, 2 NO SIGNAL)"); *e=0; gfx_text(20,270,t,2,TXT,BG);
  ui_qr(640,300,5); gfx_text(652,432,"J0AT.COM",2,ACC,BG);
  gfx_text(20,456,"TOUCH THE SCREEN OR PRESS A BUTTON TO GO BACK",2,WARN,BG);
  while(buttons()||touch_pen()) delay_ms(10);
  for(;;){ unsigned p=rf_pins();
    e=put_s(t,"PINS LIVE   PD3 "); e=put_i(e,p&1); e=put_s(e,"   PD12 "); e=put_i(e,(p>>1)&1); e=put_s(e,"   PB14 "); e=put_i(e,(p>>2)&1); *e=0; gfx_text(20,190,t,3,TXT,BG);
    if(buttons()||touch_pen()) break; delay_ms(100); }
  while(buttons()||touch_pen()) delay_ms(10); delay_ms(150); }
/* ---------- USB: screen mirror and remote control for viewer/joatview.py ---------- */
static int mir_resync;
static uint16_t panel_before[3], panel_after[3];
static void lcd_otm_init(void){
  unsigned n=sizeof otm_init/sizeof otm_init[0]-2;
  for(unsigned i=0;i<n;){
    uint16_t reg=otm_init[i++], count=otm_init[i++];
    if(reg==0xFFFF){ delay_ms(otm_init[i]); i+=count; continue; }
    lcd_cmd(reg);
    for(unsigned k=0;k<count;k++) lcd_dat(otm_init[i++]);
    if(reg==0xBD01){ lcd_cmd(0xBD02); lcd_dat(0x28); }
    if(reg==0x1100) delay_ms(120);
  }
}
static void mir_sink(const uint8_t*b,int n){               /* wait for room; if the host stops reading, drop out and redraw once it catches up */
  uint32_t t0=board_ms();
  while(!usb_write(b,n)){ if(!usb_ready()||board_ms()-t0>250u){ gfx_mirror=0; mir_resync=usb_ready(); return; } } }
static void mir_start(void){ gfx_mirror=mir_sink; gfx_mirror_header(); ui_redraw(); }
static void usb_task(void){
  static uint8_t cmd[5]; static int cn;
  if(gfx_mirror&&!usb_ready()){ gfx_mirror=0; mir_resync=0; }
  if(mir_resync&&usb_ready()&&usb_tx_empty()){ mir_resync=0; mir_start(); }
  int c;
  while((c=usb_getc())>=0){
    if(!cn&&c!='S'&&c!='X'&&c!='t'&&c!='b'&&c!='V'&&c!='I') continue;       /* ignore line endings and stray bytes */
    cmd[cn++]=(uint8_t)c;
    int need=cmd[0]=='t'?5:cmd[0]=='b'?2:1; if(cn<need) continue; cn=0;
    if(cmd[0]=='S'){ if(usb_ready()) mir_start(); }                 /* start mirroring: header, then the whole screen */
    else if(cmd[0]=='X'){ gfx_mirror=0; mir_resync=0; }             /* stop */
    else if(cmd[0]=='t'){ int x=cmd[1]|cmd[2]<<8, y=cmd[3]|cmd[4]<<8; if(x<LCD_W&&y<LCD_H) ui_event(EV_TOUCH,x,y); }   /* tap */
    else if(cmd[0]=='b'){ if(cmd[1]>=1&&cmd[1]<=3) ui_event(cmd[1]==1?EV_LEFT:cmd[1]==2?EV_OK:EV_RIGHT,0,0); }        /* button */
    else if(cmd[0]=='V'&&!gfx_mirror){ static const char v[]="JOAT OTM PANEL TEST V3\r\n"; usb_write((const uint8_t*)v,(int)sizeof v-1); }
    else if(cmd[0]=='I'&&!gfx_mirror){ char t[64],*p=t; p=put_s(p,"LCD PRE");
      for(int i=0;i<3;i++){ *p++=' '; p=put_h4(p,panel_before[i]); }
      p=put_s(p," POST"); for(int i=0;i<3;i++){ *p++=' '; p=put_h4(p,panel_after[i]); }
      *p++='\r'; *p++='\n'; usb_write((const uint8_t*)t,(int)(p-t)); } } }
int main(void){
  board_init(); board_lcd_id(panel_before); touch_init();
  if(panel_before[0]==0&&panel_before[1]==0x40&&panel_before[2]==0) lcd_otm_init(); else gfx_lcd_init();
  board_lcd_id(panel_after); rf_init(-1); rx_init(); usb_init();
  tcal_load(); ui_store_write=store_write; ui_store_ptr=store_ptr; ui_bl_hook=board_backlight; ui_batt_hook=board_batt_mv; ui_touch_cal_hook=calibrate; ui_rf_hook=rf_off; ui_meas_hook=meas; ui_diag_hook=diag; ui_scan_hook=scan_meas; ui_ms_hook=board_ms; ui_start();
  uint32_t stable=buttons(), cand=stable, cnt=0, held=0; int pen=0, pcnt=0, in_band=0;
  for(;;){
    usb_task();
    if(ui_band_active()){                    /* live sweep: one point per pass, inputs checked between points */
      ui_sweep_step();
      uint32_t b=buttons(); int x,y; static uint32_t pb; static int hold;
      if(!in_band){ in_band=1; pb=b; hold=0; }                     /* a button still held from the previous screen is not a new press */
      if(b&&b!=pb){ hold=0; ui_event((b&2)?EV_OK:(b&1)?EV_LEFT:EV_RIGHT,0,0); }
      else if(b&&(b==1||b==4)&&++hold>=20){ hold=15; ui_event(b==1?EV_LEFT:EV_RIGHT,0,0); }     /* hold left/right to repeat */
      pb=b; if(b) continue;
      else if(touch_pen()){ delay_ms(30); if(touch_pen()&&map_touch(&x,&y)){ while(touch_pen()) delay_ms(10); ui_event(EV_TOUCH,x,y); } }
      stable=buttons(); cand=stable; cnt=0; held=0; pen=0; pcnt=0;
      continue; }
    in_band=0;
    { static uint32_t idle; if(++idle>=3000u){ idle=0; ui_batt_refresh(); } }      /* about every 15 s on the home screen */
    uint32_t raw=buttons();
    if(raw!=cand){ cand=raw; cnt=0; } else if(cnt<DEBOUNCE) cnt++;
    if(cnt==DEBOUNCE && cand!=stable){
      uint32_t press=cand&~stable; stable=cand; held=0;
      if(press&2) ui_event(EV_OK,0,0); else if(press&1) ui_event(EV_LEFT,0,0); else if(press&4) ui_event(EV_RIGHT,0,0); }
    if(stable==1||stable==4){ held+=POLL_MS; if(held>=REPEAT_FIRST){ held-=REPEAT_NEXT; ui_event(stable==1?EV_LEFT:EV_RIGHT,0,0); } } else held=0;
    /* touch: one event per press, taken once the press has been steady for 30 ms */
    if(touch_pen()){ if(!pen && ++pcnt>=6){ int x,y; pen=1; if(map_touch(&x,&y)) ui_event(EV_TOUCH,x,y); } }
    else { pcnt=0; pen=0; }
    delay_ms(POLL_MS); } }
