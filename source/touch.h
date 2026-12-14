/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#pragma once
#include <stdint.h>
void touch_init(void);
int  touch_pen(void);                         /* 1 while the panel is pressed */
int  touch_raw(int *rx,int *ry);              /* averaged raw 12-bit reading; 0 if the pen lifted meanwhile */
void touch_raw_any(int *rx,int *ry);        /* same reading whether or not the pen line reports a press (diagnostics) */
