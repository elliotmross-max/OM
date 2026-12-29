#include <math.h>
#include <time.h>
/* loads a built module the way Move does: every preset row, then state round trips */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>
#include <stdint.h>
typedef struct {uint32_t v;int sr,fpb;uint8_t*mm;int ao,ai;void*log,*mi,*me;int(*clock)(void);void*a,*b,*c;float(*bpm)(void);} Host;
static int clk(void){return 2;} static float bpm(void){return 120;}
typedef struct {uint32_t version;void*(*make)(const char*,const char*);void(*release)(void*);void*f[5];} API;
static char big[65536],st[65536],st2[65536];

static void(*render)(void*,int16_t*,int);static void(*midi)(void*,const uint8_t*,int,int);
static void(*set)(void*,const char*,const char*);static int(*get)(void*,const char*,char*,int);static void*s;static int fx;
static uint32_t q=1;static double phase;static long t;
static double now(void){struct timespec a;clock_gettime(CLOCK_MONOTONIC,&a);return a.tv_sec+a.tv_nsec*1e-9;}
/* run blocks; effects get a plucked-tone-plus-noise loop.  returns peak and mean square at the module's output */
static void run(int blocks,float*peak,double*ms,int feed){
 int16_t buf[256];double sum=0;int pk=0;
 for(int b=0;b<blocks;b++){
  for(int i=0;i<128;i++,t++){
   float v=0;
   if(fx&&feed){double k=t%11025;double f=(t/11025)%4==0?110:(t/11025)%4==1?220:(t/11025)%4==2?164.8:329.6;
    q=q*1664525u+1013904223u;v=.34f*(float)(sin(6.283185307*f*k/44100)+.4*sin(6.283185307*2*f*k/44100))*exp(-k/5000.0)+(int32_t)q/2147483648.f*.05f*(float)exp(-k/900.0);}
   buf[2*i]=buf[2*i+1]=(int16_t)(v*32767);
  }
  render(s,buf,128);
  for(int i=0;i<256;i++){if(abs(buf[i])>pk)pk=abs(buf[i]);sum+=(double)buf[i]*buf[i];}
 }
 if(peak)*peak=pk/32767.f;
 if(ms)*ms=sum/(blocks*256.0)/(32767.0*32767.0);
}
static void note(int st,int n,int v){uint8_t m[3]={st,n,v};midi(s,m,3,0);}
int main(int c,char**v){
 static Host h={2,44100,128,0,0,0,0,0,0,clk,0,0,0,bpm};
 fx=atoi(v[2]);char p[600];snprintf(p,sizeof p,"%s/dsp.so",v[1]);
 void*l=dlopen(p,RTLD_NOW);if(!l){puts(dlerror());return 1;}
 API*(*init)(const void*)=dlsym(l,fx?"move_audio_fx_init_v2":"move_plugin_init_v2");API*a=init(&h);
 render=fx?a->f[0]:a->f[4];midi=fx?a->f[3]:a->f[0];set=a->f[1];get=a->f[2];
 setvbuf(stdout,0,_IONBF,0);
 int first=atoi(v[3]),last=atoi(v[4]),per=atoi(v[5]);
 s=a->make(v[1],"{}");get(s,"preset_count",big,sizeof big);int n=atoi(big);if(last>n)last=n;
 char prev[64]="";if(first>0){for(int w=0;w<3000;w++){run(1,0,0,0);usleep(1000);if(w>30&&get(s,"state",st,sizeof st)>0){sscanf(st,"{\"id\":\"%63[^\"]",prev);if(prev[0])break;}}}
 for(int r=first;r<last;r++){
  char num[16],name[128];snprintf(num,16,"%d",r);set(s,"preset",num);
  for(int w=0;w<3000;w++){run(1,0,0,0);usleep(1000);if(w>30&&get(s,"state",st,sizeof st)>0&&get(s,"preset_note",big,sizeof big)>=0){char now_[64]="";sscanf(st,"{\"id\":\"%63[^\"]",now_);if(strcmp(now_,prev)||r==0){break;}}}
  usleep(1500000);get(s,"preset_name",name,sizeof name);
  char id[64]="";get(s,"state",st,sizeof st);sscanf(st,"{\"id\":\"%63[^\"]",id);strcpy(prev,id);
  /* number of factory presets */
  int hl=get(s,"chain_params",big,sizeof big),count=0;char*e=strstr(big,"\"key\":\"program\"");
  if(e){e=strstr(e,"\"options\":[");char*end=e?strstr(e,"\"]}"):0;if(end){count=1;for(char*x=e;x<end;x++)if(!strncmp(x,"\",\"",3))count++;}}
  int use=count<1?1:count<per?count:per;
  if(getenv("SEQ")){
   for(int j=0;j<(count<6?(count<1?1:count):6);j++){int k=count<6?j:j*count/6;
    char num2[16];if(count){snprintf(num2,16,"%d",k);set(s,"program",num2);}
    note(0xb0,123,0);run(400,0,0,0);float idle=0;run(200,&idle,0,0);
    int on=getenv("DRUM")?36:60;note(0x90,on,100);
    float env[1400],top=0;for(int b=0;b<1400;b++){double ms;run(1,0,&ms,0);env[b]=sqrt(ms);if(env[b]>top)top=env[b];}
    note(0x80,on,0);
    {float w[1400];double acc=0;for(int b=0;b<1400;b++){acc+=env[b];if(b>=20)acc-=env[b-20];w[b]=acc/20;}top=0;for(int b=0;b<1400;b++){env[b]=w[b];if(w[b]>top)top=w[b];}}
    int hits=0,quiet=1;for(int b=200;b<1400;b++){if(env[b]>top*.2f&&env[b]>env[b-24]*2.5f+top*.08f&&quiet){hits++;quiet=0;}if(env[b]<env[b-4]*1.05f)quiet=1;}
    if(hits>2||idle>.01f)printf("Q %s|%s|%d|%d|%.3f\n",id,name,k,hits,idle);
   }
   printf("S %s\n",id);continue;
  }
  if(getenv("STRESS")){
   printf("B %s\n",id);   /* begin: a crash shows as a B with no S */
   static char pj[131072];get(s,"chain_params",pj,sizeof pj);
   uint32_t rq=12345+r;double worst=0,stuck=0;
   for(int trial=0;trial<4;trial++){
    for(char*o=strstr(pj,"{\"key\":\"p");o;o=strstr(o+5,"{\"key\":\"p")){
     if(o[9]<'0'||o[9]>'9')continue;
     char key[12];snprintf(key,12,"p%d",atoi(o+9));char*end=strstr(o+5,"{\"key\":");char*op=strstr(o,"\"options\":[");
     rq=rq*1664525u+1013904223u;float u=(rq>>8)/16777216.f;char val[16];
     if(op&&(!end||op<end)){char*z=strstr(op,"\"]}");int cnt=1;for(char*x=op;x<z;x++)if(!strncmp(x,"\",\"",3))cnt++;snprintf(val,16,"%d",trial==0?cnt-1:(int)(u*cnt));}
     else snprintf(val,16,"%.3f",trial==0?1.f:u);
     set(s,key,val);
    }
    for(int part=0;part<8;part++){
     float pk;double ms;double t0=now();
     if(!fx&&part==0){int ch[6]={48,55,60,64,67,72};for(int i=0;i<6;i++)note(0x90,ch[i],127);}
     if(!fx&&part==3){note(0xb0,123,0);}
     run(172,&pk,&ms,part<3);
     double cost=(now()-t0)/(172*128/44100.0);if(cost>worst)worst=cost;
     if(part==7&&sqrt(ms)>stuck)stuck=sqrt(ms);
    }
   }
   printf("S %s|%s|%.2f|%.4f\n",id,name,worst,stuck);continue;
  }
  if(getenv("SWEEP")){   /* each knob alone at 0 and at 1, a full chord: how hot does it get? */
   set(s,"level","0.25");static char pj[131072];get(s,"chain_params",pj,sizeof pj);
   static char base[65536];run(120,0,0,0);get(s,"state",base,sizeof base);
   float top=0,dflt=0;char who[48]="";int chord[6]={48,55,60,64,67,72};if(getenv("DRUM")){int d_[6]={36,38,42,45,46,49};memcpy(chord,d_,sizeof d_);}
   for(char*o=strstr(pj,"{\"key\":\"p");;o=strstr(o+5,"{\"key\":\"p")){
    int idx=-1;char key[12]="",nm[40]="default";
    if(o){if(o[9]<'0'||o[9]>'9')continue;idx=atoi(o+9);snprintf(key,12,"p%d",idx);char*n_=strstr(o,"\"name\":\"");if(n_)sscanf(n_+8,"%39[^\"]",nm);}
    static int first_;
    for(int pass=0;pass<(dflt==0?1:2);pass++){
     if(dflt!=0){if(!o)break;char old[32]="",pat[20];snprintf(pat,20,"\"%s\":",key);char*at=strstr(base,pat);if(strstr(o,"\"options\":[")&&strstr(o,"\"options\":[")<strstr(o+5,"{\"key\":"))break;set(s,key,pass?"1":"0");if(at)sscanf(at+strlen(pat),"%31[^,}]",old);
       float pk=0;double ms;run(20,0,0,fx);if(!fx)for(int i=0;i<6;i++)note(0x90,chord[i],127);run(fx?260:130,&pk,&ms,fx);if(!fx){note(0xb0,123,0);note(0xb0,120,0);}run(fx?20:60,0,0,0);
       if(pk*4>top){top=pk*4;snprintf(who,48,"%s=%d",nm,pass);} if(old[0])set(s,key,old);}
     else{float pk=0;double ms;if(!fx)for(int i=0;i<6;i++)note(0x90,chord[i],127);run(fx?260:130,&pk,&ms,fx);if(!fx){note(0xb0,123,0);note(0xb0,120,0);}run(fx?20:60,0,0,0);dflt=pk*4+1e-6f;top=dflt;strcpy(who,"default");}
    }
    if(!o)break;
   }
   printf("W %s|%s|%.3f|%.3f|%s\n",id,name,dflt,top,who);continue;
  }
  set(s,"level","0.25");   /* a quarter gain: the limiter stays out of the measurement */
  for(int k=0;k<use;k++){
   int prog=count<1?0:(int)((long)k*count/use);
   if(count){snprintf(num,16,"%d",prog);set(s,"program",num);}
   run(120,0,0,0);
   float p1=0,p2=0,idle=0;double m1=0,m2=0,t0=now();
   if(fx){run(690,&p1,&m1,1);run(350,&p2,&m2,0);}
   else{
    int one=getenv("DRUM")?36:60;note(0x90,one,100);run(345,&p1,&m1,0);note(0x80,one,0);run(200,0,0,0);
    int chord[6]={48,55,60,64,67,72};if(getenv("DRUM")){int d[6]={36,38,42,45,47,49};memcpy(chord,d,sizeof d);}for(int i=0;i<6;i++)note(0x90,chord[i],127);run(345,&p2,&m2,0);for(int i=0;i<6;i++)note(0x80,chord[i],0);
    note(0xb0,123,0);run(100,0,0,0);
   }
   double cost=(now()-t0)/((fx?1040:990)*128/44100.0);
   printf("R %s|%s|%d|%d|%.5f|%.6f|%.5f|%.6f|%.2f\n",id,name,prog,count,p1*4,sqrt(m1)*4,p2*4,sqrt(m2)*4,cost);
  }
 }
 _exit(0);
}
