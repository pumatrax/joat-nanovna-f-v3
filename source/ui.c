/* JoAT SDR firmware for the NanoVNA-F V3 - https://j0at.com
   Copyright (C) 2026 JoAT. SPDX-License-Identifier: GPL-3.0-or-later (see LICENSE) */
/* JoAT SDR UI for NanoVNA-F V3 - preview build: layout + navigation, demo trace data (no RF yet) */
#include "gfx.h"
#include "hal.h"
#include "ui.h"
extern const int16_t logo_joat[][4], logo_sdr[][4]; extern const int logo_joat_n, logo_sdr_n;
#define BG     RGB(14,18,24)
#define PANEL  RGB(30,42,54)
#define EDGE   RGB(70,90,110)
#define FOCUS  RGB(255,190,0)
#define TXT    RGB(235,240,245)
#define DIM    RGB(140,155,170)
#define ACC    RGB(0,230,120)
#define TRACE  RGB(255,220,0)
#define GRID   RGB(50,64,78)
#define WARN   RGB(255,120,40)
#define TRACE_OUT RGB(150,120,40)
#define BANDC  RGB(0,160,220)
int (*ui_rf_hook)(unsigned khz);          /* test carrier: frequency in kHz, 0 = off; returns 1 if a carrier is now on */
const char *ui_about_text;
void (*ui_diag_hook)(void);                /* Menu > About: full-screen hardware diagnostics */
const char *(*ui_rfdrv_hook)(int press);  /* Menu slot 5: RF driver override; returns the button label */
static int rf_on;
int ui_rx_mode;                           /* receiver test: the board code draws the chart area; SCALE button = gain select */
typedef struct { const char*name; const char*sub; uint32_t f0,f1; } band_t;   /* kHz */
#define RFID0 25                             /* bands 25..27 = the RFID / NFC group */
#define MESH0 30                             /* bands 30, 31 = MESH US / MESH EU, the same in both regions */
#define NBANDS 32                            /* 0..24 original pads, 25..27 RFID, 28 VHF, 29 UHF, 30..31 mesh; NBANDS = custom range */
#define NREGION 2
static int region;            /* 0 = US (ITU region 2), 1 = EU (IARU region 1 general plan; some countries differ) */
static const char*region_name[NREGION]={"US","EU"};
static const band_t bands_r[NREGION][NBANDS]={
 {
 {"160M","1.8-2.0",1800,2000},{"80M","3.5-4.0",3500,4000},{"60M","5.3-5.4",5250,5450},{"40M","7.0-7.3",7000,7300},{"30M","10.1-10.15",10100,10150},
 {"20M","14.0-14.35",14000,14350},{"17M","18.07-18.17",18068,18168},{"15M","21.0-21.45",21000,21450},{"12M","24.89-24.99",24890,24990},{"CB 11M","26.97-27.41",26965,27405},
 {"10M","28.0-29.7",28000,29700},{"6M","50-54",50000,54000},{"AIRBAND","118-137",118000,137000},{"2M","144-148",144000,148000},{"MARINE","156-162",156000,162025},
 {"315 MHZ","314-316",314000,316000},{"70CM","420-450",420000,450000},{"ISM 433","433-435",433050,434790},{"GMRS/FRS","462-468",462500,467750},{"MESHTASTIC","902-928",902000,928000},
 {"ADS-B","1090",1088000,1092000},{"23CM","1240-1300",1240000,1300000},{"GPS L1","1575.42",1565000,1586000},{"WIFI 2.4G","2.4-2.5 GHZ",2400000,2500000},{"WIFI 5.8G","5.7-5.9 GHZ",5725000,5875000},
 {"LF RFID","125 / 134 KHZ",100,150},{"NFC / HF","13.56 MHZ",13553,13567},{"UHF RFID","902-928 MHZ",902000,928000},
 {"VHF","136-174",136000,174000},{"UHF","400-480",400000,480000},
 {"MESH US","902-928 MHZ",902000,928000},{"MESH EU","863-870 MHZ",863000,870000}},
 {
 {"160M","1.81-2.0",1810,2000},{"80M","3.5-3.8",3500,3800},{"60M","5.35-5.37",5351,5367},{"40M","7.0-7.2",7000,7200},{"30M","10.1-10.15",10100,10150},
 {"20M","14.0-14.35",14000,14350},{"17M","18.07-18.17",18068,18168},{"15M","21.0-21.45",21000,21450},{"12M","24.89-24.99",24890,24990},{"CB 11M","26.97-27.41",26965,27405},
 {"10M","28.0-29.7",28000,29700},{"6M","50-52",50000,52000},{"AIRBAND","118-137",118000,137000},{"2M","144-146",144000,146000},{"MARINE","156-162",156000,162025},
 {"315 MHZ","314-316",314000,316000},{"70CM","430-440",430000,440000},{"ISM 433","433-435",433050,434790},{"PMR446","446.0-446.2",446000,446200},{"MESHTASTIC","863-870",863000,870000},
 {"ADS-B","1090",1088000,1092000},{"23CM","1240-1300",1240000,1300000},{"GPS L1","1575.42",1565000,1586000},{"WIFI 2.4G","2.4-2.5 GHZ",2400000,2500000},{"WIFI 5.8G","5.7-5.9 GHZ",5725000,5875000},
 {"LF RFID","125 / 134 KHZ",100,150},{"NFC / HF","13.56 MHZ",13553,13567},{"UHF RFID","865-868 MHZ",865000,868000},
 {"VHF","136-174",136000,174000},{"UHF","400-480",400000,480000},
 {"MESH US","902-928 MHZ",902000,928000},{"MESH EU","863-870 MHZ",863000,870000}}};
#define bands bands_r[region]
typedef struct { uint8_t view, swr_i, smith_i, cal_done, saved; } bstate_t;
#define CB (NBANDS+1)                         /* cable test length sweep: 1-12 MHz, its own calibration */
static bstate_t bst[NBANDS+2];
#define NCAB 14
#define NCABB 6
static int cab_t, cab_mode, cab_lb, cab_m, kp_len;   /* cable test: type, 0 length / 1 loss, loss band, metres; keypad is asking for a cable length */
#define SWR_DEFAULT 1   /* 1-3 */
static band_t custom={"CUSTOM","",14000,14350};
static band_t cable_band={"CABLE TEST","1-12 MHZ",1000,12000};   /* 51 points 0.22 MHz apart: up to 2.2 us round trip (about 700 ft of RG-58) */
enum { S_GRID, S_BAND, S_MENU, S_CUSTOM, S_RFID, S_SCAN, S_CABLE };
static int screen, focus, cur, cal_step;
static const band_t* B(int i){ return i<NBANDS?&bands[i]:i==CB?&cable_band:&custom; }
/* ---------- small formatting helpers (no libc) ---------- */
static char* put_u(char*p,uint32_t v){ char t[10]; int n=0; do{t[n++]='0'+v%10; v/=10;}while(v); while(n)*p++=t[--n]; return p; }
static char* put_s(char*p,const char*s){ while(*s)*p++=*s++; return p; }
static char* put_mhz(char*p,uint32_t khz){ p=put_u(p,khz/1000); uint32_t f=khz%1000; if(f){ *p++='.'; *p++='0'+f/100; if(f%100){ *p++='0'+f/10%10; if(f%10)*p++='0'+f%10; } } return p; }
static char* put_fix2(char*p,float v){ if(v<0){*p++='-';v=-v;} uint32_t x=(uint32_t)(v*100.f+0.5f); p=put_u(p,x/100); *p++='.'; *p++='0'+x/10%10; *p++='0'+x%10; return p; }
/* ---------- generic buttons ---------- */
typedef struct { int16_t x,y,w,h; } rect_t;
static void button(rect_t r,const char*l1,const char*l2,int s1,int foc,int dot){
  gfx_fill(r.x,r.y,r.w,r.h,PANEL); gfx_frame(r.x,r.y,r.w,r.h,foc?4:2,foc?FOCUS:EDGE);
  int h1=8*s1, tot=h1+(l2?22:0), y=r.y+(r.h-tot)/2;
  gfx_text(r.x+(r.w-gfx_textw(l1,s1))/2,y,l1,s1,TXT,PANEL);
  if(l2) gfx_text(r.x+(r.w-gfx_textw(l2,2))/2,y+h1+6,l2,2,DIM,PANEL);
  if(dot) gfx_fill(r.x+r.w-22,r.y+10,12,12,ACC); }
static int hit(rect_t r,int x,int y){ return x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h; }
static int ro_dirty;
static void toast(const char*m,uint16_t c){ gfx_fill(10,408,580,62,BG); gfx_text(14,426,m,3,c,BG); ro_dirty=1; }
/* ---------- splash ---------- */
static void logo(const int16_t c[][4],int n,int ox,int oy){
  for(int i=0;i<n;i++) gfx_fill(ox+(c[i][0]+20)/2,oy+(c[i][1]+20)/2,c[i][2]/2,c[i][3]/2,RGB(58,58,58));     /* drop shadow */
  for(int i=0;i<n;i++) gfx_fill(ox+c[i][0]/2,oy+c[i][1]/2,c[i][2]/2,c[i][3]/2,BG);                           /* knock-out */
  for(int i=0;i<n;i++) gfx_fill(ox+c[i][0]/2,oy+c[i][1]/2,(c[i][2]-9)/2,(c[i][3]-9)/2,RGB(255,255,255)); }
static const uint32_t qr_j0at[21]={0x1FD17F,0x105741,0x17525D,0x174E5D,0x17515D,0x104F41,0x1FD57F,0x000B00,0x13F197,0x1E8520,0x1774A8,0x0F26E6,0x18FC1B,0x001D2C,0x1FDD1E,0x10512D,0x1757AC,0x175B74,0x17478B,0x104EE6,0x1FD7CA};   /* "HTTPS://J0AT.COM", QR version 1-M (made with OpenCV, decode-checked) */
void ui_qr(int x,int y,int m){                  /* QR code with a 2-module white quiet zone: (21+4)*m pixels square */
  gfx_fill(x,y,25*m,25*m,RGB(255,255,255));
  for(int r=0;r<21;r++) for(int c=0;c<21;){ if(!((qr_j0at[r]>>(20-c))&1)){ c++; continue; }
    int c0=c; while(c<21&&((qr_j0at[r]>>(20-c))&1)) c++; gfx_fill(x+(2+c0)*m,y+(2+r)*m,(c-c0)*m,m,RGB(0,0,0)); } }
static void splash(void){
  gfx_fill(0,0,LCD_W,LCD_H,BG);
  logo(logo_joat,logo_joat_n,72,6); logo(logo_sdr,logo_sdr_n,130,200);
  const char*t="ANTENNA ANALYZER"; gfx_text((LCD_W-gfx_textw(t,3))/2,410,t,3,ACC,BG);
  const char*v="NANOVNA-F V3  -  V1.5"; gfx_text((LCD_W-gfx_textw(v,2))/2,448,v,2,DIM,BG);
  ui_qr(682,282,4); gfx_text(684,390,"J0AT.COM",2,ACC,BG); }
/* ---------- band grid: two pages of pads, then < CUSTOM MENU > along the bottom ---------- */
#define P_RFID (-1)
#define P_MESH (-2)
#define P_SCAN (-3)
#define P_CABLE (-4)
static const int8_t page_list[2][20]={
  { 13,16,28,29,5,  P_MESH,18,15,17,P_RFID,  23,24,22,20,12,  14,9 },        /* 2M 70CM VHF UHF 20M / MESH GMRS 315 433 RFID / WIFI WIFI GPS ADS-B AIR / MARINE CB */
  { 0,1,2,3,4,  6,7,8,10,11,  21, P_SCAN, P_CABLE } };                                   /* 160 80 60 40 30 / 17 15 12 10 6 / 23CM */
static const uint8_t page_n[2]={17,13};
static int pg;
#define NPG (page_n[pg])
static rect_t grid_rect(int i){
  if(i<NPG){ rect_t r={(int16_t)(10+(i%5)*157),(int16_t)(46+(i/5)*92),149,84}; return r; }
  i-=NPG;
  if(i==0){ rect_t r={10,418,110,54}; return r; }                    /* < */
  if(i==1){ rect_t r={128,418,320,54}; return r; }                   /* CUSTOM FREQ */
  if(i==2){ rect_t r={456,418,216,54}; return r; }                   /* MENU */
  rect_t r={680,418,110,54}; return r; }                             /* > */
