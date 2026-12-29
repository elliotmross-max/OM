/* OM Acoustic: struck and plucked instruments as sets of tuned, individually damped partials
 * (modal synthesis), a resonant body and the noise of the finger, pick, hammer or mallet. */
#include "../abi.h"
#include <stdlib.h>
#define SR 44100.0f
#define VOICES 10
#define PART 64
#define TAU 6.2831853f
#define BODY 8
enum {UPRIGHT,GRAND,NYLON,STEEL,HARP,KOTO,MARIMBA,VIBES,GLOCK,KALIMBA,NPROG};
enum {PTONE,PDECAY,PPLUCK,PBODY,PNOISE,PRELEASE,NPARAM};
static const char*pname[]={"Tone","Ring","Position","Body","Attack","Release"};
typedef struct {float f,gain,q;} Mode;
typedef struct {
 const char*name;
 float t60,ref,track,loss;   /* ring time (s) at ref Hz, how it shortens up the keys, high-partial damping */
 float inharm,pluck,slope,bright; /* stiffness, excitation point, spectral slope, cutoff Hz at full velocity */
 float beat,attack,release;  /* detune of the second string (cents), rise (ms), damper time (s) */
 float nfreq,nq,ndecay,nlevel; /* attack noise */
 float dry,gain,bend;        /* string level next to the body, output trim, pitch rise when hit hard (cents) */
 float ratio[5],amp[5],tmul[5]; /* bars and tines: their own modes (ratio[1]==0 means string) */
 Mode body[BODY];
} Patch;
static const Patch patch[NPROG]={
 {"Upright Bass",4.2f,55,.45f,900, 4e-5f,.19f,1.15f,1500, 2.2f,5,.11f, 750,1.1f,.022f,.50f, .75f,1.0f,14, {0},{0},{0},
  {{62,1.3f,9},{98,1.5f,14},{118,1.0f,12},{176,.8f,16},{232,.55f,14},{330,.35f,10},{470,.3f,8},{1150,.14f,5}}},
 {"Grand Piano",11,110,.55f,2600, 2.2e-4f,.125f,.9f,3800, 1.4f,2,.16f, 2200,.7f,.010f,.25f, 1,.85f,2, {0},{0},{0},
  {{92,.5f,8},{145,.4f,9},{215,.35f,10},{330,.25f,9},{520,.2f,8},{890,.12f,6},{1700,.08f,4},{3100,.05f,3}}},
 {"Nylon Guitar",3.6f,165,.5f,1500, 1.5e-5f,.17f,1.25f,3000, .9f,3,.14f, 2300,1.2f,.008f,.35f, .8f,1.05f,6, {0},{0},{0},
  {{100,1.0f,12},{205,.9f,16},{228,.5f,14},{380,.4f,12},{430,.35f,14},{700,.2f,8},{1200,.12f,5},{2400,.07f,4}}},
 {"Steel Guitar",5.5f,165,.45f,4200, 6e-5f,.11f,1.0f,6500, 1.6f,1.5f,.14f, 3800,1.0f,.006f,.40f, .9f,.8f,5, {0},{0},{0},
  {{105,.8f,12},{210,.7f,16},{300,.4f,12},{450,.35f,12},{760,.2f,8},{1500,.14f,5},{2800,.1f,4},{4600,.06f,3}}},
 {"Concert Harp",5.5f,220,.6f,2200, 2e-5f,.42f,1.3f,3200, .7f,4,.5f, 900,.8f,.012f,.22f, 1,1.1f,3, {0},{0},{0},
  {{130,.5f,8},{260,.45f,9},{420,.3f,8},{610,.25f,7},{900,.18f,6},{1400,.12f,5},{2300,.07f,4},{3600,.04f,3}}},
 {"Koto",3.2f,220,.45f,3200, 1.1e-4f,.075f,.85f,6000, 1.1f,1.2f,.12f, 2900,1.6f,.012f,.55f, .8f,.8f,24, {0},{0},{0},
  {{150,.6f,10},{290,.7f,13},{480,.5f,12},{720,.4f,10},{1100,.35f,9},{1900,.2f,7},{3000,.12f,5},{5200,.08f,4}}},
 {"Marimba",1.6f,220,.6f,5000, 0,0,0,7000, 0,1.5f,.35f, 1400,1.0f,.008f,.30f, .85f,1.3f,0,
  {1,3.99f,10.65f,17.2f},{1,.28f,.07f,.02f},{1,.22f,.08f,.04f},
  {{131,.25f,14},{196,.2f,14},{262,.22f,16},{349,.18f,16},{523,.14f,14},{784,.1f,12},{1046,.07f,10},{0,0,1}}},
 {"Vibraphone",9,220,.4f,9000, 0,0,0,8000, .6f,2,.22f, 3000,1.0f,.006f,.18f, 1,.9f,0,
  {1,4.0f,10.1f,17.8f},{1,.32f,.09f,.02f},{1,.3f,.1f,.05f}, {{0,0,1}}},
 {"Glockenspiel",4.5f,1000,.5f,14000, 0,0,0,14000, .5f,.6f,.6f, 6500,1.2f,.004f,.30f, 1,.7f,0,
  {1,2.756f,5.404f,8.933f},{1,.42f,.2f,.07f},{1,.45f,.22f,.1f}, {{0,0,1}}},
 {"Kalimba",2.4f,330,.5f,6000, 0,0,0,8000, .8f,1,.3f, 1800,1.4f,.006f,.45f, .85f,1.0f,0,
  {1,5.93f,6.27f,16.7f},{1,.12f,.2f,.03f},{1,.12f,.2f,.05f},
  {{210,.45f,10},{470,.3f,9},{880,.2f,8},{0,0,1},{0,0,1},{0,0,1},{0,0,1},{0,0,1}}},
};
typedef struct {float b0,a1,a2,x1,x2,y1,y2,l,r;} Biq;
typedef struct {
 int note,held,sus,n; unsigned age;
 float re[PART],im[PART],cr[PART],ci[PART],r[PART],pan[PART];
 float env,rise,energy,damp,bend,bendk;
 float nz,ndec,nlp,nbp,namp;
} Voice;
typedef struct {
 AEffect e; int prog; float p[NPARAM]; unsigned clock,seed; int sustain; float wheel,lfo;
 Voice v[VOICES]; Biq body[BODY];
} Synth;
static float rnd(Synth*s){s->seed=s->seed*1664525u+1013904223u;return (int32_t)s->seed/2147483648.0f;}
static void make_body(Synth*s){
 const Patch*q=&patch[s->prog];
 for(int i=0;i<BODY;i++){
  Biq*b=&s->body[i];const Mode*m=&q->body[i];float f=m->f>0?m->f:100,Q=m->q>0?m->q:1;
  float w=TAU*f/SR,al=sinf(w)/(2*Q),a0=1+al;
  b->b0=al/a0*(m->f>0?m->gain:0);b->a1=-2*cosf(w)/a0;b->a2=(1-al)/a0;b->x1=b->x2=b->y1=b->y2=0;
  b->l=i&1?.8f:1.0f;b->r=i&1?1.0f:.8f;
 }
}
static void note_on(Synth*s,int note,int vel){
 const Patch*q=&patch[s->prog];
 Voice*v=NULL;
 for(int i=0;i<VOICES;i++)if(s->v[i].note==note){v=&s->v[i];break;}        /* a string re-struck is one string */
 if(!v)for(int i=0;i<VOICES;i++)if(s->v[i].note<0){v=&s->v[i];break;}
 if(!v){v=&s->v[0];for(int i=1;i<VOICES;i++)if(s->v[i].energy<v->energy)v=&s->v[i];}
 memset(v,0,sizeof *v);v->note=note;v->held=1;v->age=++s->clock;
 float f0=440*powf(2,(note-69)/12.0f),velf=vel/127.0f;
 float ring=q->t60*powf(q->ref/f0,q->track)*powf(4,s->p[PDECAY]-.5f);
 float cutoff=q->bright*powf(5,s->p[PTONE]-.5f)*(.3f+.7f*velf*velf);
 float loss=q->loss*powf(4,s->p[PTONE]-.5f);
 float pos=q->pluck>0?fminf(.5f,fmaxf(.04f,q->pluck*powf(2.5f,s->p[PPLUCK]-.5f))):0;
 int n=0;float total=0;
 int string=q->ratio[1]==0;
 int harmonics=string?48:4;
 for(int h=1;h<=harmonics&&n<PART;h++){
  float ratio=string?h*sqrtf(1+q->inharm*h*h)/sqrtf(1+q->inharm):q->ratio[h-1];
  if(!ratio)break;
  float f=f0*ratio;if(f>15000)break;
  float a,t;
  if(string){
   /* where the string is excited shapes which harmonics speak */
   a=powf(h,-q->slope)*(.12f+fabsf(sinf(3.14159265f*h*pos)));
   t=ring/(1+(f/loss)*(f/loss));
  }else{
   a=q->amp[h-1]*(h==1?1:powf(2,(s->p[PPLUCK]-.5f)*2));
   t=ring*q->tmul[h-1];
  }
  a/=sqrtf(1+(f/cutoff)*(f/cutoff)*(f/cutoff)*(f/cutoff)*.5f);
  int strings=(string?h<=12:h==1)&&q->beat>0?2:1;
  for(int k=0;k<strings&&n<PART;k++){
   float cents=strings==2?(k?q->beat:-q->beat*.35f):0;
   float w=TAU*f*powf(2,cents/1200)/SR;
   float tk=fmaxf(.02f,t*(k?1.6f:.8f));             /* two decays: a quick bloom, then a long tail */
   v->cr[n]=cosf(w);v->ci[n]=sinf(w);v->r[n]=powf(.001f,1/(tk*SR));
   float amp=a*(strings==2?(k?.42f:.68f):1);
   v->re[n]=amp;v->im[n]=0;
   v->pan[n]=((h+k)&1?1:-1)*fminf(.25f,.02f*h);
   total+=amp;n++;
  }
 }
 v->n=n;
 float scale=(.2f+.8f*velf*velf)/(.55f+total*.38f);
 for(int i=0;i<n;i++)v->re[i]*=scale;
 v->env=0;v->rise=1-exp(-1/(q->attack*.001f*SR/3));
 v->damp=1;v->energy=1;
 v->bend=q->bend*velf*velf;v->bendk=powf(.5f,128/(.045f*SR));
 v->namp=q->nlevel*velf*s->p[PNOISE]*1.6f*.45f;v->ndec=powf(.001f,1/(q->ndecay*4*SR));
 v->nz=fminf(.9f,TAU*q->nfreq*(.6f+.8f*velf)/SR);
}
static void note_off(Synth*s,int note){
 for(int i=0;i<VOICES;i++)if(s->v[i].note==note&&s->v[i].held){
  s->v[i].held=0;if(s->sustain)s->v[i].sus=1;
 }
}
static void midi(Synth*s,const unsigned char*m){
 int st=m[0]&0xf0;
 if(st==0x90&&m[2])note_on(s,m[1]&127,m[2]);
 else if(st==0x80||st==0x90)note_off(s,m[1]&127);
 else if(st==0xe0)s->wheel=((m[1]|m[2]<<7)-8192)/8192.0f*2;
 else if(st==0xb0&&m[1]==64){s->sustain=m[2]>=64;if(!s->sustain)for(int i=0;i<VOICES;i++)s->v[i].sus=0;}
 else if(st==0xb0&&(m[1]==120||m[1]==123))for(int i=0;i<VOICES;i++){s->v[i].held=s->v[i].sus=0;if(m[1]==120)s->v[i].note=-1;}
}
static void block(Synth*s,float*L,float*R,int len){
 const Patch*q=&patch[s->prog];
 float bl[128]={0},br[128]={0};
 float rel=q->release*powf(6,s->p[PRELEASE]-.5f);
 for(int vi=0;vi<VOICES;vi++){
  Voice*v=&s->v[vi];if(v->note<0)continue;
  int free_=!v->held&&!v->sus;
  float d=free_&&!(s->prog==GLOCK)?powf(.001f,1/(rel*SR)):1;
  float cents=v->bend+s->wheel*100;v->bend*=v->bendk;
  float cr[PART],ci[PART];
  float shift=TAU*(cents/1200.0f)*.693147f/SR*440*powf(2,(v->note-69)/12.0f);  /* radians for the fundamental */
  float f0=440*powf(2,(v->note-69)/12.0f);
  for(int k=0;k<v->n;k++){
   float ratio=atan2f(v->ci[k],v->cr[k])*SR/TAU/f0,a=shift*ratio,c=cosf(a),sn=sinf(a);
   cr[k]=(v->cr[k]*c-v->ci[k]*sn)*v->r[k]*d;ci[k]=(v->ci[k]*c+v->cr[k]*sn)*v->r[k]*d;
  }
  float energy=0;
  for(int i=0;i<len;i++){
   float l=0,r=0;
   for(int k=0;k<v->n;k++){
    float re=v->re[k]*cr[k]-v->im[k]*ci[k],im=v->re[k]*ci[k]+v->im[k]*cr[k];
    v->re[k]=re;v->im[k]=im;l+=im*(1-v->pan[k]);r+=im*(1+v->pan[k]);
   }
   v->env+=(1-v->env)*v->rise;
   /* finger, pick, hammer or mallet: a short band of noise */
   float x=rnd(s)*v->namp;v->namp*=v->ndec;
   v->nlp+=v->nz*(x-v->nlp-v->nbp/q->nq);v->nbp+=v->nz*v->nlp;
   float out_l=(l+v->nlp)*v->env,out_r=(r+v->nlp)*v->env;
   bl[i]+=out_l;br[i]+=out_r;energy+=out_l*out_l;
  }
  v->energy=energy/len;
  for(int k=0;k<v->n;k++)if(fabsf(v->re[k])+fabsf(v->im[k])<1e-9f)v->re[k]=v->im[k]=0;  /* spent partials cost nothing */
  if(fabsf(v->nlp)+fabsf(v->nbp)<1e-9f)v->nlp=v->nbp=0;
  if(v->energy<1e-9f&&v->namp<1e-4f&&v->env>.9f)v->note=-1;
 }
 float body=s->p[PBODY]*2,out=q->gain*.45f;
 for(int i=0;i<len;i++){
  float x=(bl[i]+br[i])*.5f,l=0,r=0;
  for(int k=0;k<BODY;k++){
   Biq*b=&s->body[k];
   float y=b->b0*(x-b->x2)-b->a1*b->y1-b->a2*b->y2+1e-20f;
   b->x2=b->x1;b->x1=x;b->y2=b->y1;b->y1=y;l+=y*b->l;r+=y*b->r;
  }
  float L_=(bl[i]*q->dry+l*body*2.2f)*out,R_=(br[i]*q->dry+r*body*2.2f)*out;
  if(s->prog==VIBES){                                  /* the turning discs */
   s->lfo+=TAU*5.2f/SR;if(s->lfo>TAU)s->lfo-=TAU;
   float deep=.28f*s->p[PBODY]*2,t=deep*sinf(s->lfo),room=.62f/(1+deep);     /* discs never add level; headroom for chords */
   L_*=(1+t)*room;R_*=(1-t*.5f)*room;
  }
  L[i]=L_;R[i]=R_;   /* the module host limits peaks */
 }
}
static void process(AEffect*e,float**in,float**out,int32_t n){
 Synth*s=e->object;
 for(int at=0;at<n;at+=128)block(s,out[0]+at,out[1]+at,n-at<128?n-at:128);
}
static void setp(AEffect*e,int32_t i,float v){
 Synth*s=e->object;if(i>=0&&i<NPARAM)s->p[i]=v;
}
static float getp(AEffect*e,int32_t i){Synth*s=e->object;return i>=0&&i<NPARAM?s->p[i]:0;}
static void program(Synth*s,int p){
 s->prog=p;for(int i=0;i<NPARAM;i++)s->p[i]=.5f;
 for(int i=0;i<VOICES;i++)s->v[i].note=-1;
 make_body(s);
}
static intptr_t dispatcher(AEffect*e,int32_t op,int32_t idx,intptr_t v,void*ptr,float opt){
 Synth*s=e->object;
 switch(op){
  case 1:free(s);return 1;
  case 2:if(v>=0&&v<NPROG)program(s,(int)v);return 1;
  case 8:if(idx>=0&&idx<NPARAM){strcpy(ptr,pname[idx]);}return 1;
  case 29:if(idx>=0&&idx<NPROG){strcpy(ptr,patch[idx].name);return 1;}return 0;
  case 25:{VstEvents*ev=ptr;for(int i=0;i<ev->numEvents;i++){VstMidiEvent*m=(VstMidiEvent*)ev->events[i];if(m->type==1)midi(s,m->midiData);}return 1;}
  default:return 0;
 }
}
__attribute__((visibility("default"))) AEffect*VSTPluginMain(audioMasterCallback cb){
 Synth*s=calloc(1,sizeof *s);if(!s)return NULL;
 AEffect*x=&s->e;s->seed=12345;
 x->magic=0x56737450;x->dispatcher=dispatcher;x->processReplacing=process;x->setParameter=setp;x->getParameter=getp;
 x->numPrograms=NPROG;x->numParams=NPARAM;x->numInputs=0;x->numOutputs=2;x->object=s;
 program(s,0);return x;
}
