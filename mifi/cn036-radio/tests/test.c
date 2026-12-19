#include <setjmp.h>
static jmp_buf trap;
#include <stdlib.h>
#define UNIT_TEST
#define exit(n) longjmp(trap,n)
#include "../radio.c"
#include <assert.h>
static void expect(char *cmd,const char *result){
 char buf[512]={0};out=fmemopen(buf,sizeof buf,"w");
 if(setjmp(trap)==0)run(cmd);
 fclose(out);if(!strstr(buf,result)){fprintf(stderr,"%s -> %s\n",cmd,buf);abort();}
}
int main(void){
 unsigned channels[]={1506,1650,1949,1950,2399,2400,2452,2649,2650};
 unsigned expected[]={3,3,3,4,6,5,5,5,6};
 for(unsigned i=0;i<sizeof channels/sizeof *channels;i++){
  unsigned char p[14]={0};p[8]=i<4?123:125;
  p[2]=channels[i]&255;p[3]=channels[i]>>8;
  char buf[256]={0};out=fmemopen(buf,sizeof buf,"w");
  cell(p,i==0?-1:1);fclose(out);
  char check[32];snprintf(check,sizeof check,"\"band\":%u,",expected[i]);
  assert(strstr(buf,check));
 }
 #define ORIG "0500000000000000020000000000000000000000000000000000000000000000"
 #define B3 "0400000000000000000000000000000000000000000000000000000000000000"
 #define WRITE "bands 0 0 0 "
 expect("info 0 0 0 0 0",ORIG);
 expect(WRITE ORIG " 0000000000000000000000000000000000000000000000000000000000000000","empty");
 expect(WRITE ORIG " 0200000000000000000000000000000000000000000000000000000000000000","unsupported");
 expect(WRITE B3 " " ORIG,"stale");
 fault=1;expect(WRITE ORIG " " B3,"restored");
 expect(WRITE ORIG " " B3,B3);assert(sim[0]==4&&!sim[8]);
 expect("info 0 0 0 0 0",ORIG);
 expect(WRITE B3 " " ORIG,ORIG);assert(sim[0]==5&&sim[8]==2);
 unavailable=1;expect("readca 0 0 0 0 0","\"enabled\":null");
 expect("ca 0 0 0 0 1","ca_unavailable");unavailable=0;
 expect("ca 0 0 0 0 1","\"enabled\":1");
 expect("ca 0 0 0 0 1","stale");
 expect("ca 1 3 0 0 1","\"enabled\":1");
 expect("ca 1 3 8 0 1","\"enabled\":1");
 expect("ca 0 0 0 1 0","\"enabled\":0");
 assert(!global_ca&&pair_ca&&triple_ca);
 expect("ca 1 2 0 0 1","unsupported");
 expect("ca 1 99 0 0 1","combo");
 expect("ca 1 3 0 0 1 x","format");
 unsigned char data[]={19,10,0,1,0,2,0,5,0,0,0,122,0,
 21,31,0,2,3,0,4,0,3,0,0,0,120,0,2,0,0,0,1,
 5,0,6,0,0,0,0,0,149,0,1,0,0,0,2};
 Reply r={.n=sizeof data};memcpy(r.buf,data,sizeof data);out=stdout;cells(&r,0);
 Reply blank={.buf={18,14,0},.n=17};
 char message[256]={0};out=fmemopen(message,sizeof message,"w");
 cells(&blank,1);fclose(out);
 assert(strstr(message,"\"cells\":[]")&&strstr(message,"\"activeScc\":0"));
 r.n--;assert(!field(&r,21,1));
}
