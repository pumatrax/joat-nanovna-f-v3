/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
#include <stdio.h>
#include <string.h>
#include "hal.h"
#include "ui.h"
#include "gfx.h"
static uint16_t fb[480][800]; static int xs,xe,ys,ye,cx,cy; static uint16_t reg; static long oob; static int shot;
void lcd_cmd(uint16_t r){ reg=r; if(r==0x2C00){cx=xs;cy=ys;} }
void lcd_dat(uint16_t v){
  switch(reg){ case 0x2A00: xs=(xs&0xFF)|v<<8;break; case 0x2A01: xs=(xs&0xFF00)|v;break; case 0x2A02: xe=(xe&0xFF)|v<<8;break; case 0x2A03: xe=(xe&0xFF00)|v;break;
   case 0x2B00: ys=(ys&0xFF)|v<<8;break; case 0x2B01: ys=(ys&0xFF00)|v;break; case 0x2B02: ye=(ye&0xFF)|v<<8;break; case 0x2B03: ye=(ye&0xFF00)|v;break;
   case 0x2C00: if(cx<0||cx>=800||cy<0||cy>=480||cy>ye||xe>=800||ye>=480){oob++;return;} fb[cy][cx]=v; if(++cx>xe){cx=xs;cy++;} break; default: break; } }
static void snap(const char*name){ char p[64]; snprintf(p,sizeof p,"shot%02d_%s.ppm",shot++,name); FILE*f=fopen(p,"wb"); fprintf(f,"P6\n800 480\n255\n");
  for(int y=0;y<480;y++)for(int x=0;x<800;x++){uint16_t c=fb[y][x]; fputc((c>>11)<<3,f);fputc(((c>>5)&63)<<2,f);fputc((c&31)<<3,f);} fclose(f); }
void delay_ms(uint32_t ms){ if(ms>=2000) snap("splash"); } uint32_t buttons(void){return 0;} void board_init(void){}
/* fake instrument for checking the calibration maths: raw = Ed + Er*G/(1 - Es*G), with a made-up DUT */
#include <complex.h>
#include <math.h>
#include <stdlib.h>
static int dut; static unsigned f_c=146000;
static int cl_conj; static double cl_z0=50, cl_vf=0.66, cl_len=30.48, cl_k1=0.4241, cl_k2=0.006588, cl_x=1;   /* fake cable: 100 ft of RG-58 */
static int fake(unsigned khz,float*re,float*im){ double f=khz/146000.0;
  double complex Ed=0.085*cexp(I*0.4*f), Es=0.12*cexp(-I*1.1*f), Er=0.92*cexp(I*(0.19+3.0*(f-1))), G;
  if(dut==0) G=1; else if(dut==1) G=-1; else if(dut==2) G=0;
  else if(dut>=4){ double fh=khz*1e3, a=cl_x*(cl_k1*sqrt(fh/1e6)+cl_k2*fh/1e6)/30.48/8.686, b=2*M_PI*fh/(cl_vf*299792458.0);   /* coax, open (4) or shorted (5) */
    double complex th=ctanh((a+I*b)*cl_len), Z=dut==4?cl_z0/th:cl_z0*th; G=(Z-50)/(Z+50); if(cl_conj) G=conj(G); }
  else { double x=khz/(double)f_c; double complex Z=42.0+I*50.0*30.0*(x-1.0/x); G=(Z-50)/(Z+50); }   /* series-resonant antenna, 42 ohm at f_c */
  double complex m=Ed+Er*G/(1-Es*G); *re=creal(m)+((rand()%200)-100)*2e-5; *im=cimag(m)+((rand()%200)-100)*2e-5; return 0; }
