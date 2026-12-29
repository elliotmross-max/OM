#include "abi.h"
#include <stdlib.h>
#include <pthread.h>
#include <dlfcn.h>
#include <stdatomic.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <spawn.h>
#include <sys/wait.h>
#include "bank.h"
/* the front of Schwung's host_api_v1_t, as far as the tempo call */
typedef struct {
 uint32_t api_version;int sample_rate,frames_per_block;uint8_t*mapped_memory;int audio_out_offset,audio_in_offset;
 void*log,*midi_send_internal,*midi_send_external;int(*get_clock_status)(void);void*mod_emit_value,*mod_clear_source,*mod_host_ctx;
 float(*get_bpm)(void);
} Host;
static const Host*host_api;
#ifndef CEILING
#define CEILING .45f
#endif
static int update_ready(void);
#define N (int)(sizeof(bank)/sizeof(bank[0]))
#define MAXP 1024
#ifndef LAYOUT
#define LAYOUT ""
#endif
#ifndef DRUMS
#define DRUMS 0
#endif
/* one page per drum: the pad that plays it, and where its Tune/Decay/Tone/Level start */
static const struct {const char*id,*label;int note,first;} drum[]={
 {"kick","Kick",36,1},{"snare","Snare",38,5},{"clap","Clap",40,9},{"hat","Hat",41,16},{"tom","Tom",45,20},{"cymbal","Cymbal",47,24}};
/* VST2 transport block; synced delays and sequencers read it */
static struct {double pos,rate,nanos,ppq,tempo,bar,cs,ce;int32_t num,den,smpte,fps,next,flags;}
 timeinfo={0,44100,0,0,120,0,0,0,4,4,0,0,0,512|1024|2048|8192};
typedef struct {void *lib; AEffect *fx; int index;} Engine;
typedef struct {
 int program;            /* the plugin's own factory program */
 float level;            /* output knob, .5 = unchanged */
 uint8_t touched[MAXP];  /* parameters the player moved since the program was picked */
} Knobs;
typedef struct {
 char root[1024]; Engine live; atomic_int target,stop,failed;
 pthread_t worker; pthread_mutex_t lock;
 atomic_int playing;
 int shown; Knobs k; float squeeze;
#define LA 64
 float lw[LA],lh[LA],ld[LA][2],lr;int lp;          /* look-ahead limiter: 1.4 ms */
 float load,ceiling;int hot,rest,trips,cool,bad;unsigned stamp,held[128];time_t born;
 int au_note,au_left;
 char pending[4096];     /* saved state waiting for its engine to load */
 atomic_uint pads;atomic_int last_pad;uint32_t pad_was,pad_on;int pad_row,pad_at;AEffect*pad_fx;float pad_keep[4];
} State;
static intptr_t master(AEffect *e,int32_t op,int32_t i,intptr_t v,void*p,float f){
 switch(op){case 1:return 2400;case 7:return (intptr_t)&timeinfo;case 16:return 44100;case 17:return 128;default:return 0;}
}
static void drop(Engine a){
 AEffect *x=a.fx;
 if(x){x->dispatcher(x,12,0,0,NULL,0);x->dispatcher(x,1,0,0,NULL,0);}
 if(a.lib)dlclose(a.lib);
}
static Engine open_engine(State*s,int n){
 char path[1536]; Engine a={.index=n};
 if(snprintf(path,sizeof path,"%s/%s",s->root,bank[n].file)>=(int)sizeof path)return a;
 a.lib=dlopen(path,RTLD_NOW|RTLD_LOCAL|RTLD_NODELETE);
 if(!a.lib)return a;
 AEffect*(*entry)(audioMasterCallback)=dlsym(a.lib,"VSTPluginMain");
 AEffect*x=entry?entry(master):NULL;
 if(!x||x->magic!=0x56737450||!x->dispatcher)return a;
 x->dispatcher(x,0,0,0,NULL,0);
 if(!x->processReplacing||x->numInputs<FX||x->numInputs>2||x->numOutputs<1||x->numOutputs>2||
    (x->numParams>0&&(!x->setParameter||!x->getParameter))){
   x->dispatcher(x,1,0,0,NULL,0);return a;
 }
 x->dispatcher(x,10,0,0,NULL,44100);
 x->dispatcher(x,11,0,128,NULL,0);
 x->dispatcher(x,12,0,1,NULL,0);
 x->dispatcher(x,2,0,bank[n].program>=0?bank[n].program:0,NULL,0);   /* some engines are silent until one is picked */
 a.fx=x;return a;
}
static int key_index(const char*k,int row){
 if(k[0]=='s'&&k[1]>='0'&&k[1]<='9'){char*e;if(strtol(k+1,&e,10)!=row)return -1;k=e;}   /* another sound's control */
 if(k[0]!='p'||k[1]<'0'||k[1]>'9')return -1;
 char*end;long n=strtol(k+1,&end,10);return !*end&&n<MAXP?(int)n:-1;
}
/* the DX voice library: three controls made from the engine's Voice Bank and Voice knobs. A control with n<0 is one of them:
 * -1 the kind of sound, -2 the bank of that kind, -3 the voice in the bank. */
