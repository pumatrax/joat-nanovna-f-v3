/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#include "gfx.h"
#include "hal.h"
extern const uint16_t lcd_init_tab[];
static const char fchars[]=" -./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ+%()=><,!?";
static const uint8_t font[][5]={
 {0,0,0,0,0},{0x08,0x08,0x08,0x08,0x08},{0,0x60,0x60,0,0},{0x20,0x10,0x08,0x04,0x02},
 {0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},
 {0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},{0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},
 {0,0x36,0x36,0,0},
 {0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},
 {0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0,0x41,0x7F,0x41,0},{0x20,0x40,0x41,0x3F,0x01},
 {0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
 {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},
 {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},
 {0x61,0x51,0x49,0x45,0x43},
 {0x08,0x08,0x3E,0x08,0x08},{0x23,0x13,0x08,0x64,0x62},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},{0x14,0x14,0x14,0x14,0x14},
 {0x41,0x22,0x14,0x08,0},{0x08,0x14,0x22,0x41,0},{0,0x50,0x30,0,0},{0,0,0x5F,0,0},{0x02,0x01,0x51,0x09,0x06} };
/* screen mirror: when gfx_mirror is set, every drawing call is also sent as a small command (see viewer/joatview.py) */
void (*gfx_mirror)(const uint8_t*b,int n);
static int mute;
static uint8_t* w16(uint8_t*p,int v){ *p++=(uint8_t)v; *p++=(uint8_t)(v>>8); return p; }
static void mir(const uint8_t*b,uint8_t*e){ if(gfx_mirror&&!mute) gfx_mirror(b,(int)(e-b)); }
void gfx_mirror_header(void){ static const uint8_t h[9]={0xA5,0x5A,'J','V',1,0x20,0x03,0xE0,0x01}; if(gfx_mirror) gfx_mirror(h,9); }
static int glyph(char c){ for(int i=0;fchars[i];i++) if(fchars[i]==c) return i; return 0; }
static void window(int x,int y,int w,int h){
  int xe=x+w-1, ye=y+h-1;
  lcd_cmd(0x2A00); lcd_dat(x>>8); lcd_cmd(0x2A01); lcd_dat(x&0xFF); lcd_cmd(0x2A02); lcd_dat(xe>>8); lcd_cmd(0x2A03); lcd_dat(xe&0xFF);
  lcd_cmd(0x2B00); lcd_dat(y>>8); lcd_cmd(0x2B01); lcd_dat(y&0xFF); lcd_cmd(0x2B02); lcd_dat(ye>>8); lcd_cmd(0x2B03); lcd_dat(ye&0xFF);
  lcd_cmd(0x2C00); }
void gfx_fill(int x,int y,int w,int h,uint16_t c){
  if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;} if(x+w>LCD_W)w=LCD_W-x; if(y+h>LCD_H)h=LCD_H-y; if(w<=0||h<=0)return;
  if(gfx_mirror&&!mute){ uint8_t b[11],*p=b; *p++=1; p=w16(p,x); p=w16(p,y); p=w16(p,w); p=w16(p,h); p=w16(p,c); mir(b,p); }
  window(x,y,w,h); for(int32_t n=(int32_t)w*h;n>0;n--) lcd_dat(c); }
void gfx_frame(int x,int y,int w,int h,int th,uint16_t c){ gfx_fill(x,y,w,th,c); gfx_fill(x,y+h-th,w,th,c); gfx_fill(x,y,th,h,c); gfx_fill(x+w-th,y,th,h,c); }
int gfx_textw(const char*t,int s){ int n=0; while(*t++)n++; return n*6*s; }
void gfx_text(int x,int y,const char*t,int s,uint16_t fg,uint16_t bg){
  for(;*t;t++,x+=6*s){ if(x<0||x+6*s>LCD_W||y<0||y+8*s>LCD_H) continue;
    if(gfx_mirror&&!mute){ uint8_t b[11],*p=b; *p++=2; p=w16(p,x); p=w16(p,y); *p++=(uint8_t)s; p=w16(p,fg); p=w16(p,bg); *p++=(uint8_t)*t; mir(b,p); }
    const uint8_t*g=font[glyph(*t)]; window(x,y,6*s,8*s);
    for(int r=0;r<8;r++) for(int a=0;a<s;a++) for(int col=0;col<6;col++){
      uint16_t px=(col<5&&r<7&&((g[col]>>r)&1))?fg:bg; for(int b=0;b<s;b++) lcd_dat(px);} } }
void gfx_line(int x0,int y0,int x1,int y1,int th,uint16_t c){
  int dx=x1>x0?x1-x0:x0-x1, dy=y1>y0?y1-y0:y0-y1, sx=x0<x1?1:-1, sy=y0<y1?1:-1, e=dx-dy;
  if(dy==0){ gfx_fill(x0<x1?x0:x1,y0,dx+1,th,c); return; } if(dx==0){ gfx_fill(x0,y0<y1?y0:y1,th,dy+1,c); return; }
  if(gfx_mirror&&!mute){ uint8_t b[12],*p=b; *p++=3; p=w16(p,x0); p=w16(p,y0); p=w16(p,x1); p=w16(p,y1); *p++=(uint8_t)th; p=w16(p,c); mir(b,p); }
  mute++;
  for(;;){ gfx_fill(x0,y0,th,th,c); if(x0==x1&&y0==y1)break; int e2=2*e; if(e2>-dy){e-=dy;x0+=sx;} if(e2<dx){e+=dx;y0+=sy;} }
  mute--; }
static void cpix(int x,int y,int kx,int ky,int kr,uint16_t c){ int32_t dx=x-kx,dy=y-ky; if(dx*dx+dy*dy<=(int32_t)kr*kr) gfx_fill(x,y,1,1,c); }
void gfx_circle_clip(int cx,int cy,int r,int kx,int ky,int kr,uint16_t c){
  int x=r,y=0,e=1-r;
  if(gfx_mirror&&!mute){ uint8_t b[15],*p=b; *p++=4; p=w16(p,cx); p=w16(p,cy); p=w16(p,r); p=w16(p,kx); p=w16(p,ky); p=w16(p,kr); p=w16(p,c); mir(b,p); }
  mute++;
  while(x>=y){
    cpix(cx+x,cy+y,kx,ky,kr,c);cpix(cx-x,cy+y,kx,ky,kr,c);cpix(cx+x,cy-y,kx,ky,kr,c);cpix(cx-x,cy-y,kx,ky,kr,c);
    cpix(cx+y,cy+x,kx,ky,kr,c);cpix(cx-y,cy+x,kx,ky,kr,c);cpix(cx+y,cy-x,kx,ky,kr,c);cpix(cx-y,cy-x,kx,ky,kr,c);
    y++; if(e<0) e+=2*y+1; else { x--; e+=2*(y-x)+1; } }
  mute--; }
void gfx_lcd_init(void){
  for(const uint16_t*p=lcd_init_tab;;p+=2){
    if(p[0]==0xFFFF){ if(p[1]==0xFFFF)break; delay_ms(p[1]); continue; }
    lcd_cmd(p[0]); if(p[1]!=0xFFFE) lcd_dat(p[1]); }
  delay_ms(50); }