void ui_dbg(int i,float*re,float*im,unsigned*khz);
static void sweep(void){ for(int i=0;i<51;i++) ui_sweep_step(); }
static double worst(void){ double w=0; for(int i=0;i<51;i++){ float a,b; unsigned k; ui_dbg(i,&a,&b,&k); double g=hypot(a,b); if(g>w)w=g; } return w; }
static unsigned char fl[40][2048]; static int fl_init;
static const void* sptr(int s){ if(!fl_init){ memset(fl,0xFF,sizeof fl); fl_init=1; } return fl[s]; }
static int swrite(int s,const void*b,unsigned n){ sptr(0); memset(fl[s],0xFF,2048); memcpy(fl[s],b,n); return 0; }
static unsigned fbatt(void){ return 3890; }
static void rep(int ev,int n){ while(n--) ui_event(ev,0,0); }
#define PAD(c,r) 10+(c)*157+20,46+(r)*92+20
#define SIDE(i) 700,54+(i)*70+30
/* fake receive-only scan: noise floor ~24 dB, an FM video transmitter at 5806 MHz (+28 dB, ~18 MHz wide), whose
   image shows 90 MHz away on whichever side the LO is (high LO: at 5716, low LO: at 5896) */
static double sig_db(double mhz,double c){ double d=(mhz-c)/7.0; return 28.0*exp(-d*d); }
static int fake_scan(unsigned khz,int side,int gain,float*db){ (void)gain; double f=khz/1000.0, img=side?f-89.98:f+89.98;
  double p=pow(10,2.4)*(1+((rand()%100)-50)/250.0)+pow(10,(24+sig_db(f,5806))/10)-pow(10,2.4)+pow(10,(24+sig_db(img,5806))/10)-pow(10,2.4);
  *db=(float)(10*log10(p)); return 0; }
static int scan_main(void){
  ui_meas_hook=fake; ui_scan_hook=fake_scan; ui_batt_hook=fbatt; ui_store_write=swrite; ui_store_ptr=sptr;
  gfx_lcd_init(); ui_start(); ui_event(EV_TOUCH,740,440); snap("scan_page2");
  ui_event(EV_TOUCH,PAD(1,2)); snap("scan_start");
  for(int i=0;i<156;i++) ui_sweep_step(); snap("scan_rej_on");
  for(int i=0;i<156;i++) ui_sweep_step(); snap("scan_rej_on_2");
  ui_event(EV_TOUCH,SIDE(2)); for(int i=0;i<2*156;i++) ui_sweep_step(); snap("scan_rej_off");
  ui_event(EV_TOUCH,SIDE(2)); ui_event(EV_TOUCH,SIDE(0)); ui_event(EV_TOUCH,SIDE(0)); for(int i=0;i<2*156;i++) ui_sweep_step(); snap("scan_12g");
  ui_event(EV_TOUCH,SIDE(5)); snap("scan_back");
  printf("scan oob=%ld\n",oob); return oob!=0; }
static int shots_main(void){               /* screens for the documentation: US region, live fake instrument */
  ui_meas_hook=fake; ui_batt_hook=fbatt; ui_store_write=swrite; ui_store_ptr=sptr;
  gfx_lcd_init(); ui_start();
  snap("doc_page1"); ui_event(EV_TOUCH,740,440); snap("doc_page2"); ui_event(EV_TOUCH,60,440);
  ui_event(EV_TOUCH,PAD(1,0)); f_c=437000; dut=3; sweep();                        /* 70CM */
  ui_event(EV_TOUCH,SIDE(3)); dut=0; ui_event(EV_OK,0,0); dut=1; ui_event(EV_OK,0,0); dut=2; ui_event(EV_OK,0,0);
  dut=3; sweep(); ui_event(EV_TOUCH,SIDE(4)); sweep(); snap("doc_swr");
  { double best=9; unsigned bk=0; for(int i=0;i<51;i++){ float x,y; unsigned k; ui_dbg(i,&x,&y,&k); double g=hypot(x,y); if(g<best){best=g;bk=k;} } printf("70cm best %.3f at %u\n",(1+best)/(1-best),bk); }
  ui_event(EV_TOUCH,400,200); rep(EV_LEFT,3); sweep(); snap("doc_marker");
  ui_event(EV_OK,0,0); ui_event(EV_OK,0,0); ui_event(EV_TOUCH,SIDE(0)); sweep(); snap("doc_smith");
  ui_event(EV_TOUCH,SIDE(0)); ui_event(EV_TOUCH,SIDE(5)); snap("doc_home");
  ui_event(EV_TOUCH,PAD(4,1)); snap("doc_rfid"); ui_event(EV_TOUCH,400,440); snap("doc_back_from_rfid"); ui_event(EV_TOUCH,PAD(0,1)); snap("doc_mesh"); ui_event(EV_TOUCH,600,200); dut=3; f_c=866000; sweep(); snap("doc_mesh_eu"); ui_event(EV_TOUCH,SIDE(5)); snap("doc_back_mesh"); ui_event(EV_TOUCH,400,440);
  ui_event(EV_TOUCH,600,440); snap("doc_menu");
  printf("shots=%d oob=%ld\n",shot,oob); return oob!=0; }