static void grid_item(int i){
  if(i<NPG){ int k=page_list[pg][i];
    if(k==P_RFID) button(grid_rect(i),"RFID / NFC","LF HF UHF",2,i==focus,bst[RFID0].saved||bst[RFID0+1].saved||bst[RFID0+2].saved);
    else if(k==P_MESH) button(grid_rect(i),"MESHTASTIC","US / EU",2,i==focus,bst[MESH0].saved||bst[MESH0+1].saved);
    else if(k==P_SCAN) button(grid_rect(i),"DRONE SCAN","PORT 2 RX",2,i==focus,0);
    else if(k==P_CABLE) button(grid_rect(i),"CABLE TEST","LENGTH LOSS",2,i==focus,bst[CB].saved);
    else button(grid_rect(i),bands[k].name,bands[k].sub,gfx_textw(bands[k].name,3)<=140?3:2,i==focus,bst[k].saved);
    return; }
  int j=i-NPG; button(grid_rect(i),j==0?"<":j==1?"CUSTOM FREQ":j==2?"MENU":">",0,3,i==focus,0); }
static int grid_pos(int band){               /* finds a band's page and position; sets pg; -1 if not on a page */
  for(int p=0;p<2;p++) for(int i=0;i<page_n[p];i++) if(page_list[p][i]==band){ pg=p; return i; }
  return -1; }
/* ---------- band groups behind one home-screen pad: RFID / NFC (3 bands), Meshtastic (US and EU) ---------- */
static int grp;                               /* 0 = RFID / NFC, 1 = Meshtastic */
static const int8_t grp_first[2]={RFID0,MESH0}, grp_n[2]={3,2}, grp_pad[2]={P_RFID,P_MESH};
static rect_t grp_rect(int i){ int n=grp_n[grp]; if(i<n){ int w=(780-(n-1)*8)/n; rect_t r={(int16_t)(10+i*(w+8)),110,(int16_t)w,200}; return r; } rect_t r={10,418,780,54}; return r; }
static void grp_item(int i){ int k=grp_first[grp]+i; if(i<grp_n[grp]) button(grp_rect(i),bands[k].name,bands[k].sub,3,i==focus,bst[k].saved); else button(grp_rect(i),"BACK",0,3,i==focus,0); }
static void grp_draw(void){ gfx_fill(0,0,LCD_W,LCD_H,BG);
  if(grp==0){ gfx_text(10,10,"RFID / NFC",3,ACC,BG); gfx_text(10,60,"PICK THE TAG FAMILY YOUR ANTENNA OR COIL IS FOR",2,DIM,BG);
    gfx_text(10,340,"LF IS BELOW THE RATED 1 MHZ RANGE - TREAT READINGS AS A GUIDE",2,DIM,BG); }
  else { gfx_text(10,10,"MESHTASTIC",3,ACC,BG); gfx_text(10,60,"PICK THE FREQUENCY PLAN YOUR NODE USES",2,DIM,BG);
    gfx_text(10,340,"EACH HAS ITS OWN CALIBRATION, WHATEVER THE MENU REGION IS",2,DIM,BG); }
  for(int i=0;i<=grp_n[grp];i++) grp_item(i); }
static int grp_of(int band){ for(int g=0;g<2;g++) if(band>=grp_first[g]&&band<grp_first[g]+grp_n[g]) return g; return -1; }
static int batt_pct(unsigned mv){            /* stock's own voltage-to-level table (0x0802006c), 5 % steps */
  static const uint16_t th[19]={4044,3984,3935,3893,3836,3796,3731,3707,3689,3670,3648,3621,3582,3552,3515,3468,3440,3398,3335};
  for(int i=0;i<19;i++) if(mv>=th[i]) return 100-5*i;
  return 5; }
static void batt_draw(void){                 /* home screen, top right: outline, fill and percent */
  if(!ui_batt_hook) return; unsigned mv=ui_batt_hook(); if(mv<2000u){ gfx_fill(640,8,150,26,BG); return; }      /* no cell / no reading */
  int p=batt_pct(mv); uint16_t c=p<15?WARN:ACC; char t[8]; char*e=put_u(t,(uint32_t)p); *e++='%'; *e=0; int n=(int)(e-t);
  char s[6]; int k=0; while(k<4-n) s[k++]=' '; for(int j=0;j<n;j++) s[k++]=t[j]; s[k]=0;
  gfx_text(686,14,s,2,c,BG); gfx_frame(742,12,40,20,2,TXT); gfx_fill(782,18,4,8,TXT); gfx_fill(745,15,34,14,BG); gfx_fill(745,15,34*p/100,14,c); }
void ui_batt_refresh(void){ if(screen==S_GRID) batt_draw(); }
static void grid_draw(void){
  gfx_fill(0,0,LCD_W,LCD_H,BG); gfx_text(10,10,"JOAT SDR",3,ACC,BG);
  { char t[16]; char*e=put_s(t,"REGION "); e=put_s(e,region_name[region]); *e=0; gfx_text(190,14,t,2,BANDC,BG); }
  gfx_fill(330,16,12,12,ACC); gfx_text(350,14,"= SAVED CAL",2,DIM,BG); batt_draw();
  { char t[12]; char*e=put_s(t,"PAGE "); e=put_u(e,(uint32_t)pg+1); e=put_s(e,"/2"); *e=0; gfx_text(520,14,t,2,DIM,BG); }
  for(int i=0;i<NPG+4;i++) grid_item(i); }
/* ---------- band screen ---------- */
#define NPT 51
#ifndef DEMO_POS
#define DEMO_POS 0.4f      /* where the fake antenna resonates, as a fraction of the band */
#endif
static float g_re[NPT], g_im[NPT];          /* what the charts show: corrected reflection (raw if the band has no calibration) */
static float r_re[NPT], r_im[NPT];          /* raw reading of the current sweep */
static float calv[NBANDS+2][3][NPT][2];     /* per band: raw open, short, load at each sweep point */
static int sw_i, have_data, meas_err;
int (*ui_meas_hook)(unsigned khz,float*re,float*im);   /* one raw reflection reading at a frequency; returns 0 if ok */
static const float swr_max[4]={2.f,3.f,5.f,10.f}; static const char*swr_lbl[4]={"SCALE: 1-2","SCALE: 1-3","SCALE: 1-5","SCALE: 1-10"};
static const int smith_zoom[3]={1,2,4}; static const char*smith_lbl[3]={"SCALE: FULL","SCALE: 2X","SCALE: 4X"};
static uint32_t sw0,sw1;      /* swept range, kHz: band plus a margin each side so off-band resonance is visible */
static int bright=5;                          /* Menu > Brightness 1..5 */
void (*ui_bl_hook)(int level); unsigned (*ui_batt_hook)(void);
static int avg_i;                             /* Menu > Average: 0 off, 1 = 2x, 2 = 4x */
static int fast=1;                            /* Menu > Speed: fast sweep (shorter capture, shorter settle) */
uint32_t (*ui_ms_hook)(void); static uint32_t sw_t0; static int sw_ms=-1;
int ui_fast(void){ return fast; }
static int wide;                             /* Menu > Margin: 0 normal, 1 wide (shows antennas that are far off tune) */
static void sweep_range(int i){ const band_t*b=B(i); sw0=b->f0; sw1=b->f1; if(i>=NBANDS) return;
  uint32_t m=(b->f1-b->f0)/(wide?1:4), c=(b->f0/2+b->f1/2)/(wide?12:50); if(c>m)m=c;
  sw0=b->f0>m+50?b->f0-m:50; sw1=b->f1+m<6300000?b->f1+m:6300000; }
static uint32_t pt_khz(int i){ return sw0+(uint32_t)((float)(sw1-sw0)*i/(NPT-1)+0.5f); }
static int in_band(int i){ uint32_t f=pt_khz(i); return f>=B(cur)->f0&&f<=B(cur)->f1; }
static void demo_sweep(const band_t*b){     /* placeholder data: series R-L-C resonant slightly below band centre */
  float span=(float)(b->f1-b->f0), fc=b->f0+DEMO_POS*span, k=1.4f*fc/span;
  for(int i=0;i<NPT;i++){ float f=(float)pt_khz(i), R=41.f, X=50.f*k*(f/fc-fc/f);
    float dr=R+50.f, den=dr*dr+X*X; g_re[i]=((R-50.f)*dr+X*X)/den; g_im[i]=(X*dr-(R-50.f)*X)/den; } }
static float swr_at(int i){ float m=__builtin_sqrtf(g_re[i]*g_re[i]+g_im[i]*g_im[i]); if(m>0.98f)m=0.98f; return (1.f+m)/(1.f-m); }
static void apply_cal(int i){               /* one-port open/short/load correction with ideal standards */
  float gr=r_re[i], gi=r_im[i]; g_re[i]=gr; g_im[i]=gi;
  if(!bst[cur].cal_done) return;
  const float*O=calv[cur][0][i], *S=calv[cur][1][i], *L=calv[cur][2][i];
  float dr=O[0]-S[0], di=O[1]-S[1], dn=dr*dr+di*di; if(dn<1e-9f) return;
  float ar=O[0]+S[0]-2.f*L[0], ai=O[1]+S[1]-2.f*L[1];
  float esr=(ar*dr+ai*di)/dn, esi=(ai*dr-ar*di)/dn;                                   /* source match  = (O+S-2L)/(O-S) */
  float pr=O[0]-L[0], pi=O[1]-L[1], qr=S[0]-L[0], qi=S[1]-L[1];
  float nr=-2.f*(pr*qr-pi*qi), ni=-2.f*(pr*qi+pi*qr);
  float err=(nr*dr+ni*di)/dn, eri=(ni*dr-nr*di)/dn;                                   /* tracking      = -2(O-L)(S-L)/(O-S) */
  float xr=gr-L[0], xi=gi-L[1];                                                       /* directivity   = L */
  float er2=esr*xr-esi*xi+err, ei2=esr*xi+esi*xr+eri, en=er2*er2+ei2*ei2; if(en<1e-9f) return;
  g_re[i]=(xr*er2+xi*ei2)/en; g_im[i]=(xi*er2-xr*ei2)/en; }
static const char*gain_lbl[4]={"GAIN SEL: 0","GAIN SEL: 1","GAIN SEL: 2","GAIN SEL: 3"};
static int mk_mode, mk_i;                     /* marker: 0 off, 1 move with the buttons, 2 hold; point index */
static rect_t side_rect(int i){ rect_t r={606,(int16_t)(54+i*70),184,64}; return r; }
static void side_item(int i){ bstate_t*s=&bst[cur];
  static const char*vl[4]={"VIEW: SWR","VIEW: SMITH","VIEW: SPLIT","WATERFALL"};
  const char*l=i==0?vl[s->view&3]:i==1?(ui_rx_mode?gain_lbl[s->swr_i]:s->view==1?smith_lbl[s->smith_i]:swr_lbl[s->swr_i]):i==2?(mk_mode==1?"MARKER: < >":mk_mode?"MARKER: HOLD":"MARKER: OFF"):i==3?"CALIBRATE":i==4?"SAVE":"BACK";
  button(side_rect(i),l,0,2,i==focus,0); }
#define CX 20
#define CY 54
#define CW 570
#define CH 346
static int16_t tx[NPT], ty[NPT]; static uint8_t tl[NPT]; static int16_t tmx, tmy, tkx=-1; static int tr_on;   /* the trace that is on the screen now (for erasing) */
static int se0, se1;
/* ---------- waterfall: history of past sweeps, one byte per point. Band screen: 64 rows x 51 points (SWR x 20);
   scan screen: 48 rows x 78 columns (dB above floor x 4). They share one buffer since only one screen is open. */
static uint8_t wfbuf[4096];
static int wf_n, wf_head, wf_sel;            /* rows stored, newest row, selected row (0 = newest) */
#define WFR 64
static uint8_t*wf_row(int k,int w){ int r=wf_head-k; while(r<0) r+=(w==NPT?WFR:48); return wfbuf+r*w; }   /* k sweeps ago */
static void wf_push(const uint8_t*v,int w){ int rows=w==NPT?WFR:48; wf_head=(wf_head+1)%rows; for(int i=0;i<w;i++) wfbuf[wf_head*w+i]=v[i]; if(wf_n<rows) wf_n++; }
static uint16_t wf_col(float t){              /* 0 = good match / quiet (blue) ... 1 = poor match / strong (red) */
  static const uint8_t st[5][3]={{20,40,170},{0,170,220},{0,200,90},{240,210,0},{230,40,30}};
  if(t<0.f) t=0.f; if(t>1.f) t=1.f; float p=t*4.f; int k=(int)p; if(k>3) k=3; float f=p-(float)k;
  int r=(int)(st[k][0]+(st[k+1][0]-st[k][0])*f), g=(int)(st[k][1]+(st[k+1][1]-st[k][1])*f), b=(int)(st[k][2]+(st[k+1][2]-st[k][2])*f);
  return RGB(r,g,b); }
