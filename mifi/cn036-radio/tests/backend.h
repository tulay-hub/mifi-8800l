static Mask enabled=5;
static int global_ca,pair_ca,triple_ca,fault;
static Mask capabilities(void){return 5|BIT(8)|BIT(41)|BIT(64);}
static void query(int nas,Reply *r){(void)nas;(void)r;}
static int get(Item x){
 if(!x.a)return global_ca;
 if(x.c)return triple_ca;
 if(x.b)return pair_ca;
 return !!(enabled&BIT(x.a));
}
static int set(Item x,int v){
 if(!x.a)global_ca=v;
 else if(x.c)triple_ca=v;
 else if(x.b)pair_ca=v;
 else {
  if(v)enabled|=BIT(x.a);else enabled&=~BIT(x.a);
  if(!enabled)abort();
  if(x.a==3&&fault){fault--;return 1;}
 }
 return 0;
}
