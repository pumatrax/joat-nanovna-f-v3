/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#pragma once
#include <stdint.h>
#define LCD_W 800
#define LCD_H 480
#define RGB(r,g,b) (uint16_t)((((r)&0xF8)<<8)|(((g)&0xFC)<<3)|((b)>>3))
void gfx_fill(int x,int y,int w,int h,uint16_t c);
void gfx_text(int x,int y,const char*t,int s,uint16_t fg,uint16_t bg);
int  gfx_textw(const char*t,int s);
void gfx_line(int x0,int y0,int x1,int y1,int th,uint16_t c);
void gfx_circle_clip(int cx,int cy,int r,int kx,int ky,int kr,uint16_t c); /* circle, only pixels inside disc (kx,ky,kr) */
void gfx_frame(int x,int y,int w,int h,int th,uint16_t c);
void gfx_lcd_init(void);
extern void (*gfx_mirror)(const uint8_t*b,int n);   /* screen mirror sink (USB); NULL = off */
void gfx_mirror_header(void);
