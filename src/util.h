#ifndef WMUTIL_H
#define WMUTIL_H
#include "win.h"
static unsigned u_len(const char*s){ unsigned n=0; while(s[n]) n++; return n; }
static void u_cat(char*d,unsigned cap,const char*s){ unsigned n=u_len(d); while(*s&&n+1<cap) d[n++]=*s++; d[n]=0; }
static void u_cpy(char*d,unsigned cap,const char*s){ d[0]=0; u_cat(d,cap,s); }
static void u_hex(char*d,unsigned v,int digits){ const char*h="0123456789ABCDEF"; int i; for(i=digits-1;i>=0;i--){ d[i]=h[v&15]; v>>=4; } d[digits]=0; }
static void u_dec(char*d,unsigned v){ char t[12]; int n=0; do{ t[n++]=(char)('0'+v%10); v/=10; }while(v); int i; for(i=0;i<n;i++) d[i]=t[n-1-i]; d[n]=0; }
static int u_ieq(const char*a,const char*b){ while(*a&&*b){ char x=*a,y=*b; if(x>='A'&&x<='Z')x+=32; if(y>='A'&&y<='Z')y+=32; if(x!=y) return 0; a++;b++; } return *a==*b; }
static void u_dirname(char*p){ int i=(int)u_len(p)-1; while(i>=0&&p[i]!='\\'&&p[i]!='/') i--; p[i+1]=0; }
static int u_exists(const char*p){ return GetFileAttributesA(p)!=INVALID_FILE_ATTRIBUTES; }
#endif
