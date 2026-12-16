// Read-only NAS client for the SDX20 home panel. No SIM identifiers.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/file.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
typedef unsigned char U;
static unsigned u16(const U *b){return b[0]+256u*b[1];}
static int (*sendraw)(void*,unsigned,void*,unsigned,void*,unsigned,unsigned*,unsigned);
static U buf[4096];
static U *read_field(void *h,unsigned msg,unsigned tag,unsigned min){
 unsigned n=0;
 if(sendraw(h,msg,NULL,0,buf,sizeof buf,&n,1800)||n>sizeof buf)return NULL;
 U *found=NULL;int ok=0;
 for(unsigned i=0;i+3<=n;){
  unsigned len=u16(buf+i+1);if(len>n-i-3)return NULL;
  U *v=buf+i+3;
  if(buf[i]==2&&len>=4&&u16(v)==0)ok=1;
  if(buf[i]==tag&&len>=min)found=v;
  i+=3+len;
 }
 return ok?found:NULL;
}
static int band(unsigned code){
 static const int bands[]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,17,33,34,35,36,37,38,39,40,18,19,20,21,24,25,41,42,43,23,26,32,0,0,0,28,29,30,66,0,46,27,31,47,48,71};
 return code>=120 && code-120<sizeof bands/sizeof *bands?bands[code-120]:0;
}
static int sample(void *h,char *line){
 U *p=read_field(h,0x24,0x12,4);
 unsigned mcc=p?u16(p):0,mnc=p?u16(p+2):0;
 p=read_field(h,0x31,1,6);
 int b=p&&p[0]&&p[1]==8?band(u16(p+2)):0;
 p=read_field(h,0x4f,0x14,6);
 if(!p)return 0;
 int power=(int16_t)u16(p+2),snr=(int16_t)u16(p+4);
 if(power>=0||power< -160)return 0;
 snprintf(line,128,"%lu %u %u %d %d %d\n",(unsigned long)time(NULL),mcc,mnc,b,power,snr);
 return 1;
}
int main(int argc,char **argv){
 int loop=argc==2&&!strcmp(argv[1],"--watch");
 if(loop){
  int lock=open("/dev/shm/home-lte.lock",O_CREAT|O_RDWR|O_NOFOLLOW,0600);
  if(lock<0||flock(lock,LOCK_EX|LOCK_NB))return 1;
 }
 void *lib=dlopen("libqmiservices.so.1",RTLD_NOW),*cci=dlopen("libqmi_cci.so.1",RTLD_NOW);
 if(!lib||!cci)return 2;
 void *(*service)(int,int,int)=dlsym(lib,"nas_get_service_object_internal_v01");
 int (*init)(void*,unsigned,void*,void*,void*,unsigned,void**)=dlsym(cci,"qmi_client_init_instance");
 int (*release)(void*)=dlsym(cci,"qmi_client_release");
 sendraw=dlsym(cci,"qmi_client_send_raw_msg_sync");
 if(!service||!init||!release||!sendraw)return 3;
 unsigned long params[256]={0};void *obj=service(1,202,6),*h=NULL;
 if(!obj)return 4;
 do{
  char line[128]={0};
  if(!h && init(obj,0xffff,NULL,NULL,params,1800,&h))h=NULL;
  if(!h||!sample(h,line)){
   if(h){release(h);h=NULL;}
   if(!loop)return 5;
  }
  if(!loop){fputs(line,stdout);release(h);return 0;}
  const char *tmp="/dev/shm/home-lte.new";
  int fd=open(tmp,O_NOFOLLOW|O_WRONLY|O_CREAT|O_TRUNC,0600);
  if(fd>=0){
   int ok=write(fd,line,strlen(line))==(ssize_t)strlen(line);
   close(fd);if(ok)rename(tmp,"/dev/shm/home-lte.txt");
  }
  sleep(5);
 }while(loop);
 return 0;
}
