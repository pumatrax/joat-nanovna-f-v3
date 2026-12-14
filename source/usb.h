/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#pragma once
#include <stdint.h>
/* Minimal USB CDC-ACM (virtual serial port) for the AT32F403 USB device block (STM32F1-compatible registers). */
void usb_init(void);                     /* clocks, re-enumeration pulse, IRQ on */
int  usb_ready(void);                    /* configured by the host and the port is open (DTR set) */
int  usb_write(const uint8_t*b,int n);   /* queue n bytes for the host: all or nothing, 1 = queued */
int  usb_tx_empty(void);
int  usb_getc(void);                     /* next byte from the host, -1 if none */
