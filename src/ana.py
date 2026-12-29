import sys,collections,math
for m in ['om_instruments','om_drums','om_fx']:
    d=collections.defaultdict(list)
    for l in open(f'lvl_{m}.txt'):
        f=l[2:].strip().split('|');d[f[0]].append((f[1],int(f[2]),int(f[3]),*map(float,f[4:])))
    print('==',m,len(d))
    for k,v in d.items():
        p1=max(x[3] for x in v);r1=sorted(x[4] for x in v)[len(v)//2];p2=max(x[5] for x in v);r2=sorted(x[6] for x in v)[len(v)//2];c=max(x[7] for x in v)
        print(f'{v[0][0][:20]:20} pk1 {p1:6.2f} rms1 {20*math.log10(r1+1e-9):6.1f} pk2 {p2:6.2f} rms2 {20*math.log10(r2+1e-9):6.1f} cpu {c:.2f}')
