/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#pragma once
#include <stdint.h>
void rx_init(void);
int  rx_ratio(float*re,float*im);   /* one raw reflection reading (10 ms). 0 ok, 1 timeout, 2 no reference, 3 clipped */
int  rx_ack(void);                  /* bit0 clock generator A answered, bit1 clock generator B */
void rx_lowsrc(unsigned khz);
int  rx_power(float*db);
int  rx_ratio_n(float*re,float*im,int fast);   /* fast: half-length blocks, 6.5 ms instead of 10 ms, about 3 dB more noise */
float rx_blk_peak(const uint16_t*x,int n,int*clip);   /* peak 100-sample block power, dB */            /* port 2, receive only: IF power in dB (ADC units). 0 ok, 1 timeout, 3 clipped */        /* low-band signal source on clock generator B (0 = off) */