#define DX_BANK 34
#define DX_VOICE 35
#define DX_SPAN 1501.0f
#define DX_HOUSE 2
#define DX_KINDS 24
static struct {int n;char name[DX_KINDS][32];int first[DX_KINDS],count[DX_KINDS],num[DX_KINDS],most;} dx;
static pthread_once_t dx_once=PTHREAD_ONCE_INIT;
static void dx_read(void){
 const char*dir=getenv("OM_VOICES");char path[600];snprintf(path,sizeof path,"%s/index.txt",dir?dir:"/data/UserData/schwung/om-voices");
 FILE*f=fopen(path,"r");if(!f)return;
 char line[96];int at=DX_HOUSE;
 while(dx.n<DX_KINDS&&fgets(line,sizeof line,f)){
  char*tab=strchr(line,'\t');if(!tab)continue;*tab=0;int c=atoi(tab+1);char*more=strchr(tab+1,'\t');dx.num[dx.n]=more?atoi(more+1):dx.n+1;if(c<1||at+c>(int)DX_SPAN)break;
  snprintf(dx.name[dx.n],32,"%s",line);
  for(char*p=dx.name[dx.n];*p;p++)if(*p=='"'||*p=='\\'||(unsigned char)*p<32)*p=' ';
  dx.first[dx.n]=at;dx.count[dx.n]=c;at+=c;if(c>dx.most)dx.most=c;dx.n++;
 }
 fclose(f);
}
static int dx_bank(AEffect*x){return (int)lrintf(x->getParameter(x,DX_BANK)*DX_SPAN);}
static int dx_kind(int bank){for(int k=0;k<dx.n;k++)if(bank>=dx.first[k]&&bank<dx.first[k]+dx.count[k])return k;return -1;}
/* the engine only shows a voice's number, so its name is read from the bank file itself */
static void dx_name(int at,int voice,char out[16]){
 pthread_once(&dx_once,dx_read);int k=dx_kind(at);out[0]=0;if(k<0||voice<1||voice>32)return;
 const char*dir=getenv("OM_VOICES");char path[600];
 snprintf(path,sizeof path,"%s/%02d %s %03d.syx",dir?dir:"/data/UserData/schwung/om-voices",dx.num[k],dx.name[k],at-dx.first[k]+1);
 FILE*f=fopen(path,"rb");if(!f)return;
 unsigned char raw[10];
 if(!fseek(f,6+(voice-1)*128+118,SEEK_SET)&&fread(raw,1,10,f)==10){
  for(int i=0;i<10;i++)out[i]=raw[i]<32||raw[i]>126||raw[i]=='"'||raw[i]=='\\'?' ':raw[i];
  out[10]=0;for(int i=9;i>=0&&out[i]==' ';i--)out[i]=0;
 }
 fclose(f);
}
static const Param*param_of(int row,int i){
 for(int j=0;j<bank[row].nparams;j++)if(bank[row].params[j].i==i)return &bank[row].params[j];
 return NULL;
}
static int locked(int row,int i){for(int j=0;j<bank[row].nlocks;j++)if(bank[row].locks[j].i==i)return 1;return 0;}
/* arpeggiators, sequencers and auto-strum stay off, whatever a factory preset says */
static void lock(AEffect*x,int row){
 for(int j=0;j<bank[row].nlocks;j++)if(bank[row].locks[j].i<x->numParams)x->setParameter(x,bank[row].locks[j].i,bank[row].locks[j].v);
}
/* preset number as listed -> the engine's own number, where repeats are left out */
static int factory(int row,int p){return bank[row].nshow&&p>=0&&p<bank[row].nshow?bank[row].show[p]:p;}
static int programs(AEffect*x,int row){
 if(bank[row].npresets&&!bank[row].extra)return bank[row].npresets;
 if(bank[row].npresets)return x->numPrograms+bank[row].npresets;
 if(bank[row].nshow)return bank[row].nshow;
 return bank[row].program<0&&x->numPrograms>1?(x->numPrograms>128?128:x->numPrograms):0;
}
/* which of our own presets number p is, or -1 for one of the engine's */
static int mine(AEffect*x,int row,int p){return !bank[row].npresets?-1:!bank[row].extra?p:p>=x->numPrograms?p-x->numPrograms:-1;}
static void name_of(AEffect*x,int row,int p,char*name){
 int m=mine(x,row,p);if(m>=0)snprintf(name,64,"%s",bank[row].presets[m].name);else x->dispatcher(x,29,factory(row,p),0,name,0);
}
static void pick_program(Knobs*k,AEffect*x,int row,int p){
 if(p<0||p>=programs(x,row))return;
 memset(k->touched,0,sizeof k->touched);k->program=p;
 if(mine(x,row,p)>=0){
  const Preset*q=&bank[row].presets[mine(x,row,p)];
  x->dispatcher(x,2,0,bank[row].program>=0?bank[row].program:0,NULL,0);
  for(int j=0;j<q->n;j++)if(q->set[j].i<x->numParams){x->setParameter(x,q->set[j].i,q->set[j].v);k->touched[q->set[j].i]=1;}
 }else x->dispatcher(x,2,0,factory(row,p),NULL,0);
 lock(x,row);
}
/* a fresh row: its engine's preset, then ours */
static void reset_knobs(Knobs*k,AEffect*x,int row){
 memset(k,0,sizeof *k);k->level=.5f;
 x->dispatcher(x,2,0,bank[row].program>=0?bank[row].program:0,NULL,0);
 if((bank[row].npresets&&!bank[row].extra)||bank[row].nshow)pick_program(k,x,row,0);
 for(int j=0;j<bank[row].nstarts;j++){int i=bank[row].starts[j].i;if(i<x->numParams){x->setParameter(x,i,bank[row].starts[j].v);k->touched[i]=1;}}
 lock(x,row);
}
/* saved state: preset and level first, then every parameter that had been moved */
static void apply(Knobs*k,AEffect*x,int row,const char*v){
 const char*at=strstr(v,"\"program\":");if(at&&programs(x,row))pick_program(k,x,row,atoi(at+10));
 at=strstr(v,"\"level\":");if(at)k->level=fminf(1,fmaxf(0,strtof(at+8,NULL)));
 for(at=v;(at=strstr(at,"\"p"));at+=2){
  if(at[2]<'0'||at[2]>'9')continue;
  char*end;long i=strtol(at+2,&end,10);
  if(end[0]!='"'||end[1]!=':'||i>=x->numParams||i>=MAXP||locked(row,(int)i))continue;
  float f=strtof(end+2,NULL);if(!isfinite(f))continue;
  x->setParameter(x,(int)i,fminf(1,fmaxf(0,f)));k->touched[i]=1;
 }
}
static int slow_to_listen(const char*file){
 static const char*const who[]={"hypernova.so","machinez.so","mixtapez.so","pawnz.so","revolver.so","operatorz.so","samplemorphz.so","spoolz.so","strain.so","strataz.so","tailz.so"};
 for(unsigned i=0;i<sizeof who/sizeof *who;i++)if(strstr(file,who[i]))return 1;
 return 0;
}
static void *loader(void*ptr){
 State*s=ptr;int last=-1;
 while(!atomic_load(&s->stop)){
  int n=atomic_load(&s->target);
  if(n==atomic_load(&s->playing)){s->failed=0;last=-1;usleep(10000);continue;}
  if(n==last){usleep(10000);continue;}
  last=n;
  Engine a=open_engine(s,n);
  /* some engines ignore preset picks for up to 2 s after loading: hand them over after that, or a saved preset is lost */
  if(a.fx&&slow_to_listen(bank[n].file))for(int w=0;w<215&&!atomic_load(&s->stop)&&n==atomic_load(&s->target);w++)usleep(10000);
  if(!a.fx||n!=atomic_load(&s->target)){s->failed=!a.fx;drop(a);last=-1;if(!a.fx)last=n;continue;}
  Knobs k;reset_knobs(&k,a.fx,n);
  pthread_mutex_lock(&s->lock);
  if(s->pending[0]){apply(&k,a.fx,n,s->pending);s->pending[0]=0;}
  Engine old=s->live;s->live=a;s->k=k;s->failed=0;atomic_store(&s->playing,a.index);
  pthread_mutex_unlock(&s->lock);
  drop(old);
 }
 return NULL;
}
/* Once per load, if Move is online and notices are on: has GreasyCratez published a plugin newer than this build? */
#define FLAG_OFF "/data/UserData/schwung/om-updates-off"
#define SEEN "/data/UserData/schwung/om-latest.json"
static atomic_int newer;
static int update_ready(void){return atomic_load(&newer);}
static void read_seen(void){
 char t[65536];int fd=open(SEEN,O_RDONLY|O_CLOEXEC);if(fd<0)return;
 ssize_t n=read(fd,t,sizeof t-1);close(fd);if(n<=0)return;t[n]=0;
 const char*at=strstr(t,"\"created_at\"");if(!at||!(at=strchr(at+12,'"')))return;
 if(strncmp(at+1,BUILT,20)>0)atomic_store(&newer,1);
}
static void*checker(void*unused){
 (void)unused;struct stat st;
 if(!access(FLAG_OFF,F_OK))return NULL;
 if(stat(SEEN,&st)||time(NULL)-st.st_mtime>6*3600){
  char*argv[]={"curl","-sf","-m","15","-o",SEEN".new","https://api.github.com/orgs/GreasyCratez/repos?sort=created&per_page=1",NULL};
  char*env[]={"PATH=/usr/bin:/bin",NULL};pid_t pid;int rc=1;
  if(!posix_spawn(&pid,"/data/UserData/schwung/bin/curl",NULL,NULL,argv,env)&&waitpid(pid,&rc,0)==pid&&!rc)rename(SEEN".new",SEEN);
 }
 read_seen();return NULL;
}
static void update_check(void){
 static atomic_int once;if(atomic_exchange(&once,1))return;
 pthread_t t;if(!pthread_create(&t,NULL,checker,NULL))pthread_detach(t);
}
static void*create(const char*dir,const char*config){
 State*s=calloc(1,sizeof *s);if(!s)return NULL;s->squeeze=1;s->lr=1;for(int i=0;i<LA;i++)s->lw[i]=s->lh[i]=1;s->born=time(NULL);s->ceiling=getenv("OM_CPU")?strtof(getenv("OM_CPU"),NULL):CEILING;update_check();
 if(!dir||strlen(dir)>=sizeof s->root){free(s);return NULL;}
 strcpy(s->root,dir);pthread_mutex_init(&s->lock,NULL);
 s->live=open_engine(s,0);
 if(!s->live.fx){drop(s->live);pthread_mutex_destroy(&s->lock);free(s);return NULL;}
 reset_knobs(&s->k,s->live.fx,0);
 if(pthread_create(&s->worker,NULL,loader,s)){drop(s->live);pthread_mutex_destroy(&s->lock);free(s);return NULL;}
 return s;
}
static void destroy(void*ptr){
 State*s=ptr;if(!s)return;
 s->stop=1;pthread_join(s->worker,NULL);drop(s->live);
 pthread_mutex_destroy(&s->lock);free(s);
}
/* Rows that share a plugin (the drum kits) switch at once; others load in the background. */
static void choose(State*s,int n,const char*state){
 if(pthread_mutex_trylock(&s->lock))return;
 s->shown=n;s->pending[0]=0;
 if(!strcmp(bank[n].file,bank[s->live.index].file)){
  if(n!=s->live.index){reset_knobs(&s->k,s->live.fx,n);s->live.index=n;}
  atomic_store(&s->playing,n);s->failed=0;
  if(state)apply(&s->k,s->live.fx,n,state);
 }else if(state&&strlen(state)<sizeof s->pending)strcpy(s->pending,state);
 atomic_store(&s->target,n);
 pthread_mutex_unlock(&s->lock);
}
static void send(AEffect*x,int a,int b,int c);
static void set(void*ptr,const char*key,const char*v){
 State*s=ptr;
 s->rest=0;s->trips=0;
 if(!FX&&!strcmp(key,"play")){        /* the browser page's keys and pads: one note, let go by itself */
  char*end;long n=strtol(v,&end,10);
  if(end==v||n<0||n>127||pthread_mutex_trylock(&s->lock))return;
  if(s->au_left&&!s->held[s->au_note])send(s->live.fx,0x80,s->au_note,0);
  s->au_note=(int)n;s->au_left=310;send(s->live.fx,0x90,(int)n,100);     /* 310 blocks = 0.9 s */
  pthread_mutex_unlock(&s->lock);return;
 }
 if(!strcmp(key,"preset")){int n=atoi(v);if(n>=0&&n<N&&n!=s->shown)choose(s,n,NULL);return;}
 if(!strcmp(key,"category")){
  int c=atoi(v);for(int i=0;i<N;i++)if(bank[i].cat==c){choose(s,i,NULL);break;}
  return;
 }
 if(!strcmp(key,"state")){
  const char*id=strstr(v,"\"id\":\"");if(!id)return;id+=6;
  for(int i=0;i<N;i++){size_t len=strlen(bank[i].id);if(!strncmp(id,bank[i].id,len)&&id[len]=='"'){choose(s,i,v);return;}}
  return;
 }
 if(pthread_mutex_trylock(&s->lock))return;
 AEffect*x=s->live.fx;int row=s->live.index,i=key_index(key,row);
 if(row==atomic_load(&s->target)){
  const Param*own=i>=0?param_of(row,i):NULL;
  if(own&&own->n<0){
   pthread_once(&dx_once,dx_read);
   char*end;long n=strtol(v,&end,10);
   if(own->n==-1&&end==v){n=-1;if(!strcmp(v,"Built In"))n=0;for(int k=0;k<dx.n;k++)if(!strcmp(v,dx.name[k]))n=k+1;}
   else if(end!=v&&own->n!=-1)n=lrintf(strtof(v,NULL));
   int bank_now=dx_bank(x),k=dx_kind(bank_now),to=-1;
   if(own->n==-1){if(n==0)to=0;else if(n>0&&n<=dx.n&&n-1!=k)to=dx.first[n-1];}
   else if(own->n==-2){if(k>=0)to=dx.first[k]+(int)(n<1?0:n>dx.count[k]?dx.count[k]-1:n-1);}
   else if(n>=1&&n<=32){x->setParameter(x,DX_VOICE,n/32.0f);s->k.touched[DX_VOICE]=1;}
   if(to>=0){x->setParameter(x,DX_BANK,to/DX_SPAN);s->k.touched[DX_BANK]=1;}
  }else if(!strcmp(key,"program")){
   char*end;long p=strtol(v,&end,10);
   if(end==v||*end){
    for(int j=0,n=programs(x,row);j<n;j++){
     char name[64]="";name_of(x,row,j,name);
     if(!strcmp(name,v)){p=j;break;}
    }
   }
   if(p!=s->k.program)pick_program(&s->k,x,row,(int)p);
  }else if(!strcmp(key,"level")){float f=strtof(v,NULL);if(isfinite(f))s->k.level=fminf(1,fmaxf(0,f));}
  else if(i>=0&&i<x->numParams&&!locked(row,i)){
   const Param*q=param_of(row,i);float f=NAN;
   if(q&&q->n){                                    /* a switch or selector: by name, or by place in the list */
    for(int j=0;j<q->n;j++)if(!strcmp(q->opts[j],v)){f=q->vals[j];break;}
    if(!isfinite(f)){char*end;long j=strtol(v,&end,10);if(end!=v&&j>=0&&j<q->n)f=q->vals[j];}
   }else{char*end;f=strtof(v,&end);if(end==v)f=NAN;
    else if(q&&q->vals)f=fminf(1,fmaxf(0,f))*q->vals[0];}   /* a control with a ceiling: its full turn stops there */
   if(isfinite(f)){
    if(q&&(!strcmp(q->name,"Preset")||!strcmp(q->name,"Kit")||!strcmp(q->name,"Factory Program")||!strcmp(q->name,"Machine")))memset(s->k.touched,0,sizeof s->k.touched);
    x->setParameter(x,i,fminf(1,fmaxf(0,f)));s->k.touched[i]=1;
   }
  }
 }
 pthread_mutex_unlock(&s->lock);
}
/* which entry of a selector the engine is on now */
static int place(const Param*q,float f){
 int best=0;for(int j=1;j<q->n;j++)if(fabsf(q->vals[j]-f)<fabsf(q->vals[best]-f))best=j;
 return best;
}
#define ADD(...) do{if(used<len)used+=snprintf(b+used,len-used,__VA_ARGS__);}while(0)
/* text safe to put inside a JSON string */
static void clean(char*t){for(char*p=t;*p;p++)if(*p=='"'||*p=='\\'||(unsigned char)*p<32)*p=' ';}
/* Knob list for the live row: Category, Preset, its main controls, Level, then the rest. */
static int describe(State*s,int hierarchy,char*b,int len){
 AEffect*x=s->live.fx;int row=s->live.index,used=0,first=1,count=programs(x,row);const Row*r=&bank[row];
 if(hierarchy){
  ADD("{%s\"levels\":{\"root\":{\"name\":\"%s\",\"list_param\":\"preset\",\"count_param\":\"preset_count\",\"name_param\":\"preset_name\",\"params\":[",LAYOUT[0]?"\"pad_layout\":\"" LAYOUT "\",":"",r->name);
  if(NCAT>1)ADD("{\"level\":\"categories\",\"label\":\"Category\"},");
 }else ADD("[");
 if(count){
  ADD("{\"key\":\"program\",\"name\":\"Preset\",\"type\":\"enum\",\"options\":[");
  for(int j=0;j<count;j++){
   char name[64]="";name_of(x,row,j,name);
   clean(name);name[31]=0;ADD("%s\"%s\"",j?",":"",name);
  }
  ADD("]}");first=0;
 }
 ADD("%s{\"key\":\"level\",\"name\":\"Level\",\"type\":\"float\",\"min\":0,\"max\":1,\"step\":0.01}",first?"":",");
 /* Move's screen lists only the controls that are on the knobs; "More" opens the rest. The browser page gets them all. */
 for(int pass=0;pass<(hierarchy?2:1);pass++){
 int from=pass?r->knobs:0,upto=hierarchy&&!pass?(r->knobs<r->nparams?r->knobs:r->nparams):r->nparams;
 if(pass){
  if(r->nparams<=r->knobs)break;
  if(DRUMS&&r->pages)for(int d=0;d<6;d++)ADD(",{\"level\":\"%s\",\"label\":\"%s\"}",drum[d].id,drum[d].label);
  ADD(",{\"level\":\"more\",\"label\":\"More\"}]");
  ADD(",\"knobs\":[");if(count)ADD("\"program\",");for(int j=0;j<r->knobs&&j<6;j++)ADD("\"s%dp%d\",",row,r->params[j].i);ADD("\"level\"]}");
  ADD(",\"more\":{\"name\":\"More\",\"params\":[");
 }
 int lead=pass;
 for(int j=from;j<upto&&used<len-600;j++){
  const Param*q=&r->params[j];if(q->i>=x->numParams)continue;
  if(q->n<0){pthread_once(&dx_once,dx_read);if(!dx.n)continue;}
  ADD("%s{\"key\":\"s%dp%d\",\"name\":\"%s\",",lead?"":",",row,q->i,q->name);lead=0;
  if(q->n==-1){ADD("\"type\":\"enum\",\"options\":[\"Built In\"");for(int k=0;k<dx.n;k++)ADD(",\"%s\"",dx.name[k]);ADD("]}");}
  else if(q->n<0)ADD("\"type\":\"int\",\"min\":1,\"max\":%d,\"step\":1}",q->n==-2?dx.most:32);
  else if(q->n){ADD("\"type\":\"enum\",\"options\":[");for(int k=0;k<q->n;k++)ADD("%s\"%s\"",k?",":"",q->opts[k]);ADD("]}");}
  else ADD("\"type\":\"float\",\"min\":0,\"max\":1,\"step\":0.01}");
 }
 }
 int split=hierarchy&&r->nparams>r->knobs;
 if(split)ADD("],\"knobs\":[]}");
 else{
  if(hierarchy&&DRUMS&&r->pages)for(int d=0;d<6;d++)ADD(",{\"level\":\"%s\",\"label\":\"%s\"}",drum[d].id,drum[d].label);
  ADD("]");
 }
 if(hierarchy){
  if(!split){
   ADD(",\"knobs\":[");
   if(count)ADD("\"program\",");
   for(int j=0;j<r->knobs&&j<6;j++)ADD("\"s%dp%d\",",row,r->params[j].i);
   ADD("\"level\"]}");
  }
  if(NCAT>1)ADD(",\"categories\":{\"name\":\"Category\",\"items_param\":\"category_list\",\"select_param\":\"category\",\"navigate_to\":\"root\"}");
  if(DRUMS&&r->pages)for(int d=0;d<6;d++){
   ADD(",\"%s\":{\"name\":\"%s\",\"note\":%d,\"role\":\"%s\",\"params\":[",drum[d].id,drum[d].label,drum[d].note,drum[d].id);
   for(int j=0;j<4;j++)ADD("%s{\"key\":\"s%dp%d\"}",j?",":"",row,drum[d].first+j);
   ADD("],\"knobs\":[");
   for(int j=0;j<4;j++)ADD("%s\"s%dp%d\"",j?",":"",row,drum[d].first+j);
   ADD("]}");
  }
  ADD("}}");
 }
 return used<len?used:-1;
}
static int get(void*ptr,const char*key,char*b,int len){
 State*s=ptr;
 if(!strcmp(key,"preset_count"))return snprintf(b,len,"%d",N);
 if(!strcmp(key,"preset"))return snprintf(b,len,"%d",s->shown);
 if(!strcmp(key,"preset_name")){
  char voice[64]="";int at=0,no=0;
  if(!FX&&strstr(bank[s->shown].file,"operatorz")&&!pthread_mutex_trylock(&s->lock)){     /* playing a library voice: show its name */
   AEffect*x=s->live.fx;if(s->live.index==s->shown&&x->numParams>DX_VOICE&&dx_bank(x)>=DX_HOUSE){at=dx_bank(x);no=(int)lrintf(x->getParameter(x,DX_VOICE)*32);}
   pthread_mutex_unlock(&s->lock);if(at)dx_name(at,no,voice);
  }
  return snprintf(b,len,"%s%s",s->failed?"ERR ":s->rest?"CPU! ":FX&&update_ready()&&time(NULL)-s->born<10?"UPDATE! ":"",voice[0]?voice:bank[s->shown].name);
 }
 if(!strcmp(key,"category"))return snprintf(b,len,"%d",bank[s->shown].cat);
 if(!strcmp(key,"category_list")){
  int used=0;ADD("[");
  for(int c=0;c<NCAT;c++){int n=0;for(int i=0;i<N;i++)n+=bank[i].cat==c;ADD("%s{\"label\":\"%s (%d)\",\"index\":%d}",c?",":"",categories[c],n,c);}
  ADD("]");return used<len?used:-1;
 }
 if(pthread_mutex_trylock(&s->lock))return -1;
 AEffect*x=s->live.fx;int row=s->live.index,i=key_index(key,row),r=-1;
 if(!strcmp(key,"ui_hierarchy"))r=describe(s,1,b,len);
 else if(!strcmp(key,"chain_params"))r=describe(s,0,b,len);
 else if(!strcmp(key,"program"))r=snprintf(b,len,"%d",s->k.program);
 else if(!strcmp(key,"level"))r=snprintf(b,len,"%.4f",s->k.level);
 else if(!strcmp(key,"preset_note")){
  char name[64]="";if(programs(x,row))name_of(x,row,s->k.program,name);
  if(!FX&&strstr(bank[row].file,"operatorz")&&x->numParams>DX_VOICE&&dx_bank(x)>=DX_HOUSE){pthread_once(&dx_once,dx_read);int at=dx_bank(x),k=dx_kind(at);if(k>=0)snprintf(name,64,"%s %d",dx.name[k],at-dx.first[k]+1);}
  r=snprintf(b,len,"%s",s->rest?"CPU limit reached":update_ready()?"Update available":name);
 }else if(!strcmp(key,"state")){
  int used=snprintf(b,len,"{\"id\":\"%s\",\"program\":%d,\"level\":%.4f",bank[row].id,s->k.program,s->k.level);
  for(int j=0;j<x->numParams&&j<MAXP;j++)if(s->k.touched[j])ADD(",\"p%d\":%.4f",j,x->getParameter(x,j));
  ADD("}");r=used<len?used:-1;
 }else if(i>=0&&i<x->numParams&&param_of(row,i)&&param_of(row,i)->n<0){
  pthread_once(&dx_once,dx_read);
  const Param*q=param_of(row,i);int now=dx.n?dx_bank(x):0,k=dx_kind(now);
  r=snprintf(b,len,"%d",q->n==-1?k+1:q->n==-2?(k<0?1:now-dx.first[k]+1):(int)lrintf(x->getParameter(x,DX_VOICE)*32));
 }else if(i>=0&&i<x->numParams){
  const Param*q=param_of(row,i);float f=x->getParameter(x,i);
  if(q&&!q->n&&q->vals)f=fminf(1,f/q->vals[0]);
  r=q&&q->n?snprintf(b,len,"%d",place(q,f)):snprintf(b,len,"%.4f",f);
 }
 pthread_mutex_unlock(&s->lock);return r;
}
static void midi(void*ptr,const uint8_t*m,int len,int source){
 State*s=ptr;if(len<1||len>3||pthread_mutex_trylock(&s->lock))return;
 if(len==3&&(m[0]&0xf0)==0x90&&m[2])s->held[m[1]&127]=++s->stamp;
 else if(len==3&&((m[0]&0xf0)==0x80||(m[0]&0xf0)==0x90))s->held[m[1]&127]=0;
 VstMidiEvent ev={.type=1,.byteSize=sizeof ev};memcpy(ev.midiData,m,len);
#if DRUMS
 if(len==3&&(m[0]&0xf0)==0x90&&m[2])ev.midiData[2]=64+(m[2]&127)/2;      /* a soft tap still lands: 64-127 */
#endif
 VstEvents events={.numEvents=1,.events={(VstEvent*)&ev}};
 AEffect*x=s->live.fx;x->dispatcher(x,25,0,0,&events,0);
 pthread_mutex_unlock(&s->lock);
}
/* keep tiny numbers from stalling the processor while an engine runs */
static uint64_t flush_on(void){uint64_t old=0;
#ifdef __aarch64__
 __asm__ volatile("mrs %0, fpcr":"=r"(old));__asm__ volatile("msr fpcr, %0"::"r"(old|(1u<<24)));
#endif
 return old;}
