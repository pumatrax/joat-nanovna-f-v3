/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#include <stdint.h>
#include <stddef.h>
extern uint32_t _estack,_sidata,_sdata,_edata,_sbss,_ebss;
int main(void);
void *memset(void*d,int c,size_t n){ uint8_t*p=d; while(n--)*p++=(uint8_t)c; return d; }
void *memcpy(void*d,const void*s,size_t n){ uint8_t*p=d; const uint8_t*q=s; while(n--)*p++=*q++; return d; }
void Default_Handler(void){ for(;;){} }
void USB_LP_IRQHandler(void) __attribute__((weak,alias("Default_Handler")));
void Reset_Handler(void){
  __asm__ volatile("cpsid i");
  *(volatile uint32_t*)0xE000E010u=0;
  for(int i=0;i<8;i++){ *(volatile uint32_t*)(0xE000E180u+4*i)=0xFFFFFFFFu; *(volatile uint32_t*)(0xE000E280u+4*i)=0xFFFFFFFFu; }
  *(volatile uint32_t*)0xE000ED08u=0x08010000u;
  *(volatile uint32_t*)0xE000ED88u|=(0xFu<<20);            /* enable FPU (CP10/CP11) */
  __asm__ volatile("dsb\nisb");
  for(uint32_t*s=&_sidata,*d=&_sdata;d<&_edata;) *d++=*s++;
  for(uint32_t*d=&_sbss;d<&_ebss;) *d++=0;
  main(); for(;;){} }
__attribute__((section(".isr_vector"),used)) void(*const vectors[16+80])(void)={ (void(*)(void))&_estack, Reset_Handler, [2 ... 35]=Default_Handler, [16+20]=USB_LP_IRQHandler, [37 ... 95]=Default_Handler };