static int wf_main(void){
  ui_meas_hook=fake; ui_scan_hook=fake_scan; ui_batt_hook=fbatt; ui_store_write=swrite; ui_store_ptr=sptr;
  gfx_lcd_init(); ui_start();
  ui_event(EV_TOUCH,PAD(1,0)); f_c=437000; dut=3; sweep();
  ui_event(EV_TOUCH,SIDE(3)); dut=0; ui_event(EV_OK,0,0); dut=1; ui_event(EV_OK,0,0); dut=2; ui_event(EV_OK,0,0); dut=3;
  ui_event(EV_TOUCH,SIDE(0)); ui_event(EV_TOUCH,SIDE(0)); snap("wf_split_empty");
  for(int k=0;k<70;k++){ f_c=(unsigned)(437000+3000*sin(k/9.0)); sweep(); } snap("wf_split");
  ui_event(EV_TOUCH,300,300); snap("wf_split_tap");
  ui_event(EV_TOUCH,SIDE(0)); sweep(); snap("wf_full");
  ui_event(EV_TOUCH,450,150); snap("wf_full_tap");
  rep(EV_LEFT,2); snap("wf_full_step");
  ui_event(EV_TOUCH,SIDE(0)); sweep(); snap("wf_back_swr");
  ui_event(EV_TOUCH,SIDE(5)); ui_event(EV_TOUCH,740,440); ui_event(EV_TOUCH,PAD(1,2));
  for(int k=0;k<20;k++) for(int i=0;i<156;i++) ui_sweep_step(); snap("wf_scan");
  ui_event(EV_TOUCH,SIDE(2)); snap("wf_scan_full"); for(int i=0;i<156;i++) ui_sweep_step(); snap("wf_scan_full2"); ui_event(EV_TOUCH,SIDE(2)); for(int i=0;i<156;i++) ui_sweep_step(); snap("wf_scan_bars"); ui_event(EV_TOUCH,SIDE(2)); snap("wf_scan_split");
  printf("wf oob=%ld\n",oob); return oob!=0; }
void cab_dbg(float*len,float*trt,float*z0,float*loss,int*end,int*ok);
static void cabrep(const char*what){ float l,t,z,lo; int e,ok; cab_dbg(&l,&t,&z,&lo,&e,&ok);
  printf("%-34s ok=%d end=%s len=%.2f m (%.1f ft) delay=%.2f ns z0=%.1f loss11=%.3f dB\n",what,ok,e?"SHORT":"OPEN",l,l/0.3048,t*500,z,lo); }
