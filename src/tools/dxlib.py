#!/usr/bin/env python3
"""Sorts a pile of DX7 .syx files into type banks for OM Instruments. Personal library: never published."""
import sys,re,pathlib,collections,shutil
src,out=pathlib.Path(sys.argv[1]),pathlib.Path(sys.argv[2])
TYPES=[('E Piano',r'E\.? ?PIANO|E\.? ?PNO|EPIANO|RHODES?|WURL|ELEC.?P|E ?GRAND|TINE|CP.?[78]0|DX ?PIANO'),
 ('Piano',r'PIANO|PIAN|PNO|GRAND|HONKY'),
 ('Clav and Harpsi',r'CLAV|HARPSI|HPSCH|CEMBAL|CLAVI'),
 ('Organ',r'ORGAN|ORGN|^ORG|HAMMOND|B-?3\b|PIPES?\b|ACCORD|HARMONIUM'),
 ('Bass',r'BASS|BAS\b|^BS[ .\-]|SUBB'),
 ('Brass',r'BRASS|BRS|HORN|TRUMP|TRMP|TRPT|TUBA|TROMB|BONE'),
 ('Strings',r'STRING|STRG|STRNG|VIOLIN|VIOLA|CELLO|ORCH|FIDDLE|CONTRAB'),
 ('Woodwind',r'FLUTE|FLT|SAX|CLAR|OBOE|BASSOON|PICCOL|WHISTL|RECORDER|PANPIP|PAN ?FL|HARMONICA|SHAKU|REED|WIND'),
 ('Pad and Choir',r'PAD\b|CHOIR|VOICE|VOX|AH+S\b|OOH|ATMOS|HEAVEN|ANGEL|AIR\b|SPACE|DREAM|WARM|SWEEP'),
 ('Bells and Mallets',r'BELL|VIBE|VIBRA|MARIM|XYLO|GLOCK|CHIME|CELEST|KALIMB|MUSIC ?BOX|GAMEL|TUBULAR|CRYSTAL|GLASS|MALLET|STEEL ?DR'),
 ('Guitar and Plucked',r'GUITAR|GUIT|GTR|HARP\b|BANJO|SITAR|KOTO|LUTE|PLUCK|MANDOL|ZITHER|SHAMIS'),
 ('Synth Lead',r'LEAD|SYNTH|SYN[\b\- .]|SOLO|SQUARE|SAW|MOOG|PROPHET|OBERH|SYNC'),
 ('Drums and Percussion',r'DRUM|SNARE|KICK|TOM\b|TOMS|HAT\b|CYMB|PERC|CONGA|BONGO|TIMPAN|CLAP|COWBELL|BLOCK|GONG|TABLA|SHAKER'),
 ('Effects',r'FX|SFX|EFFECT|NOISE|WAVE|WIND|THUNDER|RAIN|LASER|UFO|ALIEN|EXPLO|HELI|TRAIN|BIRD|SIREN|ZAP|ROBOT|GUN'),
 ('Other',r'')]
def voices(data):
    found=False;i=0
    while (i:=data.find(b'\xf0\x43',i))>=0:
        if data[i+3:i+6]==b'\x09\x20\x00' and len(data)>=i+6+4096:
            found=True
            for k in range(32):yield data[i+6+k*128:i+6+(k+1)*128]
            i+=4102
        else:i+=2
    if not found and len(data)%4096==0:
        for k in range(len(data)//128):yield data[k*128:(k+1)*128]
def sound(v):
    if len(v)!=128 or any(b>127 for b in v):return False
    name=v[118:128].decode('ascii','replace').strip()
    if not name or re.search(r'INIT.?VOICE|^INIT\b|^NULL|^EMPTY|^BLANK|^-+$',name.upper()) or not re.search('[A-Za-z0-9]',name):return False
    if any(b<32 or b>126 for b in v[118:128]):return False
    for o in range(6):
        p=v[o*17:(o+1)*17]
        if any(x>99 for x in p[:11]) or p[14]>99 or p[16]>99:return False
    return any(v[o*17+14] for o in range(6))
seen={};files=0
for f in sorted(p for p in src.rglob('*') if p.is_file() and p.suffix.lower()=='.syx'):
    files+=1
    for v in voices(f.read_bytes()):
        if sound(v) and v[:118] not in seen:seen[v[:118]]=v
kinds=collections.defaultdict(list)
for v in seen.values():
    name=v[118:128].decode('ascii').upper()
    kinds[next(t for t,rx in TYPES if re.search(rx,name))].append(v)
if out.exists():shutil.rmtree(out)
out.mkdir(parents=True)
order=['Bass','E Piano','Piano','Organ','Clav and Harpsi','Brass','Strings','Woodwind','Guitar and Plucked','Bells and Mallets','Synth Lead','Pad and Choir','Drums and Percussion','Effects','Other']
index=[];total=0
for n,t in enumerate(order,1):
    vs=sorted(kinds[t],key=lambda v:(v[118:128].decode('ascii').strip().upper(),v[:118]))
    if not vs:continue
    banks=(len(vs)+31)//32
    for b in range(banks):
        chunk=vs[b*32:(b+1)*32];chunk+=[chunk[-1]]*(32-len(chunk))
        body=b''.join(chunk)
        (out/f'{n:02d} {t} {b+1:03d}.syx').write_bytes(b'\xf0\x43\x00\x09\x20\x00'+body+bytes([(-sum(body))&0x7f,0xf7]))
    index.append(f'{t}\t{banks}\t{n}');total+=banks
    print(f'{t:22} {len(vs):6} voices {banks:4} banks')
(out/'index.txt').write_text('\n'.join(index)+'\n')
print(files,'files',len(seen),'voices',total,'banks')
assert total<=1499
