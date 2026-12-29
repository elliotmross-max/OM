/* OM Sampler: plays recorded instruments (CC0, VSCO 2 Community Edition) from .omsb files beside this library. */
#define _GNU_SOURCE
#include "../abi.h"
#include <stdlib.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#define SR 44100.0f
#define VOICES 16
enum {BASS,PIANO,HARP,MARIMBA,GLOCK,NPROG};
enum {PTONE,PATTACK,PDECAY,PRELEASE,PWARMTH,PDYN,NPARAM};
static const char*pname[]={"Tone","Attack","Decay","Release","Warmth","Dynamics"};
static const struct {const char*name,*file;float release,gain,warm_hz;} prog[]={
 {"Upright Bass","bass",.16f,.5f,120},{"Grand Piano","piano",.30f,.4f,220},{"Concert Harp","harp",.9f,.4f,220},
 {"Marimba","marimba",0,.45f,250},{"Glockenspiel","glock",0,.34f,600}};
typedef struct {float root;int32_t layer,rr,ch,frames,off;} Zone;
typedef struct {void*map;size_t size;int n;const Zone*z;const int16_t*pcm;} Bank;
typedef struct {int note,held,sus;const Zone*z;double pos,step;float gain,env,attack,decay,damp,lp[2],low[2];} Voice;
typedef struct {AEffect e;int cur,sustain;float p[NPARAM],wheel;unsigned turn;Bank bank[NPROG];Voice v[VOICES];} Synth;
static void load(Bank*b,const char*dir,const char*name){
 char path[1200];snprintf(path,sizeof path,"%s/%s.omsb",dir,name);
 int fd=open(path,O_RDONLY|O_CLOEXEC);if(fd<0)return;
 struct stat st;
 if(!fstat(fd,&st)&&st.st_size>8){
  void*m=mmap(NULL,st.st_size,PROT_READ,MAP_PRIVATE|MAP_POPULATE,fd,0);
  if(m!=MAP_FAILED){
   int32_t n;memcpy(&n,(char*)m+4,4);
   if(!memcmp(m,"OMSB",4)&&n>0&&n<1000&&8+(size_t)n*sizeof(Zone)<(size_t)st.st_size){
    b->map=m;b->size=st.st_size;b->n=n;b->z=(const Zone*)((char*)m+8);b->pcm=(const int16_t*)((char*)m+8+n*sizeof(Zone));
   }else munmap(m,st.st_size);
  }
 }
 close(fd);
}
static void note_on(Synth*s,int note,int vel){
 Bank*b=&s->bank[s->cur];if(!b->n)return;
 float velf=vel/127.0f;int hard=vel>=84;
 /* nearest recorded note, at the wanted strength if there is one; alternate takes */
 float best=1e9f;const Zone*z=NULL;unsigned turn=s->turn++;
 for(int i=0;i<b->n;i++){
  float d=fabsf(b->z[i].root-note)+(b->z[i].layer!=hard?2.6f:0)+(b->z[i].rr!=(int)(turn&1)?.05f:0);
  if(d<best){best=d;z=&b->z[i];}
 }
 Voice*v=NULL;
 for(int i=0;i<VOICES;i++)if(s->v[i].note==note&&s->v[i].held){s->v[i].held=0;s->v[i].damp=powf(.001f,1/(.05f*SR));}
 for(int i=0;i<VOICES;i++)if(s->v[i].note<0){v=&s->v[i];break;}
 if(!v){v=&s->v[0];for(int i=1;i<VOICES;i++)if(s->v[i].env*s->v[i].gain<v->env*v->gain)v=&s->v[i];}
 memset(v,0,sizeof *v);v->note=note;v->held=1;v->z=z;
 v->step=pow(2,(note-z->root)/12.0);
 float sens=s->p[PDYN]*1.6f;
 v->gain=prog[s->cur].gain*powf(.12f+.88f*velf,sens)*(hard?1.0f:1.12f);
 float at=.0005f+s->p[PATTACK]*s->p[PATTACK]*.6f;
 v->attack=1-expf(-1/(at*SR/3));
 v->decay=s->p[PDECAY]>=.999f?1:powf(.001f,1/((.12f+s->p[PDECAY]*s->p[PDECAY]*9)*SR));
 v->damp=1;
}
static void release(Synth*s,Voice*v){
 float r=prog[s->cur].release;
 if(r>0)v->damp=powf(.001f,1/(r*powf(12,s->p[PRELEASE]-.5f)*SR));
}
static void note_off(Synth*s,int note){
 for(int i=0;i<VOICES;i++)if(s->v[i].note==note&&s->v[i].held){
  s->v[i].held=0;if(s->sustain)s->v[i].sus=1;else release(s,&s->v[i]);
 }
}
static void midi(Synth*s,const unsigned char*m){
 int st=m[0]&0xf0;
 if(st==0x90&&m[2])note_on(s,m[1]&127,m[2]);
 else if(st==0x80||st==0x90)note_off(s,m[1]&127);
 else if(st==0xe0)s->wheel=((m[1]|m[2]<<7)-8192)/8192.0f*2;
 else if(st==0xb0&&m[1]==64){
  s->sustain=m[2]>=64;
  if(!s->sustain)for(int i=0;i<VOICES;i++)if(s->v[i].note>=0&&s->v[i].sus){s->v[i].sus=0;release(s,&s->v[i]);}
 }else if(st==0xb0&&(m[1]==120||m[1]==123))for(int i=0;i<VOICES;i++){if(s->v[i].note>=0){s->v[i].held=s->v[i].sus=0;s->v[i].damp=powf(.001f,1/(.03f*SR));}}
}
static void process(AEffect*e,float**in,float**out,int32_t n){
 Synth*s=e->object;Bank*b=&s->bank[s->cur];
 float*L=out[0],*R=out[1];memset(L,0,n*4);memset(R,0,n*4);
 /* Tone darkens below centre; above it the recording is left open. Warmth adds low end above centre. */
 float tone=s->p[PTONE]>=.75f?1:1-expf(-6.2832f*400*powf(40,s->p[PTONE]/.75f)/SR);
 float wk=1-expf(-6.2832f*prog[s->cur].warm_hz/SR),warm=(s->p[PWARMTH]-.5f)*2.0f;
 float bend=powf(2,s->wheel/12);
 for(int i=0;i<VOICES;i++){
  Voice*v=&s->v[i];if(v->note<0)continue;
  const Zone*z=v->z;const int16_t*p=b->pcm+z->off;int ch=z->ch,last=z->frames-3;
  for(int k=0;k<n;k++){
   int at=(int)v->pos;
   if(at>=last||(v->env<2e-5f&&(v->damp<1||v->decay<1)&&v->pos>2000)){v->note=-1;break;}
   float t=(float)(v->pos-at),o[2];
   for(int c=0;c<2;c++){
    int cc=ch==2?c:0;
    float y1=p[at*ch+cc],y2=p[(at+1)*ch+cc],y3=p[(at+2)*ch+cc],y0=at?p[(at-1)*ch+cc]:y1;
    float x=(((.5f*(y3-y0)+1.5f*(y1-y2))*t+(y0-2.5f*y1+2*y2-.5f*y3))*t+.5f*(y2-y0))*t+y1;
    v->lp[c]+=tone*(x/32768-v->lp[c]);v->low[c]+=wk*(v->lp[c]-v->low[c]);
    o[c]=v->lp[c]+warm*v->low[c];
   }
   v->env+=(1-v->env)*v->attack;
   float g=v->gain*v->env;
   L[k]+=o[0]*g;R[k]+=o[1]*g;
   v->gain*=v->damp;
   if(v->decay<1&&v->pos>2000)v->gain*=v->decay;
   v->pos+=v->step*bend;
  }
  if(v->gain<2e-5f)v->note=-1;
 }
 /* no clipping here: the module host sets each sound's level and limits peaks */
}
static void setp(AEffect*e,int32_t i,float v){Synth*s=e->object;if(i>=0&&i<NPARAM)s->p[i]=v;}
static float getp(AEffect*e,int32_t i){Synth*s=e->object;return i>=0&&i<NPARAM?s->p[i]:0;}
static void program(Synth*s,int p){
 s->cur=p;
 static const float start[NPARAM]={1,0,1,.5f,.5f,.5f};
 memcpy(s->p,start,sizeof start);
 for(int i=0;i<VOICES;i++)s->v[i].note=-1;
}
static intptr_t dispatcher(AEffect*e,int32_t op,int32_t idx,intptr_t v,void*ptr,float opt){
 Synth*s=e->object;
 switch(op){
  case 1:for(int i=0;i<NPROG;i++)if(s->bank[i].map)munmap(s->bank[i].map,s->bank[i].size);free(s);return 1;
  case 2:if(v>=0&&v<NPROG)program(s,(int)v);return 1;
  case 8:if(idx>=0&&idx<NPARAM)strcpy(ptr,pname[idx]);return 1;
  case 29:if(idx>=0&&idx<NPROG){strcpy(ptr,prog[idx].name);return 1;}return 0;
  case 25:{VstEvents*ev=ptr;for(int i=0;i<ev->numEvents;i++){VstMidiEvent*m=(VstMidiEvent*)ev->events[i];if(m->type==1)midi(s,m->midiData);}return 1;}
  default:return 0;
 }
}
__attribute__((visibility("default"))) AEffect*VSTPluginMain(audioMasterCallback cb){
 Synth*s=calloc(1,sizeof *s);if(!s)return NULL;
 Dl_info info;char dir[1100]=".";
 if(dladdr((void*)VSTPluginMain,&info)&&info.dli_fname){snprintf(dir,sizeof dir,"%s",info.dli_fname);char*slash=strrchr(dir,'/');if(slash)*slash=0;else strcpy(dir,".");}
 for(int i=0;i<NPROG;i++)load(&s->bank[i],dir,prog[i].file);
 AEffect*x=&s->e;
 x->magic=0x56737450;x->dispatcher=dispatcher;x->processReplacing=process;x->setParameter=setp;x->getParameter=getp;
 x->numPrograms=NPROG;x->numParams=NPARAM;x->numInputs=0;x->numOutputs=2;x->object=s;
 program(s,0);return x;
}
