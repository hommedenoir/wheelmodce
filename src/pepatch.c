#include "pepatch.h"

static u32 rd32(const u8 *p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((u32)p[3]<<24); }
static u16 rd16(const u8 *p){ return (u16)(p[0]|(p[1]<<8)); }
static void wr32(u8 *p,u32 v){ p[0]=(u8)v; p[1]=(u8)(v>>8); p[2]=(u8)(v>>16); p[3]=(u8)(v>>24); }
static void wr16(u8 *p,u16 v){ p[0]=(u8)v; p[1]=(u8)(v>>8); }
static void cpy(u8 *d,const u8 *s,size_t n){ while(n--) *d++=*s++; }
static void zero(u8 *d,size_t n){ while(n--) *d++=0; }
static size_t slen(const char *s){ size_t n=0; while(s[n]) n++; return n; }
static void say(char *m,size_t ms,const char *t){ size_t i=0; if(!m||!ms) return; for(;t[i]&&i+1<ms;i++) m[i]=t[i]; m[i]=0; }
static u32 alignup(u32 v,u32 a){ return (v+a-1)/a*a; }

typedef struct { const u8 *b; size_t len; u32 pe, oh, nsec, secoff, salign, falign, soh; } pe_t;

static int parse(pe_t *p,const u8 *b,size_t len){
    p->b=b; p->len=len;
    if(len<0x400||b[0]!='M'||b[1]!='Z') return 0;
    p->pe=rd32(b+0x3c); if(p->pe+0x100>len||rd32(b+p->pe)!=0x4550) return 0;
    if(rd16(b+p->pe+4)!=0x14c) return 0;                 /* i386 only */
    p->nsec=rd16(b+p->pe+6); p->oh=p->pe+24;
    if(rd16(b+p->oh)!=0x10b) return 0;                     /* PE32 */
    p->secoff=p->oh+rd16(b+p->pe+20);
    p->salign=rd32(b+p->oh+32); p->falign=rd32(b+p->oh+36); p->soh=rd32(b+p->oh+60);
    if(p->secoff+40*p->nsec>len) return 0;
    return 1;
}
static u32 rva2off(const pe_t *p,u32 rva){
    u32 i; for(i=0;i<p->nsec;i++){ const u8 *s=p->b+p->secoff+40*i;
        u32 va=rd32(s+12), vs=rd32(s+8), rs=rd32(s+16), ra=rd32(s+20);
        u32 sz=vs>rs?vs:rs; if(rva>=va&&rva<va+sz) return rva-va+ra; }
    return 0;
}

int wm_is_patched(const u8 *img,size_t len){
    pe_t p; u32 i; if(!parse(&p,img,len)) return 0;
    for(i=0;i<p.nsec;i++){ const u8 *n=img+p.secoff+40*i; const char *w=WM_SECT_NAME; int k,eq=1;
        for(k=0;k<8;k++){ char c=k<(int)slen(w)?w[k]:0; if(n[k]!=(u8)c){eq=0;break;} } if(eq) return 1; }
    return 0;
}

