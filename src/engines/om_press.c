/* OM Pressure Synth: seven voices meant to be played with a finger. Pads pick the pitch and how hard a pad
 * is pressed (aftertouch) pushes each voice further.
 * The idea of a force-sensitive pad synth, and the sound families, follow senselpad by Matti Paksula (MIT,
 * https://github.com/matti/senselpad). This is new C code written for Move. */
#include "../abi.h"
#include <stdlib.h>
#define SR 44100.0f
#define TAU 6.2831853f
#define VOICES 6
#define DLY 22050
enum {ACID,SAW,SPACE,GLASS,GRAIN,DUB,DRONE,NPROG};
enum {PTONE,PCOLOUR,PPRESS,PATTACK,PRELEASE,PECHO,NPARAM};
static const char*pname[]={"Tone","Colour","Pressure","Attack","Release","Echo"};
static const char*prog_name[]={"Acid Line","Wide Saw","Space Pad","Glass FM","Glitch Grain","Dub Chord","Sub Drone"};
/* tone, colour, pressure, attack, release, echo */
static const float start[NPROG][NPARAM]={
 {.35f,.6f,0,.02f,.15f,.15f},{.65f,.45f,0,.08f,.35f,.2f},{.5f,.5f,0,.55f,.7f,.4f},{.55f,.4f,0,.01f,.55f,.3f},
 {.6f,.45f,0,.01f,.2f,.25f},{.45f,.5f,0,.02f,.3f,.55f},{.3f,.35f,0,.3f,.5f,.1f}};