static int swr_ph=CH-50;                     /* SWR plot height: full, or shortened when the waterfall is under it */
static void swr_bg(int x,int y,int w,int h){            /* repaint a piece of the SWR plot background (in-band / out-of-band tint) */
  int px=CX+52, py=CY+10, pw=CW-70, ph=swr_ph; if(x<px){ w-=px-x; x=px; } if(y<py){ h-=py-y; y=py; } if(x+w>px+pw) w=px+pw-x; if(y+h>py+ph) h=py+ph-y; if(w<=0||h<=0) return;
  for(int k=0;k<3;k++){ int a=k==0?x:k==1?se0:se1+1, b2=k==0?se0:k==1?se1+1:x+w; if(a<x)a=x; if(b2>x+w)b2=x+w; if(b2>a) gfx_fill(a,y,b2-a,h,k==1?RGB(8,10,14):RGB(22,14,16)); } }
static void chart_swr(int rf){ bstate_t*s=&bst[cur]; const band_t*b=B(cur);
  int px=CX+52, py=CY+10, pw=CW-70, ph=swr_ph; float mx=swr_max[s->swr_i]; int div=s->swr_i==3?3:4; char t[24];
  int e0=px+(int)((float)(pw-2)*(b->f0-sw0)/(sw1-sw0)), e1=px+(int)((float)(pw-2)*(b->f1-sw0)/(sw1-sw0));
  se0=e0; se1=e1;
  if(!rf) swr_bg(px,py,pw,ph);                                                       /* out-of-band area tinted */
  else { for(int i=1;i<NPT;i++){ int x0=tx[i-1],x1=tx[i],y0=ty[i-1],y1=ty[i]; if(y0>y1){int q=y0;y0=y1;y1=q;} swr_bg(x0-1,y0-1,x1-x0+4,y1-y0+4); } swr_bg(tmx,py,1,ph); if(tkx>=0) swr_bg(tkx,py,2,ph); }
  for(int d=0;d<=div;d++){ int y=py+ph-1-(ph-1)*d/div; gfx_fill(px,y,pw,1,GRID);
    if(!rf){ float v=1.f+(mx-1.f)*d/div; char*e=put_fix2(t,v); *e=0; gfx_text(CX,y-8,t,2,DIM,BG); } }
  for(int d=0;d<=4;d++){ int x=px+(pw-1)*d/4; gfx_fill(x,py,1,ph,GRID); }
  gfx_frame(px-1,py-1,pw+2,ph+2,1,EDGE);
  if(cur<NBANDS){ gfx_fill(e0,py,2,ph,BANDC); gfx_fill(e1,py,2,ph,BANDC); }
  if(!rf){ char*e=put_mhz(t,sw0); *e=0; gfx_text(px,py+ph+10,t,2,DIM,BG);
    e=put_mhz(t,sw1); e=put_s(e," MHZ"); *e=0; gfx_text(px+pw-gfx_textw(t,2),py+ph+10,t,2,DIM,BG);
    if(cur<NBANDS){ const char*bl="BAND"; if(e1-e0>gfx_textw(bl,2)+8) gfx_text((e0+e1)/2-gfx_textw(bl,2)/2,py+ph+10,bl,2,BANDC,BG); }
    else { e=put_mhz(t,(sw0+sw1)/2); *e=0; gfx_text(px+pw/2-gfx_textw(t,2)/2,py+ph+10,t,2,DIM,BG); } }
  int lx=0,ly=0,mi=0; float mv=1e9f;
  for(int i=0;i<NPT;i++){ float v=swr_at(i); if(v<mv){mv=v;mi=i;} if(v>mx)v=mx;
    int x=px+(pw-2)*i/(NPT-1), y=py+ph-2-(int)((ph-3)*(v-1.f)/(mx-1.f)); tx[i]=(int16_t)x; ty[i]=(int16_t)y; }
  int x=px+(pw-2)*mi/(NPT-1); tmx=(int16_t)x; if(bst[cur].cal_done||!ui_meas_hook) gfx_fill(x,py,1,ph,ACC);          /* best-SWR marker only means something once calibrated */
  tkx=-1; if(mk_mode){ tkx=tx[mk_i]; gfx_fill(tkx,py,2,ph,TXT); }                                               /* marker */
  for(int i=1;i<NPT;i++) gfx_line(tx[i-1],ty[i-1],tx[i],ty[i],2,in_band(i)?TRACE:TRACE_OUT);
  (void)lx; (void)ly; tr_on=1; }
static void chart_smith(int rf){ bstate_t*s=&bst[cur]; int z=smith_zoom[s->smith_i];
  int cx=CX+CW/2, cy=CY+CH/2-2, R=160, U=R*z;        /* U = pixels per unit gamma */
  static const float rr[]={0.2f,0.5f,1.f,2.f,5.f};
  if(rf){ for(int i=1;i<NPT;i++) if(tl[i]) gfx_line(tx[i-1],ty[i-1],tx[i],ty[i],2,BG); gfx_fill(tmx-5,tmy-5,11,11,BG); }     /* rub out the old trace and marker */
  gfx_circle_clip(cx,cy,R,cx,cy,R,EDGE);
  if(z==1) gfx_circle_clip(cx,cy,U,cx,cy,R,GRID);
  for(int i=0;i<5;i++){ float r=rr[i];
    gfx_circle_clip(cx+(int)(U*r/(r+1.f)),cy,(int)(U/(r+1.f)),cx,cy,R-1,i==2?EDGE:GRID);        /* constant R */
    gfx_circle_clip(cx+U,cy-(int)(U/r),(int)(U/r),cx,cy,R-1,GRID); gfx_circle_clip(cx+U,cy+(int)(U/r),(int)(U/r),cx,cy,R-1,GRID); } /* constant X */
  gfx_fill(cx-R+1,cy,2*R-2,1,GRID);
  if(!rf){ gfx_text(14,CY+6,z==1?"FULL CHART":z==2?"EDGE = SWR 3":"EDGE = SWR 1.67",2,DIM,BG);
    gfx_fill(14,CY+32,8,8,ACC); gfx_text(28,CY+28,"= 50 OHM",2,DIM,BG); gfx_frame(14,CY+52,9,9,2,TXT); gfx_text(28,CY+50,mk_mode?"= MARKER":"= BAND CENTRE",2,DIM,BG); }
  int lx=0,ly=0,lin=0;
  const band_t*b=B(cur); int ci=(int)((float)(NPT-1)*((b->f0+b->f1)/2-sw0)/(sw1-sw0)+0.5f), mx=cx, my=cy;
  for(int i=0;i<NPT;i++){ float px=g_re[i]*U, py=g_im[i]*U, d2=px*px+py*py, lim=(float)(R-3); int in=1;
    if(d2>lim*lim){ float k=lim/__builtin_sqrtf(d2); in=d2<=(lim*1.15f)*(lim*1.15f)||z==1; px*=k; py*=k; }   /* zoomed charts: far-off points are not joined */
    int x=cx+(int)px, y=cy-(int)py;
    tl[i]=(uint8_t)(i&&in&&lin); tx[i]=(int16_t)x; ty[i]=(int16_t)y;
    if(tl[i]) gfx_line(lx,ly,x,y,2,in_band(i)?TRACE:TRACE_OUT); lx=x;ly=y;lin=in; if(i==(mk_mode?mk_i:ci)){ mx=x; my=y; } }
  tmx=(int16_t)mx; tmy=(int16_t)my; tr_on=2;
  gfx_fill(cx-2,cy-2,5,5,ACC);
  gfx_fill(mx-5,my-5,11,11,BG); gfx_frame(mx-5,my-5,11,11,2,TXT); gfx_fill(mx-2,my-2,5,5,TRACE); }        /* band-centre marker */
static void ro_line(int x,int y,int sc,const char*s,int n,uint16_t c){ char t[52]; int i=0; while(i<n&&s[i]){ t[i]=s[i]; i++; } while(i<n) t[i++]=' '; t[i]=0; gfx_text(x,y,t,sc,c,BG); }
static int wf_y0, wf_y1;                     /* waterfall area on the band screen */
#define WFX (CX+52)
#define WFW (CW-70)
static int wf_cx(int i){ return WFX+WFW*i/NPT; }
static void wf_draw_band(void){               /* whole waterfall: newest sweep at the top */
  float mx=swr_max[bst[cur].swr_i]; int rh=(wf_y1-wf_y0)/WFR; if(rh<1) rh=1; uint16_t pal[32];
  for(int k=0;k<32;k++) pal[k]=wf_col((float)k/31.f);
  for(int k=0;k<WFR;k++){ int y=wf_y0+k*rh;
    if(k>=wf_n){ gfx_fill(WFX,y,WFW,rh,RGB(8,10,14)); continue; }
    const uint8_t*r=wf_row(k,NPT);
    for(int i=0;i<NPT;i++){ float v=(r[i]/20.f-1.f)/(mx-1.f); int c=(int)(v*31.f+0.5f); if(c<0)c=0; if(c>31)c=31;
      int x0=wf_cx(i), x1=wf_cx(i+1); gfx_fill(x0,y,x1-x0,rh,pal[c]); } }
  int yb=wf_y0+WFR*rh;
  gfx_fill(WFX-12,wf_y0,8,yb-wf_y0,BG); gfx_fill(WFX,wf_y0-8,WFW,6,BG); gfx_fill(WFX,yb+2,WFW,6,BG);
  if(cur<NBANDS){ gfx_fill(se0,wf_y0-8,2,6,BANDC); gfx_fill(se1,wf_y0-8,2,6,BANDC); gfx_fill(se0,yb+2,2,6,BANDC); gfx_fill(se1,yb+2,2,6,BANDC); }
  if(mk_mode){ int x=(wf_cx(mk_i)+wf_cx(mk_i+1))/2; gfx_fill(x-1,wf_y0-8,3,6,TXT); gfx_fill(x-1,yb+2,3,6,TXT);
    if(wf_sel<wf_n) gfx_fill(WFX-12,wf_y0+wf_sel*rh,8,rh>2?rh:2,TXT); } }
static void wf_push_band(void){ uint8_t v[NPT]; for(int i=0;i<NPT;i++){ float q=swr_at(i)*20.f; v[i]=(uint8_t)(q>255.f?255.f:q); } wf_push(v,NPT); if(wf_sel) wf_sel++; if(wf_sel>=WFR) wf_sel=WFR-1; }
static void readout(void){                   /* two fixed-width lines, overwritten in place (no blanking between sweeps) */
  if(ui_rx_mode||(ui_meas_hook&&(!rf_on||!have_data))){ gfx_fill(10,408,580,62,BG); ro_dirty=0; return; }
  if(ro_dirty){ gfx_fill(10,408,580,62,BG); ro_dirty=0; }
  if(ui_meas_hook&&!bst[cur].cal_done){ ro_line(14,412,3,"NOT CALIBRATED",32,WARN); ro_line(14,446,2,"PRESS CALIBRATE FOR ACCURATE SWR AND IMPEDANCE",48,TXT); return; }
  const band_t*b=B(cur); char t[52]; int mi=0; float mv=1e9f;
  for(int i=0;i<NPT;i++){ float v=swr_at(i); if(v<mv){mv=v;mi=i;} }
  { int bi=-1; float bv=1e9f; for(int i=0;i<NPT;i++) if(in_band(i)){ float v=swr_at(i); if(v<bv){bv=v;bi=i;} }
    if(bi>=0&&bv<=mv+0.1f){ mv=bv; mi=bi; } }      /* a flat trace has no real dip outside the band: report the in-band best */
  int ci=(int)((float)(NPT-1)*((b->f0+b->f1)/2-sw0)/(sw1-sw0)+0.5f); char*e; uint32_t bf=pt_khz(mi), q=sw1-sw0>20000?10:1;
  if(mv>=10.f) ro_line(14,412,3,"NO MATCH IN THIS RANGE",32,WARN);
  else { e=put_s(t,"BEST SWR "); e=put_fix2(e,mv); e=put_s(e," AT "); e=put_mhz(e,bf-bf%q); e=put_s(e," MHZ"); *e=0; ro_line(14,412,3,t,32,ACC); }
  int zi=mk_mode?mk_i:ci;
  float gr=g_re[zi], gi=g_im[zi], den=(1.f-gr)*(1.f-gr)+gi*gi, zr=50.f*(1.f-gr*gr-gi*gi)/den, zx=50.f*2.f*gi/den; if(zr<0.f) zr=0.f;
  if(mk_mode&&wf_sel>0&&bst[cur].view>=2&&wf_sel<wf_n){ uint32_t mf=pt_khz(mk_i); e=put_s(t,"MARKER "); e=put_mhz(e,mf-mf%q); e=put_s(e," MHZ  SWR ");
    e=put_fix2(e,wf_row(wf_sel,NPT)[mk_i]/20.f); e=put_s(e,"  "); e=put_u(e,(uint32_t)wf_sel); e=put_s(e,wf_sel==1?" SWEEP AGO":" SWEEPS AGO"); *e=0; ro_line(14,446,2,t,48,TXT); return; }
  if(mk_mode){ uint32_t mf=pt_khz(mk_i); e=put_s(t,"MARKER "); e=put_mhz(e,mf-mf%q); e=put_s(e," MHZ  SWR "); e=put_fix2(e,swr_at(mk_i)); e=put_s(e,"  Z "); }
  else if(mv>=10.f){ ro_line(14,446,2,gr>0.5f?"SWR OVER 10: OPEN CIRCUIT OR NOTHING CONNECTED":gr<-0.5f?"SWR OVER 10: LOOKS LIKE A SHORT CIRCUIT":"SWR OVER 10: ANTENNA IS FAR OFF THIS BAND",48,TXT); return; }
  else { e=put_s(t,"CENTRE "); e=put_fix2(e,swr_at(ci)); e=put_s(e,"  Z "); }
  if(zr>2000.f||zx>2000.f||zx<-2000.f) e=put_s(e,"OVER 2K"); else { e=put_u(e,(uint32_t)(zr+0.5f)); e=put_s(e,zx<0?"-J":"+J"); e=put_u(e,(uint32_t)((zx<0?-zx:zx)+0.5f)); } *e=0;
  if(mk_mode){ ro_line(14,446,2,t,48,TXT); return; }
  ro_line(14,446,2,t,28,TXT);
  if(cur<NBANDS){ const char*h=bf<b->f0?"BELOW BAND: SHORTEN":bf>b->f1?"ABOVE BAND: LENGTHEN":"IN BAND"; int n=0; while(h[n])n++; char p[24]; int k=0; while(k<20-n) p[k++]=' '; for(int j=0;j<n;j++) p[k++]=h[j]; p[k]=0;
    gfx_text(350,446,p,2,(bf<b->f0||bf>b->f1)?WARN:ACC,BG); }
  else ro_line(350,446,2,"",20,TXT); }
