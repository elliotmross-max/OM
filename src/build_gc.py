# Builds the three OM modules around the compiled plugin engines.  --x86 is not possible: engines are ARM64.
import json,os,re,shutil,subprocess,sys,tarfile,pathlib
import storemeta,padmap
from functools import lru_cache
P=pathlib.Path
here=P(__file__).parent.resolve()
sys.path.insert(0,str(here));sys.path.insert(0,str(here.parent/'gc'))
import names,knobs,cats,presets,more
STAGE=P(__import__('os').environ.get('OM_PORTS_BUILT','/home/claude/rh/stage'));PORTSRC=P(__import__('os').environ.get('OM_PORTS_SRC','/home/claude/rh/src'))
PORTNAMES=json.load(open(here.parent/'gc/portnames.json'))
G=P(__import__('os').environ.get('OM_ENGINES','/home/claude/greasycratez'))
VERSION='0.7.5'
BUILT=__import__('time').strftime('%Y-%m-%dT%H:%M:%SZ',__import__('time').gmtime())
def run(*a):return subprocess.run(a,check=True,capture_output=True,text=True).stdout
AUDIT=json.load(open(here.parent/'gc/audit.json'))
TRIMS=json.load(open(here/'trims.json')) if (here/'trims.json').is_file() else {}
NEW=dict(bowz=('Bowed Strings','Morph,Pressure,Position,Vibrato,Attack,Release'),flutez=('World Flutes','Flute,Breath,Angle,Vibrato,Attack,Release'),
 pluckz=('World Strings','Instrument,Sustain,Pick Place,Pick Edge,Sympathy,Jawari Buzz'),thereminz=('Air Theremin','Waveform,Glide,Vibrato,Brightness,Echo,Hall'))
RENAMED={'acidgenez':'Acid Line'}
# switched off for good: patterns, arpeggiators, auto strum, self-play.  name -> the option to hold
LOCKS={'acidgenez':{'Play':'Keys'},'strumz':{'Rhythm':'Stop','Auto Strum':'Off'},'strumzsadboi':{'Rhythm':'Stop','Auto Strum':'Off'},
 'chordz':{'Perform':'Block','Hold':'Off'},'chipcore':{'Run':'Off'},'hypernova':{'Arp On':'Off','Arp Latch':'Off'},
 'juicez':{'Arp':'Off','Sequencer':'OFF 0'},'magmaz':{'Seq Run':'Off'},'monoz':{'Arp':'Off','Seq':'Off'},'revolver':{'Seq Start/Stop':'Off'},
 'stationz':{'Arp':'Off','Arp Latch':'Off'},'undertonez':{'Rhythm 1 To':'Off','Rhythm 2 To':'Off','Rhythm 3 To':'Off','Rhythm 4 To':'Off'},
 'voltz':{'Touch Arp':'Off','Hold Drone':'Off','Seq Trig':'Key Note','Seq->Pitch':0.0},'wavez':{'Arp':'Off','Arp Hold':'Off'},'pluckz':{'Drone Hold':'Off'},'greasydrumz':{'Run':'Off'}}
# instruments and drum kits from the Hortator ports: (category, our name)
PORT_SYNTHS={'cs1':('Analog Synth','Pocket Mono'),'fm106':('Analog Synth','Chorus Poly'),'prophet':('Analog Synth','Five Voice Poly'),
 'obervave':('Analog Synth','Twin Section Poly'),'s1vave':('Analog Synth','Sub Square Mono'),'fmini':('Digital Synth','Four Track Mini'),
 'guru600':('Digital Synth','Machine Six'),'mono2k':('Digital Synth','Machine Mono'),'kwasub':('Bass','Dual Engine Sub')}
PORT_DRUMS={'hortator':('Synth Drums','Workshop'),'kwasub-kit':('Synth Drums','Sub Kit'),'elixir':('Synth Drums','Alchemy Kit')}
DRUM_ROWS={'drumz':'Live Room Kits','machinez':'Rhythm Machines','tribaldrumz':'Circuit Kits','handz':'Hand Drums'}
LOCKS.update(more.LOCKS)
LOCKS['electricz']={'Play':'Notes','Song':'Off'}
LOCKS.update({'port-obervave':{'ARP':'OFF'},'port-prophet':{'STRUM':'OFF','HOLD':'OFF'},'port-fmini':{'HOLD':'OFF'},'port-guru600':{'HOLD':'OFF'},
 'port-fm106':{'Native Arp Enable':'0'},'port-mono2k':{'ARP MODE':'OFF'},'port-kwasub':{'PLAY':'0'}})