static void flush_off(uint64_t old){
#ifdef __aarch64__
 __asm__ volatile("msr fpcr, %0"::"r"(old));
#endif
 (void)old;}
static double cpu_now(void){struct timespec t;clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static void send(AEffect*x,int a,int b,int c){
 VstMidiEvent ev={.type=1,.byteSize=sizeof ev};ev.midiData[0]=a;ev.midiData[1]=b;ev.midiData[2]=c;
 VstEvents events={.numEvents=1,.events={(VstEvent*)&ev}};x->dispatcher(x,25,0,0,&events,0);
}
/* over the ceiling: instruments drop their oldest note, then rest; effects pass the dry signal and try again */
static void guard(State*s,AEffect*x,float used){
 s->load+=(used-s->load)*.06f;
 if(s->cool)s->cool--;
 if(s->load<=s->ceiling){s->hot=0;return;}
 s->hot++;
 if(!FX&&!s->cool){
  int oldest=-1,count=0;for(int n=0;n<128;n++)if(s->held[n]){count++;if(oldest<0||s->held[n]<s->held[oldest])oldest=n;}
  if(count>1){send(x,0x80,oldest,0);s->held[oldest]=0;s->cool=24;s->hot=0;}
 }
 if(s->hot>(FX?100:200)){
  if(!FX){send(x,0xb0,123,0);send(x,0xb0,120,0);memset(s->held,0,sizeof s->held);}
  s->trips++;s->rest=FX&&s->trips>=3?-1:1033;s->hot=0;s->load=0;     /* 1033 blocks = 3 s */
 }
}
#if FX
/* Play-by-hand effects: Move's pads work their touch screen or their hold-down switches. Pads are numbered 68..99 from the
 * bottom left, eight to a row. A switch is on only while its pad is held, then goes back to where it was. */
typedef struct {const char*file;int x,y,n;struct{int i;float v;}pad[4];} Pads;
static const Pads pads[]={
#include "pads.h"
};
static const Pads*pads_of(int row){
 const char*f=strrchr(bank[row].file,'/');f=f?f+1:bank[row].file;
 for(unsigned k=0;k<sizeof pads/sizeof *pads;k++){size_t n=strlen(pads[k].file);if(!strncmp(f,pads[k].file,n)&&f[n]=='.')return &pads[k];}
 return NULL;
}
void move_audio_fx_on_midi(void*ptr,const uint8_t*m,int len,int source){
 State*s=ptr;if(!s||source!=4||len<3||m[1]<68||m[1]>99)return;   /* 4: the copy of the notes that is meant for effects */
 int on=(m[0]&0xf0)==0x90&&m[2],off=(m[0]&0xf0)==0x80||((m[0]&0xf0)==0x90&&!m[2]);
 uint32_t bit=1u<<(m[1]-68);
 if(on){atomic_store(&s->last_pad,m[1]-68);atomic_fetch_or(&s->pads,bit);}
 else if(off)atomic_fetch_and(&s->pads,~bit);
}
/* called with the lock held, before the engine runs */
static void play_pads(State*s,AEffect*x){
 const Pads*p=pads_of(s->live.index);uint32_t now=atomic_load(&s->pads);
 if(s->pad_fx!=x||s->pad_row!=s->live.index){s->pad_fx=x;s->pad_row=s->live.index;s->pad_was=0;s->pad_on=0;s->pad_at=-1;}
 if(!p)return;
 if(p->x>=0){
  int at=-1;
  if(now){at=atomic_load(&s->last_pad);if(!(now>>at&1))at=__builtin_ctz(now);}
  if(at!=s->pad_at){
   s->pad_at=at;
   x->setParameter(x,p->x,at<0?0:.02f+.96f*(at%8)/7);x->setParameter(x,p->y,at<0?0:.02f+.96f*(at/8)/3);
  }
  return;
 }
 for(int k=0;k<p->n;k++){
  int was=s->pad_was>>k&1,is=now>>k&1,i=p->pad[k].i;
  if(is==was||i>=x->numParams)continue;
  if(is){s->pad_keep[k]=x->getParameter(x,i);x->setParameter(x,i,p->pad[k].v);}
  else x->setParameter(x,i,s->pad_keep[k]);
 }
 s->pad_was=now;
}
#endif
static void render(void*ptr,int16_t*buf,int frames){
 State*s=ptr;if(frames<1)return;
 if(!FX)memset(buf,0,frames*4u);
 if(pthread_mutex_trylock(&s->lock))return;
 AEffect*x=s->live.fx;
 if(s->rest){                    /* over the CPU ceiling: an effect stays dry, an instrument silent */
  if(s->rest>0)s->rest--;
  pthread_mutex_unlock(&s->lock);return;
 }
 if(s->au_left&&!--s->au_left&&!s->held[s->au_note])send(x,0x80,s->au_note,0);
 uint64_t fp=flush_on();double began=cpu_now();int total=frames,broken=0;
#if FX
 play_pads(s,x);
#endif
 if(FX&&host_api&&host_api->get_clock_status)timeinfo.flags=(timeinfo.flags&~2)|(host_api->get_clock_status()==2?2:0);
 if(host_api&&host_api->get_bpm){float bpm=host_api->get_bpm();if(bpm>0)timeinfo.tempo=bpm;}
 timeinfo.pos+=frames;timeinfo.ppq+=frames/44100.0*timeinfo.tempo/60;timeinfo.bar=floor(timeinfo.ppq/4)*4;
 while(frames>0){
  int n=frames>128?128:frames;
  float l[128],r[128],a[128]={0},b[128]={0},*in[]={l,r},*out[]={a,b};
  for(int i=0;i<n;i++){
   l[i]=buf[2*i]/32768.f;r[i]=buf[2*i+1]/32768.f;
   if(x->numInputs==1)l[i]=(l[i]+r[i])*.5f;
  }
  x->processReplacing(x,in,out,n);
  float gain=4*s->k.level*s->k.level*bank[s->live.index].trim;
  for(int i=0;i<n;i++){
   float v0=out[0][i]*gain,v1=out[x->numOutputs==2][i]*gain;
   if(!isfinite(v0)){v0=0;broken=1;}
   if(!isfinite(v1)){v1=0;broken=1;}
#if DRUMS
   /* drum hits keep their punch: only the very tips are rounded off, and one pad never turns the others down */
   if(fabsf(v0)>.75f)v0=copysignf(.75f+.23f*tanhf((fabsf(v0)-.75f)/.23f),v0);
   if(fabsf(v1)>.75f)v1=copysignf(.75f+.23f*tanhf((fabsf(v1)-.75f)/.23f),v1);
#else
   /* look-ahead limiter: the gain is already down when a peak arrives, so nothing is squared off */
   int p=s->lp;float peak=fmaxf(fabsf(v0),fabsf(v1)),low=1,sum=0;
   s->lw[p]=peak>.89f?.89f/peak:1;s->ld[p][0]=v0;s->ld[p][1]=v1;
   for(int j=0;j<LA;j++)low=fminf(low,s->lw[j]);
   s->lr=fminf(low,s->lr+(1-s->lr)*.00015f);s->lh[p]=s->lr;     /* ~150 ms back */
   for(int j=0;j<LA;j++)sum+=s->lh[j];
   p=s->lp=(p+1)%LA;
   v0=fmaxf(-.999f,fminf(.999f,s->ld[p][0]*(sum/LA)));v1=fmaxf(-.999f,fminf(.999f,s->ld[p][1]*(sum/LA)));
#endif
   buf[2*i]=(int16_t)lrintf(v0*32767);buf[2*i+1]=(int16_t)lrintf(v1*32767);
  }
  frames-=n;buf+=2*n;
 }
 if(broken&&++s->bad>20){x->dispatcher(x,12,0,0,NULL,0);x->dispatcher(x,12,0,1,NULL,0);s->bad=0;}   /* stuck on bad numbers: restart it */
 guard(s,x,(float)((cpu_now()-began)*44100.0/total));
 flush_off(fp);
 pthread_mutex_unlock(&s->lock);
}
static int error(void*p,char*b,int l){return snprintf(b,l,"%s",((State*)p)->failed?"Engine failed to load":"");}
typedef struct {
 uint32_t version;
 __typeof__(&create) make; __typeof__(&destroy) release;
#if FX
 __typeof__(&render) process;
#else
 __typeof__(&midi) note;
#endif
 __typeof__(&set) write; __typeof__(&get) read;
#if FX
 __typeof__(&midi) note;
#else
 __typeof__(&error) err; __typeof__(&render) process;
#endif
} API;
#if FX
API*move_audio_fx_init_v2(const void*h){host_api=h;static API a={2,create,destroy,render,set,get,midi};return &a;}
#else
API*move_plugin_init_v2(const void*h){host_api=h;static API a={2,create,destroy,midi,set,get,error,render};return &a;}
#endif