static void chart(void){ gfx_fill(10,CY,590,CH+2,BG); tr_on=0; tkx=-1; if(ui_rx_mode) return;
  if(ui_meas_hook&&!rf_on){ gfx_text(40,200,"THIS BAND IS BELOW 23.5 MHZ",3,WARN,BG); gfx_text(40,240,"LOW-BAND SIGNAL SOURCE NOT BUILT YET",2,TXT,BG); return; }
  if(ui_meas_hook&&!have_data){ gfx_text(40,200,"MEASURING...",3,TXT,BG); return; }
  int v=bst[cur].view;
  if(v==1){ chart_smith(0); return; }
  if(v==0){ swr_ph=CH-50; chart_swr(0); return; }
  if(v==2){ swr_ph=150; chart_swr(0); tr_on=3; wf_y0=CY+10+150+40; wf_y1=CY+CH-4; }
  else { swr_ph=CH-50; { const band_t*b=B(cur); int pw=CW-70; se0=WFX+(int)((float)(pw-2)*(b->f0-sw0)/(sw1-sw0)); se1=WFX+(int)((float)(pw-2)*(b->f1-sw0)/(sw1-sw0)); }
    wf_y0=CY+18; wf_y1=CY+CH-40; char t[24]; char*e=put_mhz(t,sw0); *e=0; int yb=wf_y0+WFR*((wf_y1-wf_y0)/WFR);
    gfx_text(WFX,yb+12,t,2,DIM,BG); e=put_mhz(t,sw1); e=put_s(e," MHZ"); *e=0; gfx_text(WFX+WFW-gfx_textw(t,2),yb+12,t,2,DIM,BG);
    gfx_text(CX,wf_y0,"NOW",2,DIM,BG); tr_on=4; }
  wf_draw_band(); }
static void chart_refresh(void){             /* new sweep, same view: replace only the trace, so nothing blinks */
  int v=bst[cur].view;
  if(v==0&&tr_on==1) chart_swr(1); else if(v==1&&tr_on==2) chart_smith(1);
  else if(v==2&&tr_on==3){ chart_swr(1); tr_on=3; wf_draw_band(); } else if(v==3&&tr_on==4) wf_draw_band(); else chart(); }
static void band_header(void){ const band_t*b=B(cur); char t[40]; bstate_t*s=&bst[cur];
  gfx_fill(0,0,LCD_W,46,BG); gfx_text(10,8,b->name,4,ACC,BG);
  char*e=put_mhz(t,b->f0); e=put_s(e," - "); e=put_mhz(e,b->f1); e=put_s(e," MHZ"); *e=0; gfx_text(250,6,t,2,TXT,BG);
  if(!ui_meas_hook) gfx_text(250,26,"DEMO DATA - RF ENGINE NOT INSTALLED",2,WARN,BG);
  else if(!rf_on) gfx_text(250,26,"NOT AVAILABLE YET          ",2,WARN,BG);
  else if(meas_err) gfx_text(250,26,"RECEIVER ERROR             ",2,WARN,BG);
  else gfx_text(250,26,s->cal_done?"LIVE - CALIBRATED          ":"LIVE - NOT CALIBRATED (RAW)",2,s->cal_done?ACC:WARN,BG);
  const char*c=s->saved?"CAL: SAVED":s->cal_done?"CAL: NOT SAVED":"CAL: NONE"; gfx_text(LCD_W-10-gfx_textw(c,2),6,c,2,s->saved?ACC:DIM,BG); }
static void band_draw(void){ sw_ms=-2; if(ui_ms_hook) sw_t0=ui_ms_hook(); wf_n=0; wf_head=0; wf_sel=0; gfx_fill(0,0,LCD_W,LCD_H,BG); band_header(); sweep_range(cur); ro_dirty=1; if(!ui_meas_hook) demo_sweep(B(cur)); else { sw_i=0; have_data=0; } chart(); readout(); for(int i=0;i<6;i++) side_item(i); }
static const char*cal_msg[4]={"","1/3 CONNECT OPEN - PRESS OK","2/3 CONNECT SHORT - PRESS OK","3/3 CONNECT 50 OHM LOAD - OK"};
/* ---------- storage: slot per band (0..NBANDS), slot 30 = settings ---------- */
int (*ui_store_write)(int slot,const void*buf,unsigned len);
const void*(*ui_store_ptr)(int slot);
#define REC_MAGIC 0x4A43414Cu      /* "JCAL" */
#define SET_MAGIC 0x4A534554u      /* "JSET" */
typedef struct { uint32_t magic, sw0, sw1; uint8_t npt, view, swr_i, smith_i, cal, pad[3]; float c[3][NPT][2]; uint32_t sum; } rec_t;
typedef struct { uint32_t magic; uint8_t region, wide, pad[2]; uint32_t sum; } set_t;
static uint32_t csum(const void*p,unsigned n){ const uint8_t*b=p; uint32_t s=0x1234u; while(n--) s=s*31u+*b++; return s; }
static rec_t rec;
static int bslot(int i){ return i==CB?36:i<28?i:i==NBANDS?28:32+(i-28); }   /* storage slot: old bands keep theirs, custom stays 28, VHF/UHF get 32/33 */
static const rec_t* rec_ok(int slot){ const rec_t*r=ui_store_ptr(slot); return (r&&r->magic==REC_MAGIC&&r->npt==NPT&&r->sum==csum(r,sizeof(rec_t)-4))?r:0; }
static void band_load(int i){               /* take the stored record if it was made for exactly this sweep range */
  if(!ui_store_ptr) return; const rec_t*r=rec_ok(bslot(i));
  sweep_range(i);
  if((!r||r->sw0!=sw0||r->sw1!=sw1)&&grp_of(i)==1) r=rec_ok(19);     /* MESH US / EU: take over a cal saved on the old Meshtastic pad */
  if(!r||r->sw0!=sw0||r->sw1!=sw1) return;
  if(i==CB){ cab_t=r->pad[0]<NCAB?r->pad[0]:0; cab_m=r->pad[1]&1; cab_mode=(r->pad[1]>>1)&1; cab_lb=r->pad[2]<NCABB?r->pad[2]:0; }
  bst[i].view=r->view&3; bst[i].swr_i=r->swr_i&3; bst[i].smith_i=r->smith_i<3?r->smith_i:0; bst[i].cal_done=r->cal?1:0; bst[i].saved=1;
  if(r->cal) for(int k=0;k<3;k++) for(int p=0;p<NPT;p++){ calv[i][k][p][0]=r->c[k][p][0]; calv[i][k][p][1]=r->c[k][p][1]; } }
static void bands_load(void){ for(int i=0;i<NBANDS;i++) band_load(i); band_load(CB); }
static int band_save(int i){                /* 0 = written and verified */
  if(!ui_store_write) return -1; sweep_range(i);
  for(unsigned k=0;k<sizeof rec;k++) ((uint8_t*)&rec)[k]=0;
  if(i==CB){ rec.pad[0]=(uint8_t)cab_t; rec.pad[1]=(uint8_t)(cab_m|cab_mode<<1); rec.pad[2]=(uint8_t)cab_lb; }
  rec.magic=REC_MAGIC; rec.sw0=sw0; rec.sw1=sw1; rec.npt=NPT; rec.view=bst[i].view; rec.swr_i=bst[i].swr_i; rec.smith_i=bst[i].smith_i; rec.cal=bst[i].cal_done;
  if(rec.cal) for(int k=0;k<3;k++) for(int p=0;p<NPT;p++){ rec.c[k][p][0]=calv[i][k][p][0]; rec.c[k][p][1]=calv[i][k][p][1]; }
  rec.sum=csum(&rec,sizeof rec-4); return ui_store_write(bslot(i),&rec,sizeof rec); }
static void set_save(void){ if(!ui_store_write) return; set_t s={SET_MAGIC,(uint8_t)region,(uint8_t)wide,{(uint8_t)(avg_i|(fast<<7)|0x40),(uint8_t)bright},0}; s.sum=csum(&s,sizeof s-4); ui_store_write(30,&s,sizeof s); }
static void set_load(void){ if(!ui_store_ptr) return; const set_t*s=ui_store_ptr(30); if(!s||s->magic!=SET_MAGIC||s->sum!=csum(s,sizeof(set_t)-4)) return;
  region=s->region<NREGION?s->region:0; wide=s->wide?1:0; avg_i=(s->pad[0]&0x3F)<3?(s->pad[0]&0x3F):0; fast=(s->pad[0]&0x40)?(avg_i?0:(s->pad[0]>>7)):(avg_i?0:1);   /* not chosen yet (V1.2 settings): FAST */ bright=(s->pad[1]>=1&&s->pad[1]<=5)?s->pad[1]:5; }
/* ---------- menu ---------- */
#define NMENU 9
static const char*menu_lbl[NMENU]={"","CLEAR SAVED CALS","TOUCH CALIBRATION","BRIGHTNESS","","","BATTERY","ABOUT","BACK"};
static rect_t menu_rect(int i){ if(i==NMENU-1){ rect_t r={10,336,780,62}; return r; } rect_t r={(int16_t)(10+(i%2)*395),(int16_t)(56+(i/2)*70),385,62}; return r; }
static void menu_item(int i){ char t[40]; const char*l=menu_lbl[i]; if(i==3){ char*e=put_s(t,"BRIGHTNESS: "); e=put_u(e,(uint32_t)bright); *e=0; l=t; }
  if(i==6){ unsigned mv=ui_batt_hook?ui_batt_hook():0; if(mv<2000u) l="BATTERY: NO READING"; else { char*e=put_s(t,"BATTERY: "); e=put_u(e,mv/1000u); *e++='.'; e=put_u(e,(mv%1000u)/100u); e=put_u(e,(mv%100u)/10u); e=put_s(e," V  "); e=put_u(e,(uint32_t)batt_pct(mv)); *e++='%'; *e=0; l=t; } }
  if(i==5) l=fast?"SWEEP: FAST":avg_i==0?"SWEEP: NORMAL":avg_i==1?"SWEEP: AVERAGE 2X":"SWEEP: AVERAGE 4X"; if(i==7&&ui_diag_hook) l="ABOUT / DIAGNOSTICS"; if(i==0){ char*e=put_s(t,"REGION: "); e=put_s(e,region_name[region]); *e=0; l=t; } if(i==4) l=wide?"MARGIN: WIDE":"MARGIN: NORMAL"; button(menu_rect(i),l,0,2,i==focus,0); }
