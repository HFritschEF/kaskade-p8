#include "kaskade.h"
#include "instrument.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <time.h>
static uint8_t flash[GROOVE_FLASH_BYTES];
uint32_t fm1_flash_size(void){return sizeof flash;}
int fm1_flash_read(uint32_t o,void*d,size_t n){memcpy(d,flash+o,n);return 0;}
int fm1_flash_write(uint32_t o,const void*d,size_t n){memcpy(flash+o,d,n);return 0;}
int fm1_flash_erase(uint32_t o){memset(flash+o,0xff,4096);return 0;}
uint32_t groove_crc32(uint32_t c,const void*d,unsigned n){const uint8_t*p=d;while(n--){c^=*p++;for(int k=0;k<8;k++)c=c&1?(c>>1)^0xedb88320U:c>>1;}return c;}
static double block_rms(int notes[],int nn,double secs,int *bad,double*pk){
  int32_t out[FM1_BLOCK_WORDS]; double s=0;long c=0;*bad=0;*pk=0;
  {int32_t o[FM1_BLOCK_WORDS];kaskade_render_add(o);}
  for(int i=0;i<nn;i++) kaskade_note(notes[i],108);
  int blocks=(int)(secs*44100/128);
  for(int b=0;b<blocks;b++){memset(out,0,sizeof out);kaskade_render_add(out);
    double bs=0; for(int i=0;i<FM1_BLOCK_WORDS;i++){double x=out[i]/8388608.0; if(!isfinite(x))*bad=1; if(fabs(x)>*pk)*pk=fabs(x); bs+=x*x;}
    static double win[8]; win[b%8]=bs; if(b>=8){double w=0;for(int k=0;k<8;k++)w+=win[k]; if(w>s){s=w;c=8*FM1_BLOCK_WORDS;}}}
  for(int i=0;i<nn;i++) kaskade_note(notes[i],0);
  for(int b=0;b<200;b++){memset(out,0,sizeof out);kaskade_render_add(out);}
  return 10*log10(s/c+1e-30);
}
int main(int argc,char**argv){ (void)argv;
  kaskade_init(); kaskade_track_set(0); int measure=argc>1;
  int poly[]={48,55,60,64}, mono[]={48};
  double mn=99,mx=-99; int badany=0;
  for(unsigned i=0;i<kaskade_preset_count();i++){
    kaskade_preset_load(i,-1);
    const struct kaskade_patch*p=kaskade_patch_get(); int m=p->g[KG_MODE];
    int bad; double pk; double db=block_rms(m==0||m==3?poly:mono,m==0||m==3?4:1,1.2,&bad,&pk);
    if(measure){printf("%u %.2f %.3f\n",i,db,pk);continue;}
    if(db<mn)mn=db;
    if(db>mx)mx=db;
    badany|=bad;
    if(db<-22||db>-12||bad||pk>.99) printf("  %3u %-12s %6.1f dB peak %.2f %s\n",i,kaskade_preset_name(i),db,pk,bad?"NaN!":"");
  }
  if(measure) return 0;
  printf("Presets: RMS %.1f .. %.1f dB, NaN %d\n",mn,mx,badany);
  /* Multi: 6 Stimmen verschiedene Presets */
  struct kaskade_patch q=*kaskade_patch_get(); q.g[KG_MODE]=KASKADE_MULTI; q.g[KG_MVOICES]=2; kaskade_patch_set(&q);
  int32_t out[FM1_BLOCK_WORDS];
  for(int l=0;l<6;l++) kaskade_preset_load(l*20+3,l);
  kaskade_render_add(out);for(int k=0;k<6;k++) kaskade_note(60+k,100);
  memset(out,0,sizeof out); kaskade_render_add(out); kaskade_render_add(out);
  printf("Multi-Maske nach 6 Noten: %x\n",kaskade_active_mask());
  /* CPU: 6 Stimmen Poly, Zeit pro Block */
  kaskade_preset_load(21,-1); kaskade_render_add(out); for(int k=0;k<6;k++) kaskade_note(50+k*3,100);
  clock_t t0=clock(); int N=20000; for(int b=0;b<N;b++){kaskade_render_add(out);} double us=(double)(clock()-t0)/CLOCKS_PER_SEC*1e6/N;
  printf("Host: %.1f us pro 128er Block mit 6 Stimmen (Budget 2902 us)\n",us);
  /* Speicher */
  kaskade_preset_load(5,-1); kaskade_track_set(3); int r=kaskade_store(7); kaskade_preset_load(0,-1); kaskade_track_set(1);
  int r2=kaskade_load(7); printf("Speichern %d, Laden %d, Spur %u, Name %.12s\n",r,r2,kaskade_track(),kaskade_patch_get()->name);
  printf("Leerer Platz: %d, Spur %u\n",kaskade_load(9),kaskade_track());
  char t[12]; kaskade_layer_text(KL_CUT,75,t); printf("Anzeige Cutoff 75: %s; ",t); kaskade_layer_text(KL_FEG,80,t); printf("FEG: %s; ",t);
  kaskade_layer_text(KL_AA,15,t); printf("Attack: %s; ",t); kaskade_layer_text(KL_LEVEL,40,t); printf("Level: %s\n",t);
  return 0;
}
