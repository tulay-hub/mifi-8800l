static int global_ca,pair_ca,triple_ca,fault,unavailable;
static unsigned char sim[32]={[0]=5,[8]=2};
static int exchange(unsigned msg,void *input,unsigned size,Reply *r){
 unsigned char *p=r->buf;
 if(msg==0x34){p[0]=0x23;p[1]=32;memcpy(p+3,sim,32);r->n=35;}
 else if(msg==0x45){p[0]=16;p[1]=8;p[3]=0x85;p[8]=1;p[11]=18;p[12]=4;p[14]=1;p[16]=66;r->n=18;}
 else if(msg==0x33){
  unsigned char *req=input;
  if(size!=39||req[0]!=0x24||req[1]!=32||req[35]!=0x17||req[36]!=1||req[38]!=0)abort();
  if(fault){fault=0;return 0;}
  memcpy(sim,req+3,32);
 }else if(msg!=0xac)abort();
 return 1;
}
static int get(Item x){
 if(unavailable)return -1;
 if(!x.a)return global_ca;
 return x.c?triple_ca:pair_ca;
}
static int set(Item x,int v){
 if(!x.a)global_ca=v;
 else if(x.c)triple_ca=v;
 else pair_ca=v;
 return 0;
}