static void menu_draw(void){ gfx_fill(0,0,LCD_W,LCD_H,BG); gfx_text(10,10,"MENU",4,ACC,BG); for(int i=0;i<NMENU;i++) menu_item(i); }
/* ---------- custom frequency ---------- */
static char fld[2][10]; static int fsel;
static const char*key_lbl[16]={"1","2","3","DEL","4","5","6","CLR","7","8","9","NEXT",".","0","GO","BACK"};
static rect_t key_rect(int i){ rect_t r={(int16_t)(330+(i%4)*116),(int16_t)(60+(i/4)*102),108,94}; return r; }
static void fld_draw(void){ for(int f=0;f<(kp_len?1:2);f++){ int y=90+f*150; gfx_text(14,y-30,kp_len?(cab_m?"LENGTH, M":"LENGTH, FT"):f?"STOP MHZ":"START MHZ",3,DIM,BG);
    gfx_fill(10,y,300,64,PANEL); gfx_frame(10,y,300,64,f==fsel?4:2,f==fsel?ACC:EDGE); gfx_text(22,y+16,fld[f],4,TXT,PANEL); } }
static void custom_draw(void){ gfx_fill(0,0,LCD_W,LCD_H,BG); gfx_text(10,10,kp_len?"KNOWN CABLE LENGTH":"CUSTOM FREQUENCY",3,ACC,BG); gfx_text(14,400,kp_len?"EMPTY OR 0 CLEARS IT":"RANGE 1 - 6300 MHZ",2,DIM,BG); fld_draw();
  for(int i=0;i<16;i++) button(key_rect(i),key_lbl[i],0,3,i==focus,0); }
static int parse_khz(const char*s,uint32_t*out){ uint32_t ip=0,fp=0,fd=0; int dot=0,n=0;
  for(;*s;s++,n++){ if(*s=='.'){ if(dot)return 0; dot=1; } else if(dot){ if(fd<3){fp=fp*10+(*s-'0');fd++;} } else { ip=ip*10+(*s-'0'); if(ip>7000)return 0; } }
  if(!n) return 0; while(fd<3){fp*=10;fd++;} *out=ip*1000+fp; return 1; }
/* ---------- cable tester: length / velocity factor / impedance from a 1-23 MHz sweep, loss on a calibrated band ---------- */
typedef struct { const char*name; float vf, k1, k2; uint8_t z0; } cable_t;   /* matched loss, dB per 100 ft = k1*sqrt(MHz) + k2*MHz */
static const cable_t cables[NCAB]={              /* typical datasheet figures, fitted through 100 and 1000 MHz */
 {"RG-58",0.66f,0.4241f,0.006588f,50},{"RG-8X",0.78f,0.3437f,0.002632f,50},{"RG-213",0.66f,0.2047f,0.001525f,50},
 {"LMR-400",0.85f,0.1300f,0.f,50},{"LMR-240",0.84f,0.2355f,0.000454f,50},{"LMR-195",0.80f,0.3600f,0.f,50},
 {"LMR-600",0.87f,0.0848f,0.000018f,50},{"9913",0.84f,0.1243f,0.000569f,50},{"RG-174",0.66f,0.8800f,0.f,50},
 {"RG-316",0.70f,0.8000f,0.f,50},{"RG-6/75",0.82f,0.2000f,0.f,75},
 {"RG-178",0.69f,1.3601f,0.001990f,50},{"RG-405",0.70f,0.6069f,0.001307f,50},{"RG-402",0.70f,0.3729f,0.000707f,50}};
static const int8_t cab_bands[NCABB]={5,10,11,13,16,21};   /* loss check bands: 20M 10M 6M 2M 70CM 23CM */
static float cab_known;                                 /* known length in metres, 0 = not entered */
static float co_re[NPT], co_im[NPT], cs_re[NPT], cs_im[NPT], co_t, cs_t; static int co_ok, cs_ok;   /* last open / short sweep (for Z0) */
static int m_ok, m_end; static float m_trt, m_len, m_loss, m_lf, m_z0;    /* last length result: round trip us, metres at spec VF, one-way dB at m_lf MHz, ohms */
static float c_log10(float x){ if(x<1e-30f) return -30.f; union{ float f; uint32_t u; } v={x}; int e=(int)((v.u>>23)&255)-127; v.u=(v.u&0x7FFFFFu)|0x3F800000u;
  float t=(v.f-1.f)/(v.f+1.f), t2=t*t, ln=2.f*t*(1.f+t2*(1.f/3+t2*(1.f/5+t2*(1.f/7+t2*(1.f/9)))));
  return (ln+(float)e*0.69314718f)*0.43429448f; }
static float c_atan2(float y,float x){ float ax=x<0?-x:x, ay=y<0?-y:y; if(ax<1e-30f&&ay<1e-30f) return 0.f;
  float a=ay>ax?ax/ay:ay/ax, s=a*a, r=(((((-0.0117212f*s+0.05265332f)*s-0.11643287f)*s+0.19354346f)*s-0.33262347f)*s+0.99997726f)*a;
  if(ay>ax) r=1.5707963f-r; if(x<0) r=3.1415927f-r; return y<0?-r:r; }
static float cab_spec(float mhz,float len_m){ const cable_t*c=&cables[cab_t]; return (c->k1*__builtin_sqrtf(mhz)+c->k2*mhz)*len_m/30.48f; }
static char* put_len(char*p,float m){ float v=cab_m?m:m/0.3048f; if(v>99999.f) v=99999.f; uint32_t t=(uint32_t)(v*10.f+0.5f); p=put_u(p,t/10); *p++='.'; *p++='0'+t%10; return put_s(p,cab_m?" M":" FT"); }
static void cab_side(int i){ char t[20]; const char*l1, *l2=0;
  if(i==0){ l1=cables[cab_t].name; l2="CABLE TYPE"; }
  else if(i==1){ l1=cab_mode?"LOSS":"LENGTH"; l2="TEST"; }
  else if(i==2){ if(cab_mode){ l1=B(cab_bands[cab_lb])->name; l2="LOSS BAND"; } else { l1=cab_m?"METRES":"FEET"; l2="UNITS"; } }
  else if(i==3) l1="CALIBRATE";
  else if(i==4){ if(cab_known>0.f){ char*e=put_len(t,cab_known); *e=0; l1=t; } else l1="NOT SET"; l2="KNOWN LENGTH"; }
  else l1="BACK";
  button(side_rect(i),l1,l2,2,i==focus,0); }
static void cab_header(void){ char t[48], *e=t; const cable_t*c=&cables[cab_t]; bstate_t*s=&bst[cur];
  gfx_fill(0,0,LCD_W,48,BG); gfx_text(10,8,"CABLE TEST",4,ACC,BG);
  e=put_s(e,c->name); e=put_s(e,"  VF "); e=put_fix2(e,c->vf); e=put_s(e,"  "); e=put_u(e,c->z0); e=put_s(e," OHM"); *e=0; gfx_text(270,6,t,2,TXT,BG);
  e=t; e=put_s(e,cab_mode?B(cur)->name:"1-12 MHZ"); e=put_s(e,!ui_meas_hook?" - DEMO":meas_err?" - RECEIVER ERROR":s->cal_done?" - CALIBRATED":" - NOT CALIBRATED"); *e=0;
  gfx_text(270,26,t,2,s->cal_done&&!meas_err?ACC:WARN,BG); }
static void hdr(void){ if(screen==S_CABLE) cab_header(); else band_header(); }
#define CRY(k) (64+(k)*46)
static void cab_row(int k,const char*lbl,const char*val,uint16_t c){ gfx_fill(10,CRY(k),590,30,BG); gfx_text(14,CRY(k)+8,lbl,2,DIM,BG); if(val) gfx_text(200,CRY(k)+3,val,3,c,BG); }
static void cab_verdict(const char*m,uint16_t c){ gfx_fill(10,342,590,58,BG); gfx_frame(10,342,590,58,2,c); gfx_text(26,360,m,3,c,BG); }
static void cab_blank(const char*why,const char*l2,const char*l3){ gfx_fill(10,56,590,346,BG); gfx_text(24,140,why,3,WARN,BG);
  if(l2) gfx_text(24,184,l2,2,TXT,BG); if(l3) gfx_text(24,208,l3,2,TXT,BG); }
static float cab_median(float*v,int n){ for(int i=1;i<n;i++){ float x=v[i]; int j=i; while(j>0&&v[j-1]>x){ v[j]=v[j-1]; j--; } v[j]=x; } return n?v[n/2]:0.f; }
static void cab_len_calc(void){                  /* far-end reflection: its phase falls 360 degrees per (1 / round-trip delay) of frequency */
  m_lf=0.f; const cable_t*c=&cables[cab_t]; float z=(float)c->z0, ph[NPT], w[NPT], ms=0.f, mt=0.f; int nt=0;
  for(int i=0;i<NPT;i++){ float gr=g_re[i], gi=g_im[i];
    if(c->z0!=50){ float dr=1.f-gr, den=dr*dr+gi*gi;                     /* 75 ohm cable: re-reference the reflection to the cable's own Z0 */
      if(den<1e-9f){ gr=1.f; gi=0.f; }
      else { float zr=50.f*(1.f-gr*gr-gi*gi)/den, zi=100.f*gi/den, nr=zr-z, dr2=zr+z, d2=dr2*dr2+zi*zi; gr=(nr*dr2+zi*zi)/d2; gi=(zi*dr2-nr*zi)/d2; } }
    ph[i]=c_atan2(gi,gr); w[i]=gr*gr+gi*gi; float m=__builtin_sqrtf(w[i]); ms+=m; if(i>=NPT-6){ mt+=m; nt++; m_lf+=pt_khz(i)*0.001f; }
    if(i){ float d=ph[i]-ph[i-1]; while(d>3.1415927f) d-=6.2831853f; while(d<-3.1415927f) d+=6.2831853f; ph[i]=ph[i-1]+d; } }
  m_ok=0; if(ms/NPT<0.06f) return;
  float sw=0,sx=0,sy=0,sxx=0,sxy=0; for(int i=0;i<NPT;i++){ float x=pt_khz(i)*0.001f; sw+=w[i]; sx+=w[i]*x; sy+=w[i]*ph[i]; sxx+=w[i]*x*x; sxy+=w[i]*x*ph[i]; }
  float d=sw*sxx-sx*sx; if(d<1e-9f) return;
  float sl=(sw*sxy-sx*sy)/d, b=(sy-sl*sx)/sw;                      /* weighted straight line: rad per MHz, and the phase at 0 Hz */
  while(b>3.1415927f) b-=6.2831853f; while(b<-3.1415927f) b+=6.2831853f;
  m_end=(b>1.5707963f||b<-1.5707963f); m_trt=(sl<0.f?-sl:sl)/6.2831853f;   /* either phase direction: the low band source can mix with the image, which flips the sign */   /* 0 Hz phase near 0 = open end, near 180 = shorted end */
  m_len=m_trt*0.5f*299.792458f*c->vf; mt/=(float)nt; m_lf/=(float)nt; m_loss=-10.f*c_log10(mt); if(m_loss<0.f) m_loss=0.f; m_ok=1;
  float*re=m_end?cs_re:co_re, *im=m_end?cs_im:co_im; for(int i=0;i<NPT;i++){ re[i]=g_re[i]; im[i]=g_im[i]; }   /* kept for Z0 */
  if(m_end){ cs_ok=1; cs_t=m_trt; } else { co_ok=1; co_t=m_trt; }
  m_z0=0.f; float dt=co_t-cs_t; if(dt<0) dt=-dt;
  if(co_ok&&cs_ok&&dt<=0.05f*(co_t>cs_t?co_t:cs_t)+0.002f){        /* same cable seen open and shorted: Z0 = sqrt(Zopen * Zshort), exact for any line */
    float v[NPT]; int n=0;
    for(int i=0;i<NPT;i++){ float ar=1.f-co_re[i], ai=co_im[i], br=1.f-cs_re[i], bi=cs_im[i], pr=1.f+co_re[i], qr=1.f+cs_re[i];
      float da=ar*ar+ai*ai, db=br*br+bi*bi, na=pr*pr+ai*ai, nb=qr*qr+bi*bi; if(da<0.0025f||db<0.0025f||na<0.0025f||nb<0.0025f) continue;
      v[n++]=50.f*__builtin_sqrtf(__builtin_sqrtf(na*nb/(da*db))); }   /* |Zo*Zs| = 2500 |1+Go||1+Gs| / (|1-Go||1-Gs|) */
    if(n>=5) m_z0=cab_median(v,n); } }
