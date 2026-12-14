/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#pragma once
#include <stdint.h>
void rf_init(int mode);            /* -1 = follow the strap, 0 = MAX2870 driver, 1 = LMX2572 driver */
int  rf_carrier(unsigned khz);     /* 0 = off. Returns 1 if a carrier is on. Only >= 23.5 MHz so far. */
int  rf_strap(void);               /* driver in use: 1 = LMX2572, 0 = MAX2870 */
int  rf_strap_pd(void);            /* PC12 read with pull-down (what stock uses) */
int  rf_strap_pu(void);            /* PC12 read with pull-up */
unsigned rf_pins(void);            /* bit0 PD3, bit1 PD12, bit2 PB14 */
unsigned rf_lmx_readback(int which,unsigned reg);
void rf_gain(int n);
int  rf_listen(unsigned lo_khz);    /* receive only: LO synthesizer at lo_khz, source synthesizer off. 1 if tuned */               /* receive gain selector 0..3 (PC1/PC2), as stock */