def port_presets(p):
    info_=PORTNAMES[p];top=info_['max'];out=[]
    first=AUDIT['port-'+p]['params'][0]['n']
    for k,n in enumerate(info_['names']):
        if p in more.SKIP_PORT and k in more.SKIP_PORT[p]:continue
        out.append((text(n if not n.isdigit() else f'Factory {k+1}'),{first:k/top if top else 0.0}))
    return out
HIDE=re.compile(r'^Unused$|^(Volume|Master Vol.*)$|MPE|\bArp\b|^Seq|Sequencer|\bROM\b|^Finger \d|^String \d Swing|^Bow (Along|Across|Travel|Place|Stroke|In Hand)|\bPage\b|\bDemo\b|^Pin SEQ|^Seq->|^Rhythm( \d)?( To)?$|^Pattern$|^Auto Strum$|^Pad Strum$|^Run$')
NUMBER=re.compile(r'^[-+]?\d+(\.\d+)?\s*(%|ms|s|Hz|kHz|dB|st|ct|x)?$')
def meta(repo):return json.load(open(G/repo/'plugin.json'))
def info(repo):return {p['i']:p for p in AUDIT[repo]['params']} if repo in AUDIT else {}
def text(s):return re.sub(r'[^ -~]','',s).replace('"','').replace('\\','')[:31]
def options(p):
    o=p.get('opt') or []
    if len(o)<2 or (len(o)>12 and all(NUMBER.match(d) for _,d in o)):return None
    at=[v for v,_ in o];out=[]
    for k,(v,d) in enumerate(o):
        out.append((text(d) or str(k+1),0.0 if k==0 else 1.0 if k==len(o)-1 else (v+at[k+1])/2))
    return out
def held(repo,have):
    index={p['n']:i for i,p in have.items()};out=[]
    for name,want in LOCKS.get(repo,{}).items():
        if name not in index:sys.exit(f'{repo}: no parameter {name} to lock')
        o=options(have[index[name]]);v=want if isinstance(want,float) else dict(o or []).get(want)
        if v is None:sys.exit(f'{repo}: {name} has no option {want}: {o}')
        out.append((index[name],v))
    return out