static void cab_show(void){ char t[40], *e; const cable_t*c=&cables[cab_t];
  if(!ui_meas_hook){ cab_blank("NEEDS THE RF ENGINE",0,0); return; }
  if(!bst[cur].cal_done){ cab_blank(cab_mode?"CALIBRATE THIS BAND FIRST":"CALIBRATE FIRST","PRESS CALIBRATE AND FIT OPEN, SHORT","AND LOAD WHERE THE CABLE PLUGS IN."); return; }
  if(!have_data){ cab_blank("MEASURING...",0,0); return; }
  gfx_fill(10,130,590,100,BG);
  if(cab_mode==0){
    if(m_ok==2){ cab_blank("OUT OF RANGE","LONGER THAN ABOUT 2.2 US ROUND TRIP","(700 FT RG-58, 950 FT LMR-400)."); return; }
    if(!m_ok){ cab_blank("NO REFLECTION SEEN","LEAVE THE FAR END OPEN OR SHORT IT.","A LOAD OR ANTENNA HIDES THE END."); return; }
    float vf=0.f; if(cab_known>0.f&&m_trt>0.0005f) vf=cab_known/(m_trt*0.5f*299.792458f);
    e=put_len(t,vf>0.f?cab_known:m_len); *e=0; cab_row(0,vf>0.f?"KNOWN LENGTH":"LENGTH",t,ACC);
    if(vf>0.f){ e=put_len(t,m_len); e=put_s(e," AT SPEC VF"); *e=0; cab_row(1,"MEASURED",t,TXT); }
    else { e=put_fix2(t,m_trt*500.f); e=put_s(e," NS ONE WAY"); *e=0; cab_row(1,"DELAY",t,TXT); }
    cab_row(2,"FAR END",m_end?"SHORT":"OPEN",TXT);
    float sp=cab_spec(m_lf,vf>0.f?cab_known:m_len);
    e=put_fix2(t,m_loss); e=put_s(e," DB (SPEC "); e=put_fix2(e,sp); e=put_s(e,")"); *e=0; cab_row(3,"LOSS 11 MHZ",t,TXT);
    if(vf>0.f){ e=put_fix2(t,vf); e=put_s(e," (SPEC "); e=put_fix2(e,c->vf); e=put_s(e,")"); *e=0; } else { e=put_s(t,"SET KNOWN LENGTH"); *e=0; }
    cab_row(4,"VEL. FACTOR",t,vf>0.f?TXT:DIM);
    if(m_z0>0.f){ e=put_u(t,(uint32_t)(m_z0+0.5f)); e=put_s(e," OHM"); *e=0; cab_row(5,"IMPEDANCE",t,TXT); }
    else cab_row(5,"IMPEDANCE",m_end?"NOW OPEN THE FAR END":"NOW SHORT THE FAR END",DIM);
    float dz=m_z0-c->z0; if(dz<0) dz=-dz;
    if(m_z0>0.f&&dz>0.12f*c->z0){ e=put_s(t,"CHECK: Z0 IS "); e=put_u(e,(uint32_t)(m_z0+0.5f)); e=put_s(e," OHM"); *e=0; cab_verdict(t,WARN); }
    else if(m_loss>1.5f*sp+0.3f) cab_verdict("CHECK: LOSS HIGH",WARN);
    else if(m_trt<0.0005f) cab_verdict(cab_known>0.f?"CHECK: CAL DONE AT CABLE END?":"CHECK: NO LENGTH - CAL AT END?",WARN);
    else if(vf>1.f||(vf>0.f&&vf<0.3f)) cab_verdict("CHECK: KNOWN LENGTH WRONG?",WARN);
    else if(vf>0.f&&(vf-c->vf>0.05f||c->vf-vf>0.05f)) cab_verdict("CHECK: VF OFF - WRONG TYPE?",WARN);
    else cab_verdict(vf>0.f&&m_z0>0.f?"LOOKS GOOD":"LOOKS GOOD SO FAR",ACC);
    return; }
  float s=0.f, f=0.f; int n=0; for(int i=0;i<NPT;i++) if(in_band(i)){ s+=__builtin_sqrtf(g_re[i]*g_re[i]+g_im[i]*g_im[i]); f+=pt_khz(i)*0.001f; n++; }
  if(!n) return; s/=(float)n; f/=(float)n;
  if(s<0.03f){ cab_blank("NO REFLECTION SEEN","OPEN OR SHORT THE FAR END (OR THE","LOSS IS OVER 15 DB)."); return; }
  float rl=-20.f*c_log10(s), len=cab_known>0.f?cab_known:m_ok==1?m_len:0.f, lo=rl*0.5f;
  e=put_fix2(t,lo); e=put_s(e," DB"); *e=0; cab_row(0,"CABLE LOSS",t,ACC);
  e=put_fix2(t,rl); e=put_s(e," DB"); *e=0; cab_row(1,"RETURN LOSS",t,TXT);
  if(len>0.f){ e=put_len(t,len); if(cab_known<=0.f) e=put_s(e," (MEAS)"); *e=0; } else { e=put_s(t,"RUN LENGTH TEST"); *e=0; }
  cab_row(2,"LENGTH",t,len>0.f?TXT:DIM);
  float sp=len>0.f?cab_spec(f,len):0.f;
  if(len>0.f){ e=put_fix2(t,sp); e=put_s(e," DB AT "); e=put_u(e,(uint32_t)(f+0.5f)); e=put_s(e," MHZ"); *e=0; cab_row(3,"SPEC LOSS",t,TXT);
    float x=lo-sp; e=put_fix2(t,x>0.f?x:0.f); e=put_s(e," DB"); *e=0; cab_row(4,"EXTRA LOSS",t,TXT); }
  else { cab_row(3,"SPEC LOSS",0,TXT); cab_row(4,"EXTRA LOSS",0,TXT); }
  cab_row(5,"FAR END","OPEN OR SHORT",DIM);
  if(len<=0.f) cab_verdict("MEASURE LENGTH FOR A VERDICT",DIM);
  else if(lo>1.8f*sp+0.4f) cab_verdict("BAD: LOSS FAR TOO HIGH",WARN);
  else if(lo>1.3f*sp+0.25f) cab_verdict("CHECK: LOSS A LITTLE HIGH",WARN);
  else cab_verdict("GOOD: LOSS WITHIN SPEC",ACC); }
static void cab_result(void){ if(cab_mode==0) cab_len_calc(); cab_show(); gfx_fill(0,49,600,3,BG); }
static void cab_draw(void){ gfx_fill(0,0,LCD_W,LCD_H,BG); have_data=0; sw_i=0; cab_header(); cab_show(); for(int i=0;i<6;i++) cab_side(i); }
static void go(int s,int f);
static void cab_enter(int f){ cur=cab_mode?cab_bands[cab_lb]:CB; go(S_CABLE,f); }
static void cab_retarget(void){ cur=cab_mode?cab_bands[cab_lb]:CB; sweep_range(cur); have_data=0; sw_i=0;
  rf_on=ui_meas_hook&&sw0>=50u; cab_header(); cab_show(); for(int i=0;i<6;i++) cab_side(i); }
static void cab_leave(void){                    /* remember type, units, test and band in the cable cal record (only if one is saved) */
  if(!ui_store_ptr||!bst[CB].saved) return; const rec_t*r=rec_ok(bslot(CB));
  if(r&&r->pad[0]==cab_t&&r->pad[1]==(cab_m|cab_mode<<1)&&r->pad[2]==cab_lb) return;
  band_save(CB); }
/* ---------- navigation ---------- */

/* ---------- DRONE SCAN (test build): receive-only power sweep through port 2 ----------
   The source is off; an antenna on port 2 feeds the receiver, which steps across a band. Each point is the IF power
   with the first LO above the frequency, and (IMAGE REJECT on) again with the LO below it: a real signal shows in both,
   an image (90 MHz away) only in one, so the lower of the two is kept. Levels are dB above the median of the sweep. */
int (*ui_scan_hook)(unsigned khz,int side,int gain,float*db);
typedef struct { const char*name; uint32_t f0,f1; } sband_t;
static const sband_t sbands[4]={{"5.8G FPV",5640000u,5950000u},{"2.4G",2400000u,2484000u},{"1.2G FPV",1070000u,1370000u},{"900M",860000u,930000u}};
#define NSP 156
static float sp_v[NSP], sp_pk[NSP], sp_floor;
static int sc_b, sc_hold, sc_rej=1, sc_gain=3, sc_thr=1, sc_i, sc_have, sc_over, sc_over_now, sc_err;
static const uint8_t thr_db[3]={6,10,15};
static const uint16_t ch58[40]={5865,5845,5825,5805,5785,5765,5745,5725, 5733,5752,5771,5790,5809,5828,5847,5866,
  5705,5685,5665,5645,5885,5905,5925,5945, 5740,5760,5780,5800,5820,5840,5860,5880, 5658,5695,5732,5769,5806,5843,5880,5917};
static const char ch58b[5]={'A','B','E','F','R'};
static const uint16_t ch12[8]={1080,1120,1160,1200,1240,1280,1320,1360};
#define SPX 74
#define SPW 520
#define SPY 62
static int sph=140, sc_view;
static int swy0=236, swrh=3;                   /* waterfall top and row height on the scan screen */                   /* bar height; VIEW: 0 split, 1 waterfall, 2 bars */
#define SPDB 40
static uint32_t sp_khz(int i){ const sband_t*b=&sbands[sc_b]; return b->f0+(uint32_t)((float)(b->f1-b->f0)*i/(NSP-1)+0.5f); }
static float sp_val(int i){ return sc_hold?sp_pk[i]:sp_v[i]; }
static int sp_y(float db){ if(db<0.f) db=0.f; if(db>SPDB) db=SPDB; return SPY+sph-(int)(db*sph/SPDB); }
static void sp_bar(int i){
  if(sc_view==1) return;
  int x=SPX+i*SPW/NSP, w=SPW/NSP-1; if(w<1) w=1;
  float d=sp_val(i)-sp_floor; int y=sp_y(d);
  gfx_fill(x,SPY,w,y-SPY,BG);
  for(int k=10;k<SPDB;k+=10){ int gy=sp_y((float)k); if(gy>=SPY&&gy<y) gfx_fill(x,gy,w,1,GRID); }
  int ty=sp_y((float)thr_db[sc_thr]); if(ty<y) gfx_fill(x,ty,w,1,WARN);
  gfx_fill(x,y,w,SPY+sph-y,d>=thr_db[sc_thr]?WARN:TRACE); }
static void sp_axes(void){
  if(sc_view==1){ int yb=swy0+48*swrh; gfx_fill(10,yb,590,34,BG); char t[16]; char*e=put_mhz(t,sbands[sc_b].f0/1000u*1000u); *e=0; gfx_text(SPX,yb+8,t,2,DIM,BG);
    e=put_mhz(t,sbands[sc_b].f1); e=put_s(e," MHZ"); *e=0; gfx_text(SPX+SPW-gfx_textw(t,2),yb+8,t,2,DIM,BG);
    if(sc_b==0) for(int c=32;c<40;c++){ int x=SPX+(int)((float)(ch58[c]*1000u-sbands[0].f0)*SPW/(float)(sbands[0].f1-sbands[0].f0)); gfx_fill(x,yb+1,2,5,BANDC); }
    if(sc_b==2) for(int c=0;c<8;c++){ int x=SPX+(int)((float)(ch12[c]*1000u-sbands[2].f0)*SPW/(float)(sbands[2].f1-sbands[2].f0)); gfx_fill(x,yb+1,2,5,BANDC); }
    return; }
  gfx_fill(10,SPY-8,590,sph+40,BG);
  for(int k=0;k<=SPDB;k+=10){ char t[8]; char*e=put_u(t,(uint32_t)k); *e=0; int y=sp_y((float)k); gfx_text(20,y-7,t,2,DIM,BG); if(k&&k<SPDB) gfx_fill(SPX,y,SPW,1,GRID); }
  { int y=sp_y((float)thr_db[sc_thr]); gfx_fill(SPX,y,SPW,1,WARN); }
  gfx_frame(SPX-2,SPY-2,SPW+4,sph+4,1,EDGE);
  char t[16]; char*e=put_mhz(t,sbands[sc_b].f0/1000u*1000u); *e=0; gfx_text(SPX,SPY+sph+8,t,2,DIM,BG);
  e=put_mhz(t,sbands[sc_b].f1); e=put_s(e," MHZ"); *e=0; gfx_text(SPX+SPW-gfx_textw(t,2),SPY+sph+8,t,2,DIM,BG);
  if(sc_b==0) for(int c=32;c<40;c++){ int x=SPX+(int)((float)(ch58[c]*1000u-sbands[0].f0)*SPW/(float)(sbands[0].f1-sbands[0].f0)); gfx_fill(x,SPY+sph+2,2,5,BANDC); }
  if(sc_b==2) for(int c=0;c<8;c++){ int x=SPX+(int)((float)(ch12[c]*1000u-sbands[2].f0)*SPW/(float)(sbands[2].f1-sbands[2].f0)); gfx_fill(x,SPY+sph+2,2,5,BANDC); } }
