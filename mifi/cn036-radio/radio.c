#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <signal.h>
typedef unsigned long long Mask;
typedef struct {unsigned a,b,c;} Item;
static FILE *out;
static void fail(const char *s){fprintf(out,"{\"error\":\"%s\"}\n",s);exit(1);}
#define BIT(n) (1ULL<<((n)-1))
#define LIMIT ((1ULL<<43)-1)
static unsigned le(const unsigned char *p,int n){
 unsigned v=0;while(n)v=(v<<8)|p[--n];return v;
}
typedef struct {unsigned char buf[4096]; unsigned n;} Reply;
static unsigned char *field(Reply *r,unsigned id,unsigned min){
 for(unsigned i=0;i+3<=r->n;){
  unsigned len=le(r->buf+i+1,2);
  if(len>r->n-i-3)return NULL;
  if(r->buf[i]==id)return len>=min?r->buf+i+3:NULL;
  i+=3+len;
 }
 return NULL;
}
static void cell(unsigned char *p,int index){
 static const int bands[]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,17,33,34,35,36,37,38,39,40,18,19,20,21,24,25,41,42,43,23,26,32,125,126,127,28,29,30,66,0,46,27,31,47,48,71};
 static const char *bw[]={"1.4","3","5","10","15","20"};
 unsigned b=le(p+8,2)-120, w=le(p+4,4);
 fprintf(out,"{\"index\":%d,\"pci\":%u,\"earfcn\":%u,\"band\":%d,\"mhz\":%s,\"state\":%u}",index,le(p,2),le(p+2,2),b<sizeof bands/sizeof *bands?bands[b]:0,w<6?bw[w]:"null",index<0?2:le(p+10,4));
}
static void cells(Reply *r){
 unsigned char *p=field(r,19,10),*a=field(r,21,1),*s=field(r,18,14),*idx=field(r,20,1);
 fputs("{\"cells\":[",out);
 if(p)cell(p,-1);
 if(a && *a && field(r,21,1+15*(*a))){
  for(int i=0;i<*a;i++){if(i||p)fputc(',',out);cell(a+1+15*i,a[15+15*i]);}
 }else if(s){if(p)fputc(',',out);cell(s,idx?*idx:0);}
 fputs("]}\n",out);
}
#ifndef UNIT_TEST
static void *api;
static void *sym(void *h,const char *name){
 void *s=h?dlsym(h,name):NULL;if(!s)fail("library");return s;
}
static void query(int nas,Reply *r){
 void *lib=dlopen("libqmiservices.so.1",RTLD_NOW);
 void *cci=dlopen("libqmi_cci.so.1",RTLD_NOW);
 void *(*service)(int,int,int)=sym(lib,nas?"nas_get_service_object_internal_v01":"dms_get_service_object_internal_v01");
 int (*init)(void*,unsigned,void*,void*,void*,unsigned,void**)=sym(cci,"qmi_client_init_instance");
 int (*sendraw)(void*,unsigned,void*,unsigned,void*,unsigned,unsigned*,unsigned)=sym(cci,"qmi_client_send_raw_msg_sync");
 int (*release)(void*)=sym(cci,"qmi_client_release");
 void *obj=service(1,nas?202:57,6),*h=NULL;
 unsigned long scratch[256]={0};
 if(!obj||init(obj,0xffff,NULL,NULL,scratch,2000,&h))fail("qmi_init");
 int rc=sendraw(h,nas?0xac:0x45,NULL,0,r->buf,sizeof r->buf,&r->n,3000);
 release(h);
 if(rc||r->n>sizeof r->buf)fail("qmi_io");
 unsigned char *v=field(r,2,4);if(!v||le(v,2))fail("qmi_reply");
}
static Mask capabilities(void){
 Reply r={0};query(0,&r);unsigned char *p=field(&r,16,8);
 if(!p)fail("capabilities");
 return le(p,4)|((Mask)le(p+4,4)<<32);
}
#define API(name,...) ((int(*)(__VA_ARGS__))sym(api,"modem2_" #name))
static int get(Item x){
 int v=-1,rc;
 if(!x.a)rc=API(get_ca_enabled,int*)(&v);
 else if(!x.b)rc=API(get_lte_band_enabled,int,int*)(x.a,&v);
 else if(!x.c)rc=API(get_ca_bands_enabled,int,int,int*)(x.a,x.b,&v);
 else rc=API(get_ca_tri_bands_enabled,int,int,int,int*)(x.a,x.b,x.c,&v);
 return rc||v<0||v>1?-1:v;
}
static int set(Item x,int v){
 if(!x.a)return API(set_ca_enabled,int)(v);
 if(!x.b)return API(set_lte_band_enabled,int,int)(x.a,v);
 if(!x.c)return API(set_ca_bands_enabled,int,int,int)(x.a,x.b,v);
 return API(set_ca_tri_bands_enabled,int,int,int,int)(x.a,x.b,x.c,v);
}
#else
#include "tests/backend.h"
#endif
static Mask current(Mask caps){
 Mask m=0;
 for(unsigned i=1;i<=43;i++)if(caps&BIT(i)){
  int v=get((Item){i,0,0});if(v<0)return ~0ULL;
  if(v)m|=BIT(i);
 }
 return m;
}
static int change(Item x,int v){
 int rc=set(x,v);int actual=get(x);
 return !rc&&actual==v;
}
static void apply(Mask caps,Mask old,Mask target){
 if(old==~0ULL||!target||(target&~caps)||old!=current(caps)||!old)fail("invalid_or_stale");
 unsigned order[43],n=0;
 for(int v=1;v>=0;v--)for(unsigned i=1;i<=43;i++){
  if(!((old^target)&BIT(i))||!!(target&BIT(i))!=v)continue;
  order[n++]=i;
  if(!change((Item){i,0,0},v))goto rollback;
 }
 if(current(caps)==target)return;
rollback:;
 int ok=1;
 while(n){unsigned i=order[--n];if(!change((Item){i,0,0},!!(old&BIT(i))))ok=0;}
 fail(ok?"restored":"restore_failed");
}
static void run(char *line){
 char op[12],extra;unsigned a,b,c; Mask prev,want;
 if(sscanf(line,"%11s %u %u %u %llx %llx %c",op,&a,&b,&c,&prev,&want,&extra)!=6)fail("format");
 if(!strcmp(op,"live")){Reply r={0};query(1,&r);cells(&r);return;}
 if(!strcmp(op,"ca")||!strcmp(op,"readca")){
  if(a>43||b>43||c>43||(!a&&(b||c))||(a&&!b)||prev>1||want>1)fail("combo");
  if(a){Mask cap=capabilities();Mask required=BIT(a)|BIT(b);if(c)required|=BIT(c);if(required&~cap)fail("unsupported");}
  Item x={a,b,c};int old=get(x);if(old<0)fail("ca_read");
  if(!strcmp(op,"ca")){
   if(prev!=(Mask)old)fail("stale");
   if(prev!=want&&!change(x,want))fail(change(x,old)?"restored":"restore_failed");
   old=want;
  }
  fprintf(out,"{\"enabled\":%d}\n",old);return;
 }
 Mask all=capabilities(),caps=all&LIMIT;
 if(!caps)fail("capabilities");
 if(!strcmp(op,"bands"))apply(caps,prev,want);
 else if(strcmp(op,"info"))fail("operation");
 Mask actual=current(caps);if(actual==~0ULL)fail("band_read");
 fprintf(out,"{\"caps\":\"%llx\",\"active\":\"%llx\",\"extra\":\"%llx\"}\n",caps,actual,all&~LIMIT);
}
#ifndef UNIT_TEST
int main(void){
 out=fdopen(dup(1),"w");if(!out||!freopen("/dev/null","w",stdout))return 1;
 signal(SIGPIPE,SIG_IGN);umask(077);
 char input[242]={0},key[34]={0};FILE *f=fopen("/etc/radio.key","r");
 if(!f||!fgets(key,sizeof key,f)||strlen(key)!=32||!fgets(input,sizeof input,stdin)||strlen(input)<34||input[32]!=' '||memcmp(input,key,32))fail("auth");
 fclose(f);
 int lock=open("/run/radio.lock",O_CREAT|O_RDWR|O_NOFOLLOW,0600);
 if(lock<0||flock(lock,LOCK_EX|LOCK_NB))fail("busy");
 api=dlopen("/opt/nvtl/lib/libmodem2_api.so",RTLD_NOW);
 run(input+33);return 0;
}
#endif
