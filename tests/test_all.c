#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/pepatch.h"
#include "../src/sigscan.h"
static u8* rd(const char*p,long*n){FILE*f=fopen(p,"rb");fseek(f,0,2);*n=ftell(f);rewind(f);u8*b=malloc(*n);if(fread(b,1,*n,f)!=(size_t)*n)exit(1);fclose(f);return b;}
/* map like the Windows loader does, then scan .text exactly as the DLL does */
static void scan_mapped(const u8*b){
  unsigned pe=*(unsigned*)(b+0x3c), nsec=*(unsigned short*)(b+pe+6), soi=*(unsigned*)(b+pe+24+56);
  u8*img=calloc(1,soi); const u8*sh=b+pe+24+*(unsigned short*)(b+pe+20); unsigned i;
  memcpy(img,b,0x1000);
  for(i=0;i<nsec;i++){const u8*s=sh+40*i; memcpy(img+*(unsigned*)(s+12),b+*(unsigned*)(s+20),*(unsigned*)(s+16));}
  for(i=0;i<nsec;i++){const u8*s=sh+40*i; if(!memcmp(s,".text",5)){ const wm_sig*g[12]={&WM_SIG_BIKE_PROCESS,&WM_SIG_CAR_PROCESS,&WM_SIG_FIND_PLAYER,&WM_SIG_SHIFT_UP,&WM_SIG_SHIFT_DOWN,&WM_SIG_D3D_DEVICE,
       &WM_SIG_BIKE_PROCESS12,&WM_SIG_CAR_PROCESS12,&WM_SIG_FIND_PLAYER12,&WM_SIG_SHIFT_UP12,&WM_SIG_SHIFT_DOWN12,&WM_SIG_D3D_DEVICE12};
     for(int k=0;k<12;k++){unsigned long at=0;int h=ss_find(img+*(unsigned*)(s+12),*(unsigned*)(s+8),g[k],&at);
       printf("    %s: %d match, VA %08X\n",g[k]->name,h,0x400000+*(unsigned*)(s+12)+(unsigned)at);}}}
  free(img);
}
int main(int c,char**v){ for(int a=1;a<c;a++){ long n; u8*b=rd(v[a],&n); u8*o=malloc(n+0x10000); size_t on; char m[100];
  int r=wm_patch(b,n,o,&on,m,sizeof m); printf("%s\n  patch: %s (%zu -> %zu bytes)\n",v[a],m,(size_t)n,on);
  printf("  original-region unchanged except headers: ");
  { unsigned pe=*(unsigned*)(b+0x3c); long diff=0; for(long i=0x1000;i<(long)(*(unsigned*)(b+pe+24+96+8*4)?*(unsigned*)(b+pe+24+96+8*4):n);i++) if(b[i]!=o[i]) diff++; printf("%ld differing bytes\n",diff);}
  printf("  scan in patched image:\n"); scan_mapped(o);
  char out[300]; snprintf(out,300,"/tmp/t/%d.exe",a); FILE*f=fopen(out,"wb"); fwrite(o,1,on,f); fclose(f); } return 0; }