typedef struct {int note,held,sus;unsigned age;float vel,press,env,f,p[5],m,lo,bp,hold,cnt;} Voice;
typedef struct {
 AEffect e;int prog,sustain,pos;float p[NPARAM],wheel,chan,lfo,damp[2];unsigned clock,seed;
 Voice v[VOICES];float d[2][DLY];
} Synth;
static float rnd(Synth*s){s->seed=s->seed*1664525u+1013904223u;return (int32_t)s->seed/2147483648.0f;}
static float saw(float*ph,float inc){
 float t=*ph+=inc;if(t>=1)t=*ph-=1;
 float y=2*t-1;
 if(t<inc){float x=t/inc;y-=x+x-x*x-1;}else if(t>1-inc){float x=(t-1)/inc;y-=x*x+x+x+1;}
 return y;
}
static float sine(float*ph,float inc){float t=*ph+=inc;if(t>=1)t=*ph-=1;return sinf(TAU*t);}
static void note_on(Synth*s,int note,int vel){
 Voice*v=NULL;
 for(int i=0;i<VOICES;i++)if(s->v[i].note==note){v=&s->v[i];break;}
 if(!v)for(int i=0;i<VOICES;i++)if(s->v[i].note<0){v=&s->v[i];break;}
 if(!v){v=&s->v[0];for(int i=1;i<VOICES;i++)if(s->v[i].age<v->age)v=&s->v[i];}
 if(v->note!=note){memset(v,0,sizeof *v);for(int k=0;k<5;k++)v->p[k]=(rnd(s)+1)*.5f;}
 v->note=note;v->held=1;v->sus=0;v->age=++s->clock;v->vel=vel/127.0f;v->press=0;v->f=440*powf(2,(note-69)/12.0f);
}
static void midi(Synth*s,const unsigned char*m){
 int st=m[0]&0xf0;
 if(st==0x90&&m[2])note_on(s,m[1]&127,m[2]);
 else if(st==0x80||st==0x90){for(int i=0;i<VOICES;i++)if(s->v[i].note==(m[1]&127)&&s->v[i].held){s->v[i].held=0;s->v[i].sus=s->sustain;}}
 else if(st==0xa0){for(int i=0;i<VOICES;i++)if(s->v[i].note==(m[1]&127))s->v[i].press=(m[2]&127)/127.0f;}
 else if(st==0xd0)s->chan=(m[1]&127)/127.0f;
 else if(st==0xe0)s->wheel=((m[1]|m[2]<<7)-8192)/8192.0f*2;
 else if(st==0xb0&&m[1]==64){s->sustain=m[2]>=64;if(!s->sustain)for(int i=0;i<VOICES;i++)s->v[i].sus=0;}
 else if(st==0xb0&&(m[1]==120||m[1]==123)){s->chan=0;for(int i=0;i<VOICES;i++){s->v[i].held=s->v[i].sus=0;if(m[1]==120)s->v[i].note=-1;}}
}
static void block(Synth*s,float*L,float*R,int len){
 float l[128]={0},r[128]={0};
 float tone=s->p[PTONE],col=s->p[PCOLOUR],att=.002f+2*s->p[PATTACK]*s->p[PATTACK],rel=.01f+4*s->p[PRELEASE]*s->p[PRELEASE];
 float up=1-expf(-1/(att*SR)),down=expf(-6.9f/(rel*SR));
 s->lfo+=len*5.5f/SR;if(s->lfo>1)s->lfo-=1;
 for(int n=0;n<VOICES;n++){
  Voice*v=&s->v[n];if(v->note<0)continue;
  float z=fminf(1,s->p[PPRESS]+fmaxf(v->press,s->chan));
  int on=v->held||v->sus;
  float bend=powf(2,(s->wheel+(s->prog==SAW?.3f*z*sinf(TAU*s->lfo):0))/12),inc=v->f*bend/SR;
  float cut=60*powf(2,tone*7.5f+(s->prog==ACID?2.5f*v->env*v->vel:0)+z*1.5f);
  float g=2*sinf(3.14159265f*fminf(cut,7000)/SR),q=s->prog==ACID?1.6f-1.45f*fminf(1,col+z*.4f):1.4f-.7f*z;
  for(int i=0;i<len;i++){
   v->env=on?v->env+(1-v->env)*up:v->env*down;
   float x=0,y=0;
   switch(s->prog){
    case ACID:x=saw(&v->p[0],inc);break;
    case SAW:{float a=saw(&v->p[0],inc),b=saw(&v->p[1],inc*(1+.012f*col)),c=saw(&v->p[2],inc*(1-.011f*col));x=(a+.8f*b)*.5f;y=(a+.8f*c)*.5f;}break;
    case SPACE:{float a=saw(&v->p[0],inc*1.004f),b=saw(&v->p[1],inc*.996f),c=sine(&v->p[2],inc*2),d=sine(&v->p[3],inc*3.01f);
     x=a*.4f+(c*col+d*z)*.35f;y=b*.4f+(c*col+d*z)*.35f;}break;
    case GLASS:{float mod=sine(&v->p[1],inc*3.5f)*(col*.45f+z*.4f)*(.3f+.7f*v->env)*v->vel;float t=v->p[0]+=inc;if(t>=1)v->p[0]=t-=1;x=sinf(TAU*(t+mod));}break;
    case GRAIN:{if(--v->cnt<=0){v->cnt=SR/(8+40*col);v->m=rnd(s)<z-.2f?powf(2,(float)((int)(rnd(s)*12))/12):1;}
     float raw=saw(&v->p[0],inc*v->m);if(--v->p[4]<=0){v->p[4]=1+col*14;v->hold=roundf(raw*(3+20*(1-col)))/(3+20*(1-col));}x=v->hold;}break;
    case DUB:{x=(saw(&v->p[0],inc)+saw(&v->p[1],inc*1.1892f)+saw(&v->p[2],inc*1.4983f)+.7f*saw(&v->p[3],inc*1.7818f))*.3f;x*=1+col*.5f;}break;
    default:{float a=sine(&v->p[0],inc*.5f),b=sine(&v->p[1],inc*.75f),c=saw(&v->p[2],inc*.5f);x=a*.7f+b*.35f*col+c*.3f*col+rnd(s)*z*.12f;}break;
   }
   if(s->prog!=SAW&&s->prog!=SPACE)y=x;
   if(s->prog==GLASS||s->prog==GRAIN){}else{                      /* one resonant low-pass, shared tone control */
    float mid=(x+y)*.5f,side=(x-y)*.5f;
    v->lo+=g*v->bp;float hi=mid-v->lo-q*v->bp;v->bp+=g*hi;
    x=v->lo+side;y=v->lo-side;
   }
   if(s->prog==ACID){x=y=tanhf(x*(1+z*3))*.8f;}
   float a=v->env*(.25f+.75f*v->vel*v->vel)*.22f;
   l[i]+=x*a;r[i]+=y*a;
  }
  if(!on&&v->env<1e-4f)v->note=-1;
  if(!isfinite(v->lo)||!isfinite(v->bp))v->lo=v->bp=0;
 }
 float echo=s->p[PECHO];int back=(int)(SR*.375f);
 for(int i=0;i<len;i++){
  int at=(s->pos+DLY-back)%DLY;
  float a=s->d[0][at],b=s->d[1][at];
  s->damp[0]+=.35f*(a-s->damp[0]);s->damp[1]+=.35f*(b-s->damp[1]);
  s->d[0][s->pos]=l[i]+s->damp[1]*echo*.75f+1e-20f;s->d[1][s->pos]=s->damp[0]*echo*.75f+1e-20f;
  s->pos=(s->pos+1)%DLY;
  L[i]=l[i]+a*echo*.6f;R[i]=r[i]+b*echo*.6f;
 }
}
static void process(AEffect*e,float**in,float**out,int32_t n){
 Synth*s=e->object;(void)in;
 for(int at=0;at<n;at+=128)block(s,out[0]+at,out[1]+at,n-at<128?n-at:128);
}
static void setp(AEffect*e,int32_t i,float v){Synth*s=e->object;if(i>=0&&i<NPARAM)s->p[i]=v;}
static float getp(AEffect*e,int32_t i){Synth*s=e->object;return i>=0&&i<NPARAM?s->p[i]:0;}
static void program(Synth*s,int p){s->prog=p;memcpy(s->p,start[p],sizeof s->p);for(int i=0;i<VOICES;i++)s->v[i].note=-1;s->chan=0;}
static intptr_t dispatcher(AEffect*e,int32_t op,int32_t idx,intptr_t v,void*ptr,float opt){
 Synth*s=e->object;(void)opt;
 switch(op){
  case 1:free(s);return 1;
  case 2:if(v>=0&&v<NPROG)program(s,(int)v);return 1;
  case 8:if(idx>=0&&idx<NPARAM)strcpy(ptr,pname[idx]);return 1;
  case 29:if(idx>=0&&idx<NPROG){strcpy(ptr,prog_name[idx]);return 1;}return 0;
  case 25:{VstEvents*ev=ptr;for(int i=0;i<ev->numEvents;i++){VstMidiEvent*m=(VstMidiEvent*)ev->events[i];if(m->type==1)midi(s,m->midiData);}return 1;}
  default:return 0;
 }
}
__attribute__((visibility("default"))) AEffect*VSTPluginMain(audioMasterCallback cb){
 (void)cb;Synth*s=calloc(1,sizeof *s);if(!s)return NULL;
 AEffect*x=&s->e;s->seed=54321;
 x->magic=0x56737450;x->dispatcher=dispatcher;x->processReplacing=process;x->setParameter=setp;x->getParameter=getp;
 x->numPrograms=NPROG;x->numParams=NPARAM;x->numInputs=0;x->numOutputs=2;x->object=s;
 program(s,0);return x;
}
