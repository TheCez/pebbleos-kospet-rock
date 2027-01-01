/* Host check of the ST7789 crisp 3/2 row: run scripts/check_crisp_row.sh */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define FB_W 144U
#define FB_H 168U
#define MIN(a,b) ((a)<(b)?(a):(b))
#define PBL_MIN MIN
struct pbl_display_buffer { uint8_t *data; uint32_t pitch; };
static uint16_t s_rgb444[256];
#include "crisp_body.inc"
static uint8_t px(uint8_t *d, bool rot, int x, int y){ return rot ? d[(FB_H-1-y)*FB_W + FB_W-1-x] : d[y*FB_W+x]; }
static uint8_t mid(uint8_t p,uint8_t a,uint8_t b,uint8_t n){ return (a!=b && a==p && b!=n)?b:a; }
int main(void){
  static uint8_t d[FB_W*FB_H]; uint8_t out[400];
  for (int i=0;i<256;i++) s_rgb444[i]=(uint16_t)(i*16+7)&0xFFF;
  srand(1);
  for (int t=0;t<3;t++) for (int i=0;i<FB_W*FB_H;i++) d[i]= t==0 ? rand()&3 : (t==1 ? ((i%7)==0)*200 : rand());
  for (int rot=0;rot<2;rot++) for (int t=0;t<1;t++) for (int py=0;py<252;py++){
    struct pbl_display_buffer b={d,FB_W};
    uint32_t n=prv_crisp_row(&b,rot,py,out);
    if (n!=324){printf("len %u\n",n);return 1;}
    int ya=py/3*2,k=py%3,yb=MIN(ya+1,FB_H-1);
    uint8_t line[FB_W];
    for (int x=0;x<FB_W;x++) line[x]= k==0?px(d,rot,x,ya): k==2?px(d,rot,x,yb):
        mid(px(d,rot,x,ya>0?ya-1:ya),px(d,rot,x,ya),px(d,rot,x,yb),px(d,rot,x,MIN(yb+1,FB_H-1)));
    uint16_t ref[216]; int m=0;
    for (int x=0;x<FB_W;x+=2){ uint8_t p=x?line[x-1]:line[0]; ref[m++]=s_rgb444[line[x]]; ref[m++]=s_rgb444[mid(p,line[x],line[x+1],line[MIN(x+2,FB_W-1)])]; ref[m++]=s_rgb444[line[x+1]]; }
    for (int i=0;i<216;i+=2){ uint16_t A=(out[i/2*3]<<4)|(out[i/2*3+1]>>4), B=((out[i/2*3+1]&15)<<8)|out[i/2*3+2];
      if (A!=ref[i]||B!=ref[i+1]){printf("mismatch rot%d py%d i%d\n",rot,py,i);return 1;} }
  }
  /* thin-stroke property: 1-px vertical line at any x gives exactly 2 output px */
  for (int lx=1; lx<FB_W-1; lx++){ memset(d,0,sizeof d); for(int y=0;y<FB_H;y++) d[y*FB_W+lx]=255;
    struct pbl_display_buffer b={d,FB_W}; prv_crisp_row(&b,0,0,out); int c=0;
    for (int i=0;i<216;i+=2){ uint16_t A=(out[i/2*3]<<4)|(out[i/2*3+1]>>4), B=((out[i/2*3+1]&15)<<8)|out[i/2*3+2]; c+=(A==s_rgb444[255])+(B==s_rgb444[255]); }
    if (c!=2){printf("line at %d -> %d px\n",lx,c);return 1;} }
  puts("crisp row OK"); return 0; }