static char* put_chan(char*e,uint32_t khz){            /* nearest analog FPV channel, if within 6 MHz */
  int mhz=(int)((khz+500u)/1000u), best=-1, bd=7;
  if(sc_b==0){ for(int c=0;c<40;c++){ int d=mhz-ch58[c]; if(d<0)d=-d; if(d<bd){ bd=d; best=c; } }
    if(best>=0){ e=put_s(e,"  CH "); *e++=ch58b[best/8]; *e++=(char)('1'+best%8); } }
  else if(sc_b==2){ for(int c=0;c<8;c++){ int d=mhz-ch12[c]; if(d<0)d=-d; if(d<bd){ bd=d; best=c; } }
    if(best>=0){ e=put_s(e,"  CH "); *e++=(char)('1'+best); } }
  return e; }
static void sp_readout(void){
  char t[56]; char*e;
  gfx_fill(10,400,590,78,BG);
  if(sc_err){ gfx_text(14,410,"RECEIVER ERROR - NO SAMPLES",3,WARN,BG); return; }
  if(!sc_have){ gfx_text(14,410,"FIRST SWEEP...",3,TXT,BG); return; }
  int bi=0; float bv=-1e9f; for(int i=0;i<NSP;i++){ float v=sp_val(i); if(v>bv){ bv=v; bi=i; } }
  float d=bv-sp_floor; int hot=d>=thr_db[sc_thr];
  e=put_s(t,hot?"SIGNAL ":"PEAK "); e=put_mhz(e,(sp_khz(bi)+500u)/1000u*1000u); e=put_s(e," MHZ  +"); e=put_u(e,(uint32_t)(d<0?0:d+0.5f)); e=put_s(e," DB");   /* dB above the sweep median */
  e=put_chan(e,sp_khz(bi)); *e=0;
  gfx_text(14,406,t,3,hot?WARN:ACC,BG);
  e=put_s(t,"FLOOR "); e=put_fix2(e,sp_floor); e=put_s(e," DB(ADC)  GAIN "); e=put_u(e,(uint32_t)sc_gain);
  if(sc_over) e=put_s(e,"  OVERLOAD: LOWER GAIN");
  *e=0; gfx_text(14,446,t,2,sc_over?WARN:DIM,BG); }
static void scan_side(int i){
  static const char*hl[2]={"OFF","PEAK (FADES)"}, *rj[2]={"OFF","ON"}, *tl[3]={"6 DB","10 DB","15 DB"}, *gl[4]={"0","1","2","3"};
  if(i==0) button(side_rect(0),"BAND",sbands[sc_b].name,2,i==focus,0);
  else if(i==1) button(side_rect(1),"HOLD",hl[sc_hold],2,i==focus,0);
  else if(i==2){ static const char*vw[3]={"SPLIT","WATERFALL","BARS"}; (void)rj; button(side_rect(2),"VIEW",vw[sc_view],2,i==focus,0); }
  else if(i==3) button(side_rect(3),"RX GAIN",gl[sc_gain],2,i==focus,0);
  else if(i==4) button(side_rect(4),"ALERT",tl[sc_thr],2,i==focus,0);
  else button(side_rect(5),"BACK",0,3,i==focus,0); }
#define SWC 78
static void scan_layout(void){ if(sc_view==0){ sph=140; swy0=236; swrh=3; } else if(sc_view==1){ sph=0; swy0=62; swrh=6; } else { sph=300; swy0=0; swrh=0; } }
static void scan_frame(void){ scan_layout(); gfx_fill(10,52,590,344,BG); if(sc_view!=2) gfx_text(20,swy0,"NOW",2,DIM,BG); }
static void scan_restart(void){ wf_n=0; wf_head=0; scan_frame(); sc_i=0; sc_have=0; sc_over=0; sc_over_now=0; sc_err=0; for(int i=0;i<NSP;i++) sp_pk[i]=-1e9f; sp_axes(); sp_readout(); }
static void scan_draw(void){
  gfx_fill(0,0,LCD_W,LCD_H,BG); gfx_text(10,10,"DRONE SCAN",4,ACC,BG);
  gfx_text(260,8,"ANTENNA ON PORT 2",2,DIM,BG); gfx_text(260,28,"RECEIVE ONLY - NOTHING IS TRANSMITTED",2,DIM,BG);
  for(int i=0;i<6;i++) scan_side(i); scan_restart(); }
static void scan_wf_draw(void){
  if(sc_view==2) return;
  uint16_t pal[32]; for(int k=0;k<32;k++) pal[k]=wf_col((float)k/31.f);
  for(int k=0;k<48;k++){ int y=swy0+k*swrh;
    if(k>=wf_n){ gfx_fill(SPX,y,SPW,swrh,RGB(8,10,14)); continue; }
    const uint8_t*r=wf_row(k,SWC);
    for(int c=0;c<SWC;c++){ int q=r[c]*31/120; if(q>31) q=31; int x0=SPX+SPW*c/SWC, x1=SPX+SPW*(c+1)/SWC; gfx_fill(x0,y,x1-x0,swrh,pal[q]); } } }   /* full red at 30 dB */
static float median(void){ static float t[NSP]; for(int i=0;i<NSP;i++){ float v=sp_v[i]; int j=i; while(j&&t[j-1]>v){ t[j]=t[j-1]; j--; } t[j]=v; } return t[NSP/2]; }
static void scan_step(void){
  uint32_t f=sp_khz(sc_i); float a, b; int e=ui_scan_hook(f,0,sc_gain,&a);
  if(e==1||e==9){ if(!sc_err){ sc_err=1; sp_readout(); } return; }
  if(e==3) sc_over_now=1;
  if(sc_rej){ e=ui_scan_hook(f,1,sc_gain,&b); if(e==3) sc_over_now=1; if(e==0||e==3){ if(b<a) a=b; } }
  if(sc_err){ sc_err=0; sp_readout(); }
  sp_v[sc_i]=a; sp_pk[sc_i]-=1.f; if(a>sp_pk[sc_i]) sp_pk[sc_i]=a;   /* peak hold fades 1 dB per sweep */
  if(sc_have) sp_bar(sc_i);
  else { gfx_fill(SPX+sc_i*SPW/NSP,sc_view==1?swy0:SPY+sph-3,SPW/NSP,3,DIM); }
  if(++sc_i>=NSP){ sc_i=0; sp_floor=median(); sc_over=sc_over_now; sc_over_now=0;
    if(!sc_have){ sc_have=1; sp_axes(); }
    { uint8_t v[SWC]; for(int c=0;c<SWC;c++){ float d=sp_v[2*c]; if(sp_v[2*c+1]>d) d=sp_v[2*c+1]; d=(d-sp_floor)*4.f; v[c]=(uint8_t)(d<0.f?0.f:d>255.f?255.f:d); } wf_push(v,SWC); scan_wf_draw(); }
    for(int i=0;i<NSP;i++) sp_bar(i);
    sp_readout(); } }
static int nitems(void){ return screen==S_GRID?NPG+4:screen==S_BAND||screen==S_SCAN||screen==S_CABLE?6:screen==S_MENU?NMENU:screen==S_RFID?grp_n[grp]+1:16; }
static rect_t item_rect(int i){ return screen==S_GRID?grid_rect(i):screen==S_BAND||screen==S_SCAN||screen==S_CABLE?side_rect(i):screen==S_MENU?menu_rect(i):screen==S_RFID?grp_rect(i):key_rect(i); }
static void item_draw(int i){ if(screen==S_GRID)grid_item(i); else if(screen==S_SCAN)scan_side(i); else if(screen==S_CABLE)cab_side(i); else if(screen==S_BAND)side_item(i); else if(screen==S_MENU)menu_item(i); else if(screen==S_RFID)grp_item(i); else button(key_rect(i),key_lbl[i],0,3,i==focus,0); }
static void go(int s,int f){ screen=s; focus=f; cal_step=0; mk_mode=0;
  if(s==S_BAND||s==S_CABLE) sweep_range(cur);
  rf_on=ui_meas_hook&&(s==S_BAND||s==S_CABLE)&&sw0>=50u; meas_err=0;
  if(ui_rf_hook&&!rf_on) ui_rf_hook(0); if(s==S_GRID)grid_draw(); else if(s==S_BAND)band_draw(); else if(s==S_MENU)menu_draw(); else if(s==S_RFID)grp_draw(); else if(s==S_SCAN)scan_draw(); else if(s==S_CABLE)cab_draw(); else custom_draw(); }