def slug(s):return re.sub('[^a-z0-9]+','-',s.lower()).strip('-')
def cstr(s):return json.dumps(s)
class Bank:
    def __init__(self,module):self.module=module;self.code=[];self.rows=[];self.repos=[];self.n=0
    def add(self,label,repo,ident,program,six,cat,params=None,file=None,own=None,limit=64):
        k=self.n;self.n+=1
        have=params if params is not None else info(repo)
        locks=held(repo,have);fixed={i for i,_ in locks}
        if repo in padmap.KNOBS:
            byname={p['n']:i for i,p in have.items()};six=[byname[n] for n in padmap.KNOBS[repo]]
        if repo in padmap.EXTRA:own=padmap.EXTRA[repo]
        six=[i for i in dict.fromkeys(six) if i in have and i not in fixed][:6]
        rest=[i for i,p in have.items() if i not in six and i not in fixed and not HIDE.search(p['n']) and p['n'].strip() and len(p.get('opt') or [0,0])>1]
        listed=six+rest[:limit-len(six)]
        entries=[]
        for i in listed:
            p=have[i];o=options(p)
            keep=more.ONLY.get(repo,{}).get(p['n'])
            if keep:o=[q for q in o if q[0] in keep];assert len(o)==len(keep)
            cap=more.CAPS.get(repo,{}).get(p['n'])
            if o:
                self.code.append(f'static const char*const o{k}_{i}[]={{{",".join(cstr(d) for d,_ in o)}}};static const float v{k}_{i}[]={{{",".join("%.5ff"%v for _,v in o)}}};')
                entries.append(f'{{{i},{cstr(text(p["n"]))},{len(o)},o{k}_{i},v{k}_{i}}}')
            elif cap:
                self.code.append(f'static const float c{k}_{i}[]={{{cap:.5f}f}};')
                entries.append(f'{{{i},{cstr(text(p["n"]))},0,0,c{k}_{i}}}')
            else:entries.append(f'{{{i},{cstr(text(p["n"]))},0,0,0}}')
        def sets(name,pairs):
            self.code.append(f'static const Set {name}[]={{{",".join("{%d,%.5ff}"%q for q in pairs) or "{0,0}"}}};')
        if repo=='operatorz':       # the DX voice library goes first, so it sits on the knobs
            entries=['{590,"DX Type",-1,0,0}','{34,"DX Bank",-2,0,0}','{35,"DX Voice",-3,0,0}']+[e for e in entries if not e.startswith(('{34,','{35,','{590,'))]
        self.code.append(f'static const Param q{k}[]={{{",".join(entries) or "{0,0,0,0,0}"}}};')
        sets(f'l{k}',locks)
        starts=list(names.START.get(repo,{}).items());sets(f's{k}',starts)
        index={p['n']:i for i,p in have.items()};plist=[]
        for j,(pname,values) in enumerate(own or []):
            pairs=[]
            for name,v in values.items():
                if name=='@cutoff':name=have[229]['n']
                if name not in index:sys.exit(f'{label}: preset uses unknown parameter {name}')
                if isinstance(v,str):v=dict(options(have[index[name]]))[v]
                pairs.append((index[name],v))
            sets(f'x{k}_{j}',pairs);plist.append(f'{{{cstr(pname)},{len(pairs)},x{k}_{j}}}')
        self.code.append(f'static const Preset r{k}[]={{{",".join(plist) or "{0,0,0}"}}};')
        show=[]
        if label in more.SKIP:
            count,drop=more.SKIP[label];show=[j for j in range(count) if j not in drop]
            self.code.append(f'static const short h{k}[]={{{",".join(map(str,show))}}};')
        if file is None:file=f'plugins/{repo}/{repo}.so' if (G/repo/'Content').is_dir() else f'plugins/{repo}.so'
        trim=TRIMS.get(f'{self.module}/{ident}',1.0);pages=int(repo==names.DRUMS)
        self.rows.append((cat,label,f'{{{cstr(label)},{cstr(file)},{cstr(ident)},{{cat}},{program},{6 if repo=='operatorz' else len(six)},{len(entries)},q{k},{len(locks)},l{k},{len(starts)},s{k},{len(plist)},r{k},{trim:.4f}f,{pages},{len(show)},{f"h{k}" if show else 0},{int(repo in padmap.EXTRA)}}},'))
    def header(self,order):
        rows=sorted(self.rows,key=lambda r:(order.index(r[0]),order[0] and self.rank(r)))
        return ('typedef struct {int i;const char*name;int n;const char*const*opts;const float*vals;} Param;\n'
         'typedef struct {int i;float v;} Set;\ntypedef struct {const char*name;int n;const Set*set;} Preset;\n'
         'typedef struct {const char*name,*file,*id;int cat,program,knobs,nparams;const Param*params;int nlocks;const Set*locks;int nstarts;const Set*starts;int npresets;const Preset*presets;float trim;int pages;int nshow;const short*show;int extra;} Row;\n'
         +'\n'.join(self.code)+'\n#define NCAT %d\nstatic const char*const categories[]={%s};\nstatic const Row bank[]={\n'%(len(order),','.join(map(cstr,order)))
         +'\n'.join(r[2].replace('{cat}',str(order.index(r[0]))) for r in rows)+'\n};\n')
    def rank(self,r):
        for table in (cats.INSTRUMENTS,cats.EFFECTS):
            if r[0] in table and r[1] in table[r[0]]:return table[r[0]].index(r[1])
        return 0
def category(table,label):
    for c,members in table.items():
        if label in members:return c
    sys.exit(f'{label} is in no category')
OURS=dict(om_press=['Tone','Colour','Pressure','Attack','Release','Echo'],om_sampler=['Tone','Attack','Decay','Release','Warmth','Dynamics'],om_acoustic=['Tone','Ring','Position','Body','Attack','Release'])
def own_params(engine):
    out={i:{'i':i,'n':n} for i,n in enumerate(OURS[engine])}
    if engine=='om_acoustic':out[6]={'i':6,'n':'Noise'}
    return out
