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
typedef struct {unsigned char data[32]; unsigned n;} Bands;
typedef struct {unsigned a,b,c;} Item;
static FILE *out;
static void fail(const char *s){fprintf(out,"{\"error\":\"%s\"}\n",s);exit(1);}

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
 unsigned channel=le(p+2,2);
 int number=b<sizeof bands/sizeof *bands?bands[b]:0;
 // This modem's CA report can label E-UTRA B3 as B4 (TS 36.101, 5.7.3).
 if(number==4 && channel>=1200 && channel<=1949)number=3;
 if(number==6 && channel>=2400 && channel<=2649)number=5;
 fprintf(out,"{\"index\":%d,\"pci\":%u,\"earfcn\":%u,\"band\":%d,\"mhz\":%s,\"state\":%u}",index,le(p,2),channel,number,w<6?bw[w]:"null",index<0?2:le(p+10,4));
}
static void cells(Reply *r,int fallback){
 unsigned char *p=field(r,19,10),*a=field(r,21,1),*s=field(r,18,14),*idx=field(r,20,1);
 if(fallback)fputs("{\"enabled\":null,\"control\":false,\"cells\":[",out);
 else fputs("{\"cells\":[",out);
 if(p)cell(p,-1);
 int listed=a && *a && field(r,21,1+15*(*a));
 unsigned count=listed?*a:(s?1:0),shown=0,configured=0,active=0;
 for(unsigned i=0;i<count;i++){
  unsigned char *v=listed?a+1+15*i:s;
  unsigned state=le(v+10,4);
  if(!state&&!le(v,4))continue;
  if(p||shown)fputc(',',out);
  cell(v,listed?v[14]:(idx?*idx:0));
  shown++;
  configured+=state==1||state==2;
  active+=state==2;
 }
 fprintf(out,"],\"configuredScc\":%u,\"activeScc\":%u}\n",configured,active);
}
#ifndef UNIT_TEST
static void *api;
static void *sym(void *h,const char *name){
 void *s=h?dlsym(h,name):NULL;if(!s)fail("library");return s;
}
static int exchange(unsigned msg,void *input,unsigned size,Reply *r){
 int nas=msg!=0x45;
 void *lib=dlopen("libqmiservices.so.1",RTLD_NOW);
 void *cci=dlopen("libqmi_cci.so.1",RTLD_NOW);
 void *(*service)(int,int,int)=sym(lib,nas?"nas_get_service_object_internal_v01":"dms_get_service_object_internal_v01");
 int (*init)(void*,unsigned,void*,void*,void*,unsigned,void**)=sym(cci,"qmi_client_init_instance");
 int (*sendraw)(void*,unsigned,void*,unsigned,void*,unsigned,unsigned*,unsigned)=sym(cci,"qmi_client_send_raw_msg_sync");
 int (*release)(void*)=sym(cci,"qmi_client_release");
 void *obj=service(1,nas?202:57,6),*h=NULL;
 unsigned long scratch[256]={0};
 if(!obj||init(obj,0xffff,NULL,NULL,scratch,2000,&h))return 0;
 int rc=sendraw(h,msg,input,size,r->buf,sizeof r->buf,&r->n,3000);
 release(h);
 if(rc||r->n>sizeof r->buf)return 0;
 unsigned char *v=field(r,2,4);
 return v&&!le(v,2);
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

static int readbands(Bands *m){
 Reply r={0};
 if(!exchange(0x34,NULL,0,&r))return 0;
 unsigned char *p=field(&r,0x23,32);
 m->n=p?32:8;
 if(!p)p=field(&r,0x15,8);
 if(!p)return 0;
 memcpy(m->data,p,m->n);
 return 1;
}
static int has(const Bands *m,unsigned b){
 return b && b<=m->n*8 && (m->data[(b-1)/8]&(1u<<((b-1)%8)));
}
static Bands capabilities(unsigned n){
 Reply r={0}; Bands m={.n=n};
 if(!exchange(0x45,NULL,0,&r))fail("capabilities");
 unsigned char *low=field(&r,16,8),*ext=field(&r,18,2);
 if(low)memcpy(m.data,low,8);
 if(ext){
  unsigned count=le(ext,2);
  if(!field(&r,18,2+2*count))fail("capabilities");
  for(unsigned i=0;i<count;i++){
   unsigned b=le(ext+2+2*i,2);
   if(b&&b<=8*n)m.data[(b-1)/8]|=1u<<((b-1)%8);
  }
 }
 return m;
}
static int same(const Bands *a,const Bands *b){
 return a->n==b->n&&!memcmp(a->data,b->data,a->n);
}
static void printmask(const Bands *m){
 for(unsigned i=0;i<m->n;i++)fprintf(out,"%02x",m->data[i]);
}
static Bands parse(const char *s,unsigned n){
 Bands v={.n=n};
 if(strlen(s)!=n*2||strspn(s,"0123456789abcdef")!=n*2)fail("format");
 unsigned nonzero=0;
 for(unsigned i=0;i<n;i++){
  sscanf(s+i*2,"%2hhx",v.data+i);nonzero|=v.data[i];
 }
 if(!nonzero)fail("empty");
 return v;
}
#ifdef UNIT_TEST
static Bands saved;
static Bands baseline(Bands now){if(!saved.n)saved=now;return saved;}
#define PAUSE() ((void)0)
#else
// /run is volatile. Preserve the exact pre-change mask across page reloads.
static Bands baseline(Bands now){
 const char *file="/run/radio-036.initial";
 int fd=open(file,O_RDONLY|O_NOFOLLOW);
 if(fd<0){
  fd=open(file,O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW,0600);
  if(fd<0||write(fd,now.data,now.n)!=(ssize_t)now.n)fail("snapshot");
  close(fd);return now;
 }
 unsigned char bytes[33];
 ssize_t n=read(fd,bytes,sizeof bytes);close(fd);
 if(n!=(ssize_t)now.n)fail("snapshot");
 memcpy(now.data,bytes,now.n);return now;
}
#define PAUSE() usleep(350000)
#endif
static int update(const Bands *m){
 // NAS Set System Selection Preference. Duration 0 = until power cycle.
 unsigned char req[39]={0};unsigned n=m->n;
 req[0]=n==32?0x24:0x15;req[1]=n;memcpy(req+3,m->data,n);
 req[n+3]=0x17;req[n+4]=1;
 Reply reply={0};Bands check={0};
 int ok=exchange(0x33,req,n+7,&reply);
 for(int i=0;i<12;i++){
  PAUSE();
  if(readbands(&check)&&same(m,&check))return 1;
  if(!ok&&i>=2)break;
 }
 return 0;
}
static void config(int apply,const char *old,const char *next){
 Bands now={0};
 if(!readbands(&now))fail("nas_read");
 Bands caps=capabilities(now.n),base=baseline(now);
 for(unsigned i=0;i<now.n;i++)caps.data[i]|=base.data[i]|now.data[i];
 if(apply){
  Bands expected=parse(old,now.n),target=parse(next,now.n);
  if(!same(&now,&expected))fail("stale");
  for(unsigned i=0;i<now.n;i++)if(target.data[i]&~caps.data[i])fail("unsupported");
  if(!same(&now,&target)&&!update(&target))fail(update(&now)?"restored":"restore_failed");
  now=target;
 }
 fputs("{\"caps\":\"",out);printmask(&caps);
 fputs("\",\"active\":\"",out);printmask(&now);
 fputs("\",\"initial\":\"",out);printmask(&base);
 fputs("\",\"duration\":\"power_cycle\"}\n",out);
}
static int change(Item x,int v){
 return !set(x,v)&&get(x)==v;
}
static void run(char *line){
 char op[12],extra,oldmask[65],next[65];unsigned a,b,c;
 if(sscanf(line,"%11s %u %u %u %64s %64s %c",op,&a,&b,&c,oldmask,next,&extra)!=6)fail("format");
 if(!strcmp(op,"info")||!strcmp(op,"bands")){
  config(!strcmp(op,"bands"),oldmask,next);return;
 }
 if(!strcmp(op,"live")){
  Reply r={0};if(!exchange(0xac,NULL,0,&r))fail("qmi_init");cells(&r,0);return;
 }
 if(strcmp(op,"ca")&&strcmp(op,"readca"))fail("operation");
 if(a>43||b>43||c>43||(!a&&(b||c))||(a&&!b)||strlen(oldmask)!=1||strlen(next)!=1||!strchr("01",*oldmask)||!strchr("01",*next))fail("combo");
 if(a){
  Bands caps=capabilities(32);
  if(!has(&caps,a)||!has(&caps,b)||(c&&!has(&caps,c)))fail("unsupported");
 }
 Item x={a,b,c};int old=get(x);
 if(old<0){
  if(!strcmp(op,"ca"))fail("ca_unavailable");
  Reply r={0};if(!exchange(0xac,NULL,0,&r))fail("qmi_init");cells(&r,1);return;
 }
 if(!strcmp(op,"ca")){
  int want=*next-'0';
  if(*oldmask-'0'!=old)fail("stale");
  if(old!=want&&!change(x,want))fail(change(x,old)?"restored":"restore_failed");
  old=want;
 }
 fprintf(out,"{\"enabled\":%d,\"control\":true}\n",old);
}
#ifndef UNIT_TEST
int main(void){
 out=fdopen(dup(1),"w");if(!out||!freopen("/dev/null","w",stdout))return 1;
 signal(SIGPIPE,SIG_IGN);umask(077);
 char input[242]={0},key[34]={0};FILE *f=fopen("/etc/radio.key","r");
 if(!f||!fgets(key,sizeof key,f)||!fgets(input,sizeof input,stdin))fail("auth");
 size_t n=strlen(key);
 if((n!=8 && n!=32)||strlen(input)<n+2||input[n]!=' '||memcmp(input,key,n))fail("auth");
 fclose(f);
 int lock=open("/run/radio.lock",O_CREAT|O_RDWR|O_NOFOLLOW,0600);
 if(lock<0||flock(lock,LOCK_EX|LOCK_NB))fail("busy");
 api=dlopen("/opt/nvtl/lib/libmodem2_api.so",RTLD_NOW);
 run(input+n+1);return 0;
}
#endif