static void activate(int i){ bstate_t*s=&bst[cur];
  if(screen==S_GRID){
    if(i<NPG){ int k=page_list[pg][i]; if(k==P_SCAN){ go(S_SCAN,0); return; } if(k==P_CABLE){ cab_enter(0); return; } if(k==P_RFID||k==P_MESH){ grp=k==P_RFID?0:1; go(S_RFID,0); } else { cur=k; go(S_BAND,0); } return; }
    int j=i-NPG;
    if(j==0||j==3){ pg^=1; go(S_GRID,NPG+j); }                        /* < and > flip the page; focus stays on the arrow */
    else if(j==1){ kp_len=0; fld[0][0]=fld[1][0]=0; fsel=0; go(S_CUSTOM,0); }
    else go(S_MENU,0);
    return; }
  if(screen==S_SCAN){
    if(i==0){ sc_b=(sc_b+1)%4; sc_rej=sc_b==0||sc_b==2; sc_hold=!sc_rej;          /* analog video bands: steady carriers; 2.4G / 900M: short packets */
      scan_side(0); scan_side(1); scan_restart(); }
    else if(i==1){ sc_hold^=1; scan_side(1); for(int k=0;k<NSP;k++) sp_pk[k]=sp_v[k]; if(sc_have){ for(int k=0;k<NSP;k++) sp_bar(k); sp_readout(); } }
    else if(i==2){ sc_view=(sc_view+1)%3; scan_side(2); scan_frame(); sp_axes(); scan_wf_draw(); if(sc_have){ for(int k=0;k<NSP;k++) sp_bar(k); } sp_readout(); }   /* image reject now follows the band */
    else if(i==3){ sc_gain=(sc_gain+1)%4; scan_side(3); scan_restart(); }
    else if(i==4){ sc_thr=(sc_thr+1)%3; scan_side(4); if(sc_have){ sp_axes(); for(int k=0;k<NSP;k++) sp_bar(k); sp_readout(); } }
    else { int p=grid_pos(P_SCAN); go(S_GRID,p>=0?p:NPG+1); }
    return; }
  if(screen==S_CABLE){
    if(i==0){ cab_t=(cab_t+1)%NCAB; co_ok=cs_ok=0; m_z0=0.f; cab_header(); cab_side(0); if(have_data) cab_result(); }
    else if(i==1){ cab_mode^=1; cab_retarget(); }
    else if(i==2){ if(cab_mode){ cab_lb=(cab_lb+1)%NCABB; cab_retarget(); } else { cab_m^=1; cab_side(2); cab_side(4); if(have_data) cab_show(); } }
    else if(i==3){ if(ui_meas_hook&&!rf_on){ toast("NOT AVAILABLE ON THIS BAND YET",WARN); return; } cal_step=1; toast(cal_msg[1],FOCUS); }
    else if(i==4){ kp_len=1; fld[0][0]=fld[1][0]=0; fsel=0; go(S_CUSTOM,0); }
    else { cab_leave(); int p=grid_pos(P_CABLE); go(S_GRID,p>=0?p:NPG+1); }
    return; }
  if(screen==S_RFID){ if(i<grp_n[grp]){ cur=grp_first[grp]+i; go(S_BAND,0); } else { int p=grid_pos(grp_pad[grp]); go(S_GRID,p); } return; }
  if(screen==S_BAND){
    if(i==0){ s->view=(s->view+1)&3; wf_sel=0; chart(); side_item(0); side_item(1); }
    else if(i==1){ if(s->view==1&&!ui_rx_mode) s->smith_i=(s->smith_i+1)%3; else s->swr_i=(s->swr_i+1)%4; chart(); side_item(1); }
    else if(i==2){
      if(ui_meas_hook&&(!s->cal_done||!have_data)){ toast("CALIBRATE FIRST, THEN USE THE MARKER",WARN); return; }
      mk_mode=(mk_mode+1)%3; wf_sel=0;
      if(mk_mode==1){ float mv=1e9f; for(int k=0;k<NPT;k++){ float v=swr_at(k); if(v<mv){mv=v;mk_i=k;} } }       /* starts on the best point */
      side_item(2); chart(); readout(); }
    else if(i==3){ if(ui_meas_hook&&!rf_on){ toast("NOT AVAILABLE ON THIS BAND YET",WARN); return; } mk_mode=0; side_item(2); cal_step=1; toast(cal_msg[1],FOCUS); }
    else if(i==4){
      static int armed, armed_band;
      if(ui_store_write&&s->saved&&!(armed&&armed_band==cur)){ armed=1; armed_band=cur; toast("SAVED. PRESS AGAIN TO CLEAR IT",WARN); return; }
      if(ui_store_write&&s->saved){ static const uint32_t zero=0; armed=0; int e=ui_store_write(bslot(cur),&zero,4);
        if(!e){ s->saved=0; s->cal_done=0; mk_mode=0; side_item(2); sw_i=0; band_header(); } toast(e?"CLEAR FAILED":"CAL FOR THIS BAND CLEARED",e?WARN:ACC); return; }
      armed=0;
      if(!ui_store_write){ s->saved=s->cal_done; band_header(); toast(s->cal_done?"SAVED: CAL + VIEW SETTINGS":"SAVED VIEW - NO CAL YET",ACC); }
      else { int e=band_save(cur); sweep_range(cur); sw_i=0; s->saved=!e; band_header();
        if(e){ char t[32]; char*q=put_s(t,"SAVE FAILED - CODE "); q=put_u(q,(uint32_t)e); *q=0; toast(t,WARN); }
        else toast(s->cal_done?"SAVED - KEPT AFTER POWER OFF":"SAVED VIEW - NO CAL YET",ACC); } }
    else if(grp_of(cur)>=0){ grp=grp_of(cur); go(S_RFID,cur-grp_first[grp]); }
    else { int p=cur<NBANDS?grid_pos(cur):-1; go(S_GRID,p>=0?p:NPG+1); }
    return; }
  if(screen==S_MENU){ if(i==NMENU-1){ go(S_GRID,NPG+2); return; }
    gfx_fill(10,408,780,62,BG);
    if(i==0){ int old=region; region=(region+1)%NREGION;
      for(int k=0;k<NBANDS;k++) if(bands_r[old][k].f0!=bands[k].f0||bands_r[old][k].f1!=bands[k].f1){ bst[k].cal_done=0; bst[k].saved=0; }   /* a cal only fits the range it was made for */
      bands_load(); set_save();                                 /* saved cals made for the new edges come back */
      menu_item(0); gfx_text(14,426,region?"EU BAND EDGES IN USE":"US BAND EDGES IN USE",3,ACC,BG); }
    else if(i==4){ wide=!wide; for(int k=0;k<NBANDS;k++){ bst[k].cal_done=0; bst[k].saved=0; } bands_load(); set_save(); menu_item(4);
      gfx_text(14,412,wide?"WIDE MARGIN: SEES FURTHER OFF-BAND":"NORMAL MARGIN",3,ACC,BG); gfx_text(14,446,"SWEEP RANGES CHANGED - CALS SAVED FOR THIS MARGIN ARE KEPT",2,TXT,BG); }
    else if(i==2&&ui_touch_cal_hook){ ui_touch_cal_hook(); menu_draw(); }
    else if(i==3){ bright=bright%5+1; if(ui_bl_hook) ui_bl_hook(bright); set_save(); menu_item(3); }
    else if(i==6){ menu_item(6); }                               /* press to re-read */
    else if(i==5){ if(fast){ fast=0; avg_i=0; } else if(avg_i==0) fast=1; else avg_i=(avg_i+1)%3;
      set_save(); menu_item(5); gfx_fill(10,420,780,40,BG); gfx_text(14,426,fast?"QUICKEST, A LITTLE MORE NOISE":avg_i?"STEADIER TRACE, SLOWER SWEEP":"STANDARD SPEED AND NOISE",3,ACC,BG); }
    else if(i==1){ static int armed; int n=0; for(int k=0;k<=CB;k++) n+=bst[k].saved;
      if(!armed){ armed=1; char t[40]; char*q=put_u(t,(uint32_t)n); q=put_s(q," SAVED - PRESS AGAIN TO CLEAR ALL"); *q=0; gfx_text(14,426,t,3,WARN,BG); return; }
      armed=0; static const uint32_t zero=0; int e=0;
      for(int k=0;k<=CB;k++){ if(bst[k].saved&&ui_store_write) e|=ui_store_write(bslot(k),&zero,4); bst[k].cal_done=0; bst[k].saved=0; }
      gfx_text(14,426,e?"CLEAR FAILED":"ALL CALIBRATIONS CLEARED",3,e?WARN:ACC,BG); }
    else if(i==7&&ui_diag_hook){ ui_diag_hook(); menu_draw(); }
    else gfx_text(14,426,i==7?(ui_about_text?ui_about_text:"JOAT SDR V1.5 - J0AT.COM"):"COMING IN THE NEXT BUILD",3,i==7?ACC:WARN,BG);
    return; }
  /* custom keypad */
  char*f=fld[fsel]; int n=0; while(f[n])n++; const char*k=key_lbl[i];
  if(i==3){ if(n)f[n-1]=0; } else if(i==7){ f[0]=0; } else if(i==11){ if(!kp_len) fsel^=1; }
  else if(i==15){ if(kp_len){ kp_len=0; cab_enter(4); } else go(S_GRID,NPG+1); return; }
  else if(i==14&&kp_len){ uint32_t a=0; if(!fld[0][0]||parse_khz(fld[0],&a)){ cab_known=(float)a*0.001f*(cab_m?1.f:0.3048f); kp_len=0; cab_enter(4); return; }
    gfx_fill(10,420,310,50,BG); gfx_text(14,430,"CHECK THE NUMBER",2,WARN,BG); return; }
  else if(i==14){ uint32_t a,b; if(parse_khz(fld[0],&a)&&parse_khz(fld[1],&b)&&a>=100&&b<=6300000&&a<b){ custom.f0=a; custom.f1=b; cur=NBANDS; bst[NBANDS]=(bstate_t){0}; bst[NBANDS].swr_i=ui_rx_mode?0:SWR_DEFAULT; band_load(NBANDS); go(S_BAND,0); return; }
    gfx_fill(10,420,310,50,BG); gfx_text(14,430,"CHECK START/STOP",2,WARN,BG); return; }
  else if(n<8){ f[n]=k[0]; f[n+1]=0; }
  fld_draw(); }
void ui_event(int ev,int x,int y){
  if((screen==S_BAND||screen==S_CABLE)&&cal_step){            /* calibration wizard owns input */
    if(ev==EV_LEFT){ cal_step=0; sw_i=0; if(screen==S_CABLE) toast("CAL CANCELLED",WARN); else readout(); return; }
    if(ev==EV_OK||ev==EV_TOUCH){
      if(ui_meas_hook){                    /* measure the standard that is fitted now: two sweeps, averaged */
        toast(cal_step==1?"MEASURING OPEN...":cal_step==2?"MEASURING SHORT...":"MEASURING LOAD...",TXT);
        float(*c)[2]=calv[cur][cal_step-1];
        for(int i=0;i<NPT;i++){ float a,b,c2,d; if(ui_meas_hook(pt_khz(i),&a,&b)||ui_meas_hook(pt_khz(i),&c2,&d)){ cal_step=0; meas_err=1; hdr(); toast("RECEIVER ERROR - CAL STOPPED",WARN); return; }
          c[i][0]=0.5f*(a+c2); c[i][1]=0.5f*(b+d); } }
      if(++cal_step>3){ cal_step=0; bst[cur].cal_done=1; bst[cur].saved=0; sw_i=0;
        if(screen==S_CABLE){ have_data=0; int e=ui_store_write?band_save(cur):0; sweep_range(cur); bst[cur].saved=ui_store_write&&!e; cab_header(); cab_show();
          toast(e?"CAL DONE - SAVE FAILED":"CAL SAVED - NOW FIT THE CABLE",e?WARN:ACC); }
        else { band_header(); toast("CAL DONE - PRESS SAVE TO KEEP",ACC); } } else toast(cal_msg[cal_step],FOCUS); }
    return; }
  if(screen==S_BAND&&(have_data||!ui_meas_hook)&&(bst[cur].cal_done||!ui_meas_hook)){
    if(ev==EV_TOUCH&&x>=CX&&x<600&&y>=CY&&y<CY+CH){            /* touch on the chart puts the marker there */
      int best=-1;
      int v=bst[cur].view; int on_wf=(v==3)||(v==2&&y>=wf_y0-8);
      if(on_wf){ int rh=(wf_y1-wf_y0)/WFR; if(rh<1) rh=1; int r=(y-wf_y0)/rh; if(r<0) r=0; if(r>=wf_n) r=wf_n?wf_n-1:0;
        best=0; for(int k=0;k<NPT;k++) if(x>=wf_cx(k)) best=k; wf_sel=r; }
      else if(v!=1){ wf_sel=0; int px=CX+52, pw=CW-70; best=((x-px)*(NPT-1)+(pw-2)/2)/(pw-2); if(best<0)best=0; if(best>NPT-1)best=NPT-1; }
      else if(tr_on==2){ int32_t bd=0x7FFFFFFF; for(int k=0;k<NPT;k++){ int32_t dx=tx[k]-x, dy=ty[k]-y, d=dx*dx+dy*dy; if(d<bd){bd=d;best=k;} } }
      if(best>=0){ int was=mk_mode, of=focus; mk_i=best; mk_mode=1; focus=2; if(of!=2) side_item(of); side_item(2);      /* a tap also selects MARKER: < > so the buttons fine-step from there */
        if(was) chart_refresh(); else chart(); readout(); }
      return; }
    if(mk_mode==1&&focus==2&&(ev==EV_LEFT||ev==EV_RIGHT)){     /* buttons step the marker while MARKER: < > is selected */
      mk_i+=ev==EV_LEFT?-1:1; if(mk_i<0)mk_i=0; if(mk_i>NPT-1)mk_i=NPT-1; chart_refresh(); readout(); return; } }
  int n=nitems(), old=focus;
  if(ev==EV_LEFT) focus=(focus+n-1)%n; else if(ev==EV_RIGHT) focus=(focus+1)%n;
  else if(ev==EV_OK){ activate(focus); return; }
  else if(ev==EV_TOUCH){ for(int i=0;i<n;i++) if(hit(item_rect(i),x,y)){ focus=i; if(old!=i){ item_draw(old); item_draw(i);} activate(i); return; } return; }
  if(old!=focus){ item_draw(old); item_draw(focus); } }
void (*ui_touch_cal_hook)(void);
int ui_band_active(void){ return ((screen==S_BAND||screen==S_CABLE)&&!cal_step&&rf_on)||(screen==S_SCAN&&ui_scan_hook); }
int ui_sweep_step(void){                    /* one sweep point per call; redraws when a sweep completes. Returns 1 while sweeping. */
  if(!ui_band_active()) return 0;
  if(screen==S_SCAN){ scan_step(); return 1; }
  float re=0.f,im=0.f; int n=1<<avg_i;
  for(int k=0;k<n;k++){ float a,b; if(ui_meas_hook(pt_khz(sw_i),&a,&b)){ if(!meas_err){ meas_err=1; hdr(); } return 1; } re+=a; im+=b; }
  re/=(float)n; im/=(float)n;
  if(meas_err){ meas_err=0; hdr(); }
  r_re[sw_i]=re; r_im[sw_i]=im; apply_cal(sw_i);
  if(screen==S_CABLE){ if(++sw_i>=NPT){ sw_i=0; have_data=1; cab_result(); } else gfx_fill(0,49,(600*sw_i)/NPT,3,DIM); return 1; }
  if(++sw_i>=NPT){ sw_i=0; have_data=1; wf_push_band(); chart_refresh(); readout();
    if(ui_ms_hook){ uint32_t t=ui_ms_hook(); if(sw_ms!=-2){ int ms=(int)(t-sw_t0); char b[20]; char*e=put_s(b,"SWEEP "); e=put_fix2(e,ms/1000.f); e=put_s(e," S"); *e=0;
      gfx_fill(LCD_W-190,26,180,16,BG); gfx_text(LCD_W-10-gfx_textw(b,2),26,b,2,DIM,BG); } sw_t0=t; sw_ms=0; } }
  return 1; }
#ifdef HOST
void cab_dbg(float*len,float*trt,float*z0,float*loss,int*end,int*ok){ *len=m_len; *trt=m_trt; *z0=m_z0; *loss=m_loss; *end=m_end; *ok=m_ok; }
void ui_dbg(int i,float*re,float*im,unsigned*khz){ *re=g_re[i]; *im=g_im[i]; *khz=pt_khz(i); }
#endif
int ui_gain(void){ return bst[cur].swr_i; }
void ui_splash(void){ for(int i=0;i<=CB;i++) bst[i].swr_i=ui_rx_mode?0:SWR_DEFAULT; set_load(); if(ui_bl_hook) ui_bl_hook(bright); bands_load(); splash(); delay_ms(3000); }
void ui_home(void){ go(S_GRID,0); }
void ui_redraw(void){ go(screen,focus); }
void ui_start(void){ ui_splash(); ui_home(); }