def rows(which):
    bank=Bank(which)
    if which=='om_instruments':
        for n,label in enumerate(RECORDED):
            bank.add(label,'om_sampler',slug(label),n,range(6),category(cats.INSTRUMENTS,label),params=own_params('om_sampler'),file='plugins/om_sampler/om_sampler.so',own=presets.PRESETS[label])
        for n,label in enumerate(ACOUSTIC):
            if label not in RECORDED:bank.add(label,'om_acoustic',slug(label),n,range(6),category(cats.INSTRUMENTS,label),params=own_params('om_acoustic'),file='plugins/om_acoustic.so',own=presets.PRESETS[label])
        for r,(cat,label) in more.RESTORED.items():
            if not any(label in v for v in cats.INSTRUMENTS.values()):cats.INSTRUMENTS[cat]=cats.INSTRUMENTS[cat]+[label]
        engines=[(r,RENAMED.get(r,l),knobs.MAIN[r]) for r,l in names.KEYS.items() if l]+[(r,l,k) for r,(l,k) in NEW.items()]
        for repo,label,main in engines:
            have=info(repo);index={p['n']:i for i,p in have.items()}
            missing=[w for w in main.split(',') if w not in index]
            if missing:sys.exit(f'{repo}: no parameter {missing}')
            own=presets.PRESETS.get(label)
            bank.add(label,repo,slug(label),0 if own else -1,[index[w] for w in main.split(',')],category(cats.INSTRUMENTS,label),own=own)
            bank.repos.append(repo)
        def plain(repo):
            fixed={i for i,_ in held(repo,info(repo))}
            return [i for i,p in info(repo).items() if i not in fixed and not HIDE.search(p['n']) and p['n'].strip() and len(p.get('opt') or [0,0])>1][:6]
        for repo,(cat,label) in more.INSTRUMENTS.items():
            bank.add(label,repo,slug(label),-1,plain(repo),cat);bank.repos.append(repo)
        for p,(cat,label) in PORT_SYNTHS.items():
            bank.add(label,'port-'+p,slug(label),0,plain('port-'+p),cat,file=f'plugins/port-{p}/port-{p}.so',own=port_presets(p))
            bank.repos.append('port-'+p)
        # the pad synth is in a category of its own at the very end, so no earlier sound moves to another row
        cats.INSTRUMENTS.pop('Pressure Play',None)
        bank.add('Pressure Synth','om_press',slug('Pressure Synth'),-1,range(6),'Pressure Play',params=own_params('om_press'),file='plugins/om_press.so')
        order=list(cats.INSTRUMENTS)+['Voices','Pressure Play']
    elif which=='om_fx':
        extra={r:l for members in more.EFFECTS.values() for r,l in members.items()}
        for c,members in more.EFFECTS.items():cats.EFFECTS[c]=cats.EFFECTS.get(c,[])+list(members.values())
        for repo,label in list(names.FX.items())+list(extra.items()):
            if not label or repo in more.DROPPED:continue
            m=meta(repo);six=[k['parameter'] for k in m.get('knobs',[])+m.get('shiftKnobs',[])] or list(info(repo))[1:7]
            own=more.PRESETS.get(repo)
            bank.add(label,repo,slug(label),0 if own else -1,six,category(cats.EFFECTS,label),own=own);bank.repos.append(repo)
        # in a category of its own at the very end, so no earlier effect moves to another row.
        # Its automatic fills stay off: it scratches only while a pad is held.
        cats.EFFECTS.pop('Scratch',None);LOCKS['chirpz']={'Fill':'Off'};more.SKIP['Scratch Deck']=(25,[17])
        m=meta('chirpz');at={p['n']:i for i,p in info('chirpz').items()}
        bank.add('Scratch Deck','chirpz',slug('Scratch Deck'),-1,[at[n] for n in ('Pattern','Reach','Rate','Grab','Cue','Scratch')],'Scratch');bank.repos.append('chirpz')
        order=list(cats.EFFECTS)+['Scratch']
    else:
        repo=names.DRUMS;index={p['n']:i for i,p in info(repo).items()}
        for n,label in enumerate(KITS):bank.add(label,repo,'kit-%d'%(n+1),n,[index[w] for w in KIT_KNOBS],'Kits',limit=80)
        bank.repos.append(repo);order=['Kits','Recorded Kits','Drum Machines','Synth Drums','Hand Percussion']
        for r,cat in more.DRUMS.items():
            have=info(r);fixed={i for i,_ in held(r,have)}
            six=[i for i,p in have.items() if i not in fixed and not HIDE.search(p['n']) and p['n'].strip()][:6]
            bank.add(DRUM_ROWS[r],r,slug(DRUM_ROWS[r]),-1,six,cat,limit=80);bank.repos.append(r)
        for p,(cat,label) in PORT_DRUMS.items():
            have=info('port-'+p);six=[i for i,q in have.items() if q['n'].strip() and q['n']!='Unused' and i>0][:6]
            bank.add(label,'port-'+p,slug(label),0,six,cat,file=f'plugins/port-{p}/port-{p}.so',own=port_presets(p),limit=80)
            bank.repos.append('port-'+p)
    return bank.header(order),len(bank.rows),bank.repos
