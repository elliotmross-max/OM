# level corrections from lvl_*.txt.  built_trims.json is what the measured build already applied:
# the measurements include it, so it is divided out before working out the new value.
import json,collections,math
BUILT=json.load(open('built_trims.json'))
out={}
for m in ['om_instruments','om_drums','om_fx']:
    d=collections.defaultdict(list)
    for l in open(f'lvl_{m}.txt'):
        f=l[2:].strip().split('|');b=BUILT.get(f'{m}/{f[0]}',1.0)
        d[f[0]].append([float(x)/b for x in f[4:8]])
    for k,v in d.items():
        v=[x for x in v if x[0]>.003 and x[2]>.003 and x[1]>1e-4] or ([] if m!='om_fx' else v)
        if not v:continue
        p1=max(x[0] for x in v);r1=sorted(x[1] for x in v)[len(v)//2];p2=max(x[2] for x in v)
        db=20*math.log10(r1+1e-9)
        if m=='om_instruments':t=min(10**((-19-db)/20),1.3/p2,.8/p1,4.0)
        elif m=='om_drums':t=min(1.25/p1,1.7/p2,4.0)
        else:
            t=10**((-18-db)/20)
            if .75<t<1.33:t=1.0
            t=min(max(t,.3),2.5)
        out[f'{m}/{k}']=round(t,3)
# by ear and by peak test: three quiet kits up, upright bass up 5 dB, vibraphone re-set for its new headroom
for k,x in [('om_drums/circuit-kits',1.6),('om_drums/workshop',1.5),('om_drums/alchemy-kit',1.3),('om_instruments/upright-bass',1.75),('om_instruments/vibraphone',1.8)]:
    if k in out:out[k]=round(out[k]*x,3)
json.dump(out,open('trims.json','w'),indent=1)
for m in ['om_instruments','om_drums','om_fx']:
    v=sorted(x for k,x in out.items() if k.startswith(m));print(m,len(v),v[0],v[len(v)//2],v[-1])
print({k:out[k] for k in ['om_drums/kit-1','om_drums/kit-5','om_drums/workshop','om_instruments/grand-piano','om_instruments/upright-bass']})