#define KEY(i) 330+((i)%4)*116+50,60+((i)/4)*102+47
static void keys(const char*s){ static const char*k="123D456C789N.0G"; for(;*s;s++){ int i=(int)(strchr(k,*s)-k); ui_event(EV_TOUCH,KEY(i)); } }
static void cal3(void){ ui_event(EV_TOUCH,SIDE(3)); int d=dut; dut=0; ui_event(EV_OK,0,0); dut=1; ui_event(EV_OK,0,0); dut=2; ui_event(EV_OK,0,0); dut=d; }
static int cab_main(void){
  ui_meas_hook=fake; ui_batt_hook=fbatt; ui_store_write=swrite; ui_store_ptr=sptr;
  gfx_lcd_init(); ui_start(); ui_event(EV_TOUCH,740,440); snap("cab_page2");
  ui_event(EV_TOUCH,PAD(2,2)); snap("cab_uncal");
  cal3(); snap("cab_cal_done");
  dut=4; sweep(); snap("cab_open"); cabrep("RG-58 100 ft open");
  dut=5; sweep(); snap("cab_short_z0"); cabrep("RG-58 100 ft shorted");
  ui_event(EV_TOUCH,SIDE(4)); snap("cab_keypad"); keys("100G"); dut=4; sweep(); snap("cab_known"); cabrep("RG-58 known 100 ft");
  cl_len=0.9144; dut=4; sweep(); cabrep("3 ft jumper open"); cl_len=91.44*1.6; sweep(); cabrep("480 ft open"); cl_len=91.44*2.3; sweep(); cabrep("690 ft open"); cl_len=91.44*2.6; sweep(); cabrep("780 ft open (over range)"); snap("cab_480"); cl_len=30.48;
  cl_z0=75; cl_vf=0.82; dut=4; sweep(); dut=5; sweep(); snap("cab_rg6_as_rg58"); cabrep("RG-6 measured as RG-58");
  for(int i=0;i<10;i++) ui_event(EV_TOUCH,SIDE(0)); dut=4; sweep(); dut=5; sweep(); snap("cab_rg6"); cabrep("RG-6 measured as RG-6");
  ui_event(EV_TOUCH,SIDE(0)); cl_z0=50; cl_vf=0.69; cl_k1=1.3601; cl_k2=0.00199; cl_len=0.9144; dut=4; sweep(); snap("cab_rg178"); cabrep("3 ft RG-178 as RG-178");
  ui_event(EV_TOUCH,SIDE(0)); ui_event(EV_TOUCH,SIDE(0)); cl_vf=0.70; cl_k1=0.3729; cl_k2=0.000707; cl_len=0.6096; dut=5; sweep(); dut=4; sweep(); snap("cab_rg402"); cabrep("2 ft RG-402 as RG-402");
  ui_event(EV_TOUCH,SIDE(0)); cl_vf=0.66; cl_k1=0.4241; cl_k2=0.006588; cl_len=30.48; dut=4; sweep();          /* back to RG-58 */
  ui_event(EV_TOUCH,SIDE(1)); snap("cab_loss_uncal"); cal3(); dut=4; sweep(); snap("cab_loss_20m");
  for(int i=0;i<3;i++) ui_event(EV_TOUCH,SIDE(2)); cal3(); dut=5; sweep(); snap("cab_loss_2m");
  cl_x=2.2; sweep(); snap("cab_loss_2m_bad");
  dut=2; sweep(); snap("cab_loss_load");
  ui_event(EV_TOUCH,SIDE(1)); dut=2; sweep(); snap("cab_len_load"); cl_x=1;
  ui_event(EV_TOUCH,SIDE(2)); dut=4; sweep(); snap("cab_metres");
  ui_event(EV_TOUCH,SIDE(2)); for(int i=0;i<9;i++) ui_event(EV_TOUCH,SIDE(0));   /* feet, RG-58 -> RG-316 */
  cl_vf=0.70; cl_k1=0.8; cl_k2=0; cl_len=6*0.3048; cl_conj=1; dut=4; sweep(); snap("cab_rg316_conj"); cabrep("6 ft RG-316, conjugate phase hw");
  dut=5; sweep(); cabrep("6 ft RG-316 shorted, conjugate");
  cl_len=0.0001; dut=4; sweep(); snap("cab_zero"); cabrep("zero length (cal at cable end)"); cl_conj=0; cl_len=30.48;
  ui_event(EV_TOUCH,SIDE(5)); snap("cab_back");
  ui_event(EV_TOUCH,PAD(2,2)); snap("cab_again");
  printf("oob=%ld\n",oob); return 0; }