def licences(repos):
    text=['Third-party code in this module. These notices must stay with it.\n']
    for r in repos:
        if r.startswith('port-'):
            d=PORTSRC/'ports'/('fm1-'+r[5:])
            for f in [d/'LICENSE']+sorted(d.glob('LICENSES/*'))+sorted(d.glob('UPSTREAM_NOTICES/**/*'))+[d/'SOURCE.json']:
                if f.is_file():text.append(f'\n===== {d.name}/{f.relative_to(d)} =====\n'+f.read_text(errors='replace'))
            continue
        files=[G/r/'LICENSE']+sorted((G/r).glob('third_party/**/LICENSE*'))+sorted((G/r).glob('third_party/**/COPYING*'))
        for f in files:
            if f.is_file():text.append(f'\n===== {f.relative_to(G)} (https://github.com/GreasyCratez/{r}) =====\n'+f.read_text(errors='replace'))
    for f in sorted((G/'_sdk').glob('LICENSE*')):text.append(f'\n===== mpc-plugin-builder-sdk =====\n'+f.read_text(errors='replace'))
    return ''.join(text)
ACOUSTIC=['Upright Bass','Grand Piano','Nylon Guitar','Steel Guitar','Concert Harp','Koto','Marimba','Vibraphone','Glockenspiel','Kalimba']
RECORDED=['Upright Bass','Grand Piano','Concert Harp','Marimba','Glockenspiel']
MODULES=[('om_instruments','OM Instruments','OMI',0),('om_drums','OM Drums','OMD',0),('om_fx','OM FX','OMF',1)]
def main():
    out=here/__import__('os').environ.get('OM_OUT','dist');only=sys.argv[1:]          # name modules to rebuild just those
    if not only:shutil.rmtree(out,ignore_errors=True)
    out.mkdir(exist_ok=True)
    for ident,name,abbrev,fx in MODULES:
        if only and ident not in only:continue
        shutil.rmtree(out/ident,ignore_errors=True)
        root=out/ident;(root/'plugins').mkdir(parents=True)
        table,count,repos=rows(ident)
        for r in repos:
            where=root/'plugins'
            if r.startswith('port-'):
                p=r[5:];(where/r/'module').mkdir(parents=True)
                shutil.copy(STAGE/p/(p+'.so'),where/r/(r+'.so'));shutil.copy(STAGE/p/'module/dsp.so',where/r/'module/dsp.so')
                continue
            if (G/r/'Content').is_dir():       # sample engines look for their files beside the nearest plugin.json
                where=where/r;where.mkdir(exist_ok=True)
                shutil.copytree(G/r/'Content',where/'Content');shutil.copy(G/r/'plugin.json',where)
            patched=here/'engines'/r/(r+'.so')
            shutil.copy(patched if patched.is_file() else G/'_build'/(r+'.so'),where/(r+'.so'))
        if ident=='om_instruments':
            run(sys.executable,'-m','ziglang','cc','-target','aarch64-linux-gnu.2.31','-mcpu=cortex_a72','-O3','-ffast-math','-shared','-fPIC','-fvisibility=hidden',str(here/'engines/om_acoustic.c'),'-o',str(root/'plugins/om_acoustic.so'),'-lm')
            run(sys.executable,'-m','ziglang','cc','-target','aarch64-linux-gnu.2.31','-mcpu=cortex_a72','-O3','-ffast-math','-shared','-fPIC','-fvisibility=hidden',str(here/'engines/om_press.c'),'-o',str(root/'plugins/om_press.so'),'-lm')
            s=root/'plugins/om_sampler';s.mkdir()
            run(sys.executable,'-m','ziglang','cc','-target','aarch64-linux-gnu.2.31','-mcpu=cortex_a72','-O3','-ffast-math','-shared','-fPIC','-fvisibility=hidden',str(here/'engines/om_sampler.c'),'-o',str(s/'om_sampler.so'),'-lm','-ldl')
            for f in sorted((here/'samples').glob('*.omsb')):shutil.copy(f,s)
            (s/'SAMPLES.txt').write_text('Recordings: VSCO 2 Community Edition by Versilian Studios, CC0 1.0 (public domain).\nhttps://github.com/sgossner/VSCO-2-CE\n')
        lines=[]
        if fx:
            byname=lambda r:{p['n']:i for i,p in info(r).items()}
            for r,(x,y) in padmap.XY.items():n=byname(r);lines.append(f'{{"{r}",{n[x]},{n[y]},0,{{{{0,0}}}}}}')
            for r,acts in padmap.HOLD.items():
                n=byname(r);lines.append(f'{{"{r}",-1,-1,{len(acts)},{{'+','.join(f'{{{n[a]},{float(v)}f}}' for a,v in acts)+'}}')
        (root/'pads.h').write_text(',\n'.join(lines)+'\n')
        (root/'bank.h').write_text(table)
        # browser page for Schwung's Remote UI: every sound by category, and all of its controls
        cats_=json.loads('['+re.search(r'categories\[\]=\{(.*?)\};',table).group(1)+']')
        sounds=[[n,int(c)] for n,c in re.findall(r'^\{"([^"]*)","[^"]*","[^"]*",(\d+),',table,re.M)]
        assert len(sounds)==count
        # each sound that has its engine's own screen is told which one
        worn={}
        for n,f in re.findall(r'^\{"([^"]*)","([^"]*)"',table,re.M):
            engine=pathlib.Path(f).stem;art=here.parent/'skins'/engine
            if (art/'skin.json').is_file():
                worn[n]=engine
                if not (root/'skins'/engine).exists():shutil.copytree(art,root/'skins'/engine)
        for s in sounds:
            if s[0] in worn:s.append(worn[s[0]])
        (root/'web_ui.html').write_text((here/'web/web_ui.html').read_text().replace('__CATALOG__',json.dumps(dict(title=name.upper(),cats=cats_,sounds=sounds),separators=(',',':'))))
        run('aarch64-linux-gnu-gcc','-std=gnu11','-O2','-shared','-fPIC','-Wall','-Wno-unused-parameter',str(here/'host_gc.c'),'-o',str(root/'dsp.so'),'-DFX=%d'%fx,'-DBUILT="%s"'%BUILT,*(['-DLAYOUT="drums"','-DDRUMS=1'] if ident=='om_drums' else ['-DLAYOUT="chromatic"'] if ident=='om_instruments' else []),'-I'+str(root),'-I'+str(here),'-pthread','-ldl','-lm')
        if fx:shutil.copy(root/'dsp.so',root/(ident+'.so'))
        for lib in root.rglob('*.so'):
            newer=[l.split()[-1] for l in run('aarch64-linux-gnu-objdump','-T',str(lib)).splitlines() for v in re.findall(r'GLIBC_2\.(\d+)',l) if int(v)>34]
            if newer:sys.exit(f'{lib.name} needs a newer system library than Move has: {newer}')
        (root/'LICENSES.txt').write_text(licences(repos))
        level=[dict(name='Level',key='level',type='float',min=0,max=1,step=.01,default=.5)]
        caps=dict(component_type='audio_fx' if fx else 'sound_generator',chainable=True,audio_in=bool(fx),audio_out=True,midi_in=True,midi_out=False,note_driven=not fx,chain_params=level)
        if fx:caps['requires_continuous_processing']=True
        m=dict(id=ident,name=name,abbrev=abbrev,version=VERSION,author='Moongriffin',description={'om_instruments':'Melodic instruments','om_drums':'Drum kits for a Drum Rack track','om_fx':'Effects'}[ident],api_version=2,dsp='dsp.so',capabilities=caps)
        if not fx:
            m['ui']='ui.js'
        storemeta.write(root,ident)
        (root/'module.json').write_text(json.dumps(m,indent=2))
        (root/'bank.h').unlink()
        with tarfile.open(out/f'{ident}-{VERSION}.tar.gz','w:gz') as tar:tar.add(root,arcname=ident)
        print(ident,count,'sounds',round((out/f'{ident}-{VERSION}.tar.gz').stat().st_size/1e6,1),'MB')
KITS=['Basement','Depot','Fluid','Rolling','Dusty Bap','Cellar Trap','Two Step','Midnight Floor','Rim Room','Chrome','Slipped','Ring Grime','Echo Wreck','Cross Talk','Clear Stream','Dust Signal','Tin Spark']
KIT_KNOBS=['Kick Tune','Kick Decay','Snare Tune','Snare Decay','Hat Decay','Drive']
if __name__=='__main__':main()
