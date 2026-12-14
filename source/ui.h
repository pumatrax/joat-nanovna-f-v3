/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#pragma once
enum { EV_NONE, EV_LEFT, EV_RIGHT, EV_OK, EV_TOUCH };
void ui_start(void);              /* splash, then band grid */
void ui_splash(void);
void ui_home(void);
void ui_event(int ev,int x,int y);
extern void (*ui_touch_cal_hook)(void);   /* set by the board code; run from Menu > Touch Calibration */
extern int (*ui_rf_hook)(unsigned khz);
extern const char *ui_about_text;
extern void (*ui_diag_hook)(void);
extern const char *(*ui_rfdrv_hook)(int press);
extern int ui_rx_mode;
int ui_band_active(void);
int ui_gain(void);
extern int (*ui_meas_hook)(unsigned khz,float*re,float*im);
int ui_sweep_step(void);
int ui_fast(void);
extern uint32_t (*ui_ms_hook)(void);
extern int (*ui_scan_hook)(unsigned khz,int side,int gain,float*db);
extern int (*ui_store_write)(int slot,const void*buf,unsigned len);
extern const void*(*ui_store_ptr)(int slot);
extern void (*ui_bl_hook)(int level);
extern unsigned (*ui_batt_hook)(void);
void ui_batt_refresh(void);
void ui_qr(int x,int y,int m);   /* J0AT.COM QR code, (25*m) px square */
void ui_redraw(void);              /* draw the current screen again from scratch */