int wm_patch(const u8 *img,size_t len,u8 *out,size_t *outlen,char *msg,size_t ms){
    pe_t p; u32 i, impRva, impOff, nDesc=0, last_end_va=0, file_end=0, certOff, certSize;
    if(!parse(&p,img,len)){ say(msg,ms,"not a 32-bit Windows exe"); return WM_ERR; }
    if(wm_is_patched(img,len)){ say(msg,ms,"already patched"); return WM_ALREADY; }
    if(p.secoff+40*(p.nsec+1)>p.soh){ say(msg,ms,"no room for another section header"); return WM_ERR; }
    impRva=rd32(img+p.oh+96+8*1);
    impOff=rva2off(&p,impRva);
    if(!impRva||!impOff){ say(msg,ms,"import table not found"); return WM_ERR; }
    while(impOff+20*(nDesc+1)<=len){ const u8 *d=img+impOff+20*nDesc; int empty=1,k;
        for(k=0;k<20;k++) if(d[k]){empty=0;break;} if(empty) break; nDesc++; if(nDesc>4096){ say(msg,ms,"import table looks broken"); return WM_ERR; } }

    for(i=0;i<p.nsec;i++){ const u8 *s=img+p.secoff+40*i;
        u32 e=rd32(s+12)+alignup(rd32(s+8)>rd32(s+16)?rd32(s+8):rd32(s+16),p.salign); if(e>last_end_va) last_end_va=e;
        e=rd32(s+20)+rd32(s+16); if(e>file_end) file_end=e; }

    /* Authenticode signature lives at the end of the file and is not mapped.
       Editing the exe breaks it anyway, so drop it (backup keeps the original). */
    certOff=rd32(img+p.oh+96+8*4); certSize=rd32(img+p.oh+96+8*4+4);
    { size_t keep=len; if(certOff&&certSize&&certOff+certSize==len&&certOff>=file_end) keep=certOff;
      if(keep>file_end) file_end=(u32)keep; }   /* keep any other overlay data */
    file_end=alignup(file_end,p.falign);

    /* new section layout (offsets inside the section) */
    { u32 descBytes=20*(nDesc+2);
      u32 o_desc=0, o_ilt=alignup(descBytes,8), o_iat=o_ilt+8, o_hint=o_iat+8,
          o_func=o_hint, o_dll=alignup(o_func+2+(u32)slen(WM_FUNC_NAME)+1,2), raw;
      u32 secRva=last_end_va, secOff=file_end;
      u32 vsize=o_dll+(u32)slen(WM_DLL_NAME)+1;
      u8 *sh, *sec;
      raw=alignup(vsize,p.falign);
      cpy(out,img,len<file_end?len:file_end);
      if(len<file_end) zero(out+len,file_end-len);
      sec=out+secOff; zero(sec,raw);
      cpy(sec+o_desc,img+impOff,20*nDesc);                  /* old descriptors, unchanged */
      { u8 *d=sec+o_desc+20*nDesc;                           /* ours */
        wr32(d+0,secRva+o_ilt); wr32(d+4,0); wr32(d+8,0); wr32(d+12,secRva+o_dll); wr32(d+16,secRva+o_iat); }
      wr32(sec+o_ilt,secRva+o_func); wr32(sec+o_iat,secRva+o_func);
      wr16(sec+o_func,0); cpy(sec+o_func+2,(const u8*)WM_FUNC_NAME,slen(WM_FUNC_NAME));
      cpy(sec+o_dll,(const u8*)WM_DLL_NAME,slen(WM_DLL_NAME));
      /* section header */
      sh=out+p.secoff+40*p.nsec; zero(sh,40);
      cpy(sh,(const u8*)WM_SECT_NAME,slen(WM_SECT_NAME));
      wr32(sh+8,vsize); wr32(sh+12,secRva); wr32(sh+16,raw); wr32(sh+20,secOff);
      wr32(sh+36,0xC0000040);                                /* initialized data, read, write */
      wr16(out+p.pe+6,(u16)(p.nsec+1));
      wr32(out+p.oh+56,alignup(secRva+vsize,p.salign));       /* SizeOfImage */
      wr32(out+p.oh+64,0);                                   /* CheckSum */
      wr32(out+p.oh+96+8*1,secRva+o_desc); wr32(out+p.oh+96+8*1+4,20*(nDesc+1));
      wr32(out+p.oh+96+8*4,0); wr32(out+p.oh+96+8*4+4,0);    /* signature gone */
      wr32(out+p.oh+96+8*11,0); wr32(out+p.oh+96+8*11+4,0);  /* bound imports would be stale */
      *outlen=secOff+raw;
    }
    say(msg,ms,"ok");
    return WM_OK;
}
