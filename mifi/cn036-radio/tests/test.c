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
 expect("info 0 0 0 0 0","\"active\":\"5\"");
 expect("bands 0 0 0 5 0","invalid_or_stale");
 expect("bands 0 0 0 5 2","invalid_or_stale");
 expect("bands 0 0 0 3 1","invalid_or_stale");
 fault=1;expect("bands 0 0 0 5 80","restored");assert(enabled==5);
 expect("bands 0 0 0 5 80","\"active\":\"80\"");
 expect("bands 0 0 0 80 10000000005","\"active\":\"10000000005\"");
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
 Reply r={.n=sizeof data};memcpy(r.buf,data,sizeof data);out=stdout;cells(&r);
 r.n--;assert(!field(&r,21,1));
}