static FILE*mirf; static void mir_file(const uint8_t*b,int n){ fwrite(b,1,(size_t)n,mirf); }
static void last_ppm(void){ if(mirf){ fclose(mirf); mirf=0; FILE*f=fopen("final.ppm","wb"); fprintf(f,"P6\n800 480\n255\n");
  for(int y=0;y<480;y++)for(int x=0;x<800;x++){uint16_t c=fb[y][x]; fputc((c>>11)<<3,f);fputc(((c>>5)&63)<<2,f);fputc((c&31)<<3,f);} fclose(f); } }
int main(int argc,char**argv){
  if(getenv("JV_MIRROR")){ mirf=fopen(getenv("JV_MIRROR"),"wb"); gfx_mirror=mir_file; gfx_mirror_header(); atexit(last_ppm); } if(argc>1&&argv[1][0]=='c') return cab_main(); if(argc>1&&argv[1][0]=='w') return wf_main(); if(argc>1&&argv[1][0]=='s') return scan_main(); if(argc>1) return shots_main();
  gfx_lcd_init(); ui_start(); snap("grid");
  rep(EV_RIGHT,5); ui_event(EV_OK,0,0); snap("band_swr");           /* 20M via buttons */
  ui_event(EV_TOUCH,700,156); snap("band_swr_scale");               /* SCALE */
  ui_event(EV_TOUCH,700,90); snap("band_smith");                    /* VIEW -> smith */
  ui_event(EV_TOUCH,700,156); snap("band_smith_2x");
  ui_event(EV_TOUCH,700,296); snap("cal_step1"); rep(EV_OK,3); snap("cal_done");
  ui_event(EV_TOUCH,700,366); snap("saved"); ui_event(EV_TOUCH,700,430); snap("grid_saved");
  ui_event(EV_TOUCH,600,440); snap("menu"); ui_event(EV_TOUCH,100,80); snap("menu_eu"); ui_event(EV_TOUCH,500,360); snap("grid_eu"); ui_event(EV_TOUCH,600,440); ui_event(EV_TOUCH,100,80); ui_event(EV_TOUCH,500,360); /* region back to US, BACK */
  ui_event(EV_TOUCH,100,440);                                        /* custom */
  int k[]={0,5,1,11,0,5,10,2,14}; /* "162" NEXT "163" -> wait builds 1 6 2 . then */
  (void)k; ui_event(EV_TOUCH,330+10,70); ui_event(EV_TOUCH,330+2*116+10,172); ui_event(EV_TOUCH,330+116+10,70); /* 1 6 2 */
  ui_event(EV_TOUCH,330+3*116+10,274);                               /* NEXT */
  ui_event(EV_TOUCH,330+10,70); ui_event(EV_TOUCH,330+2*116+10,172); ui_event(EV_TOUCH,330+2*116+10,70); /* 1 6 3 */
  snap("custom"); ui_event(EV_TOUCH,330+2*116+10,380); snap("custom_band");  /* GO */
  rep(EV_RIGHT,4); ui_event(EV_OK,0,0); ui_event(EV_TOUCH,10+4*157+20,46+4*74+20); snap("wifi58");
  /* ---- live path with the fake instrument ---- */
  ui_event(EV_TOUCH,700,430);                                         /* BACK to grid */
  ui_meas_hook=fake; ui_batt_hook=fbatt; ui_store_write=swrite; ui_store_ptr=sptr;
  ui_event(EV_TOUCH,10+0*157+20,46+1*74+20); sweep(); snap("live_20m"); ui_event(EV_TOUCH,700,430);
  ui_event(EV_TOUCH,10+3*157+20,46+2*74+20); snap("live_2m_measuring");  /* 2M */
  dut=3; sweep(); snap("live_2m_raw"); printf("raw antenna  max|G|=%.3f\n",worst());
  ui_event(EV_TOUCH,700,296); snap("live_cal1"); dut=0; ui_event(EV_OK,0,0); dut=1; ui_event(EV_OK,0,0); dut=2; ui_event(EV_OK,0,0);
  dut=2; sweep(); printf("cal: load    max|G|=%.4f (want 0)\n",worst());
  dut=0; sweep(); { float a,b; unsigned k; ui_dbg(25,&a,&b,&k); printf("cal: open    G=(%.3f,%.3f) at %u kHz (want 1,0)\n",a,b,k); }
  dut=1; sweep(); { float a,b; unsigned k; ui_dbg(25,&a,&b,&k); printf("cal: short   G=(%.3f,%.3f) (want -1,0)\n",a,b); }
  dut=0; sweep(); snap("live_open_swr"); ui_event(EV_TOUCH,700,90); sweep(); snap("live_open_smith"); dut=1; sweep(); snap("live_short_smith"); dut=2; sweep(); snap("live_load_smith"); ui_event(EV_TOUCH,700,90);
  dut=3; sweep(); snap("live_2m_cal_swr");
  { double best=9; unsigned bk=0; for(int i=0;i<51;i++){ float a,b; unsigned k; ui_dbg(i,&a,&b,&k); double g=hypot(a,b); if(g<best){best=g;bk=k;} }
    printf("cal: antenna best SWR %.3f at %u kHz (want 1.19 at 146000)\n",(1+best)/(1-best),bk); }
  sweep(); sweep(); snap("live_2m_cal_swr_refreshed");
  ui_event(EV_TOUCH,300,200); sweep(); snap("marker_touch_swr"); rep(EV_RIGHT,6); sweep(); snap("marker_buttons_swr");
  ui_event(EV_TOUCH,700,90); sweep(); snap("marker_smith"); ui_event(EV_TOUCH,300,150); sweep(); snap("marker_smith_touch"); ui_event(EV_TOUCH,700,90);
  ui_event(EV_OK,0,0); ui_event(EV_OK,0,0); rep(EV_LEFT,2);   /* marker off, focus back to VIEW */
  ui_event(EV_TOUCH,700,90); sweep(); snap("live_2m_cal_smith");
  dut=0; sweep(); dut=3; sweep(); sweep(); snap("live_2m_smith_refreshed");
  /* persistence: save 2M, toggle region away and back (EU has other 2M edges), cal must come back from storage */
  ui_event(EV_TOUCH,700,90); ui_event(EV_TOUCH,700,366); snap("live_saved"); ui_event(EV_TOUCH,700,430);
  ui_event(EV_TOUCH,600,440); ui_event(EV_TOUCH,100,80); ui_event(EV_TOUCH,500,360);
  ui_event(EV_TOUCH,10+3*157+20,46+2*74+20); dut=3; sweep(); snap("eu_2m_must_be_uncal"); ui_event(EV_TOUCH,700,430);
  ui_event(EV_TOUCH,600,440); ui_event(EV_TOUCH,100,80); ui_event(EV_TOUCH,500,360);
  ui_event(EV_TOUCH,10+3*157+20,46+2*74+20); dut=3; sweep(); snap("us_2m_restored");
  { double best=9; unsigned bk=0; for(int i=0;i<51;i++){ float a2,b2; unsigned k; ui_dbg(i,&a2,&b2,&k); double g=hypot(a2,b2); if(g<best){best=g;bk=k;} }
    printf("restored from storage: best SWR %.3f at %u kHz (want 1.19 at 146000)\n",(1+best)/(1-best),bk); }
  ui_event(EV_TOUCH,700,430); snap("grid25"); ui_event(EV_TOUCH,100,440); snap("rfid"); ui_event(EV_TOUCH,100,200); dut=3; f_c=125; sweep(); snap("rfid_lf"); ui_event(EV_TOUCH,700,436); ui_event(EV_TOUCH,400,200); f_c=13560; sweep(); snap("rfid_nfc"); ui_event(EV_TOUCH,700,436); ui_event(EV_TOUCH,400,440); f_c=146000; ui_event(EV_TOUCH,600,440); snap("menu16"); ui_event(EV_TOUCH,500,360); ui_event(EV_TOUCH,10+0*157+20,46+3*74+20); sweep(); snap("live_315_raw");
  printf("shots=%d oob=%ld\n",shot,oob); return oob!=0; }
