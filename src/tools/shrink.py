"""Stores every screen picture at 3/4 size (the browser stretches it back), to keep the downloads small."""
import json,pathlib,sys,io
from PIL import Image
S=.75
for d in sorted(pathlib.Path(__file__).parent.joinpath('skins').iterdir()):
    f=d/'skin.json';j=json.loads(f.read_text())
    if j.get('small'):continue
    frames={}
    for pg in j['pages']:
        for it in pg['items']:
            if it.get('img') and it['t'] in('f','k'):frames[it['img'][0]]=(it['n'],it['img'])
    for p in d.glob('*.webp'):
        im=Image.open(p);im.load();n,meta=frames.get(p.name,(1,None));W,H=im.size
        if n>1:
            per=meta[3] if len(meta)>3 else n;cols=(n+per-1)//per;fw=W//cols;fh=H//per
            a,b=max(1,round(fw*S)),max(1,round(fh*S));out=Image.new(im.mode,(a*cols,b*per))
            for c in range(cols):
                for r in range(per):out.paste(im.crop((c*fw,r*fh,(c+1)*fw,(r+1)*fh)).resize((a,b),Image.LANCZOS),(c*a,r*b))
        else:out=im.resize((max(1,round(W*S)),max(1,round(H*S))),Image.LANCZOS)
        buf=io.BytesIO();out.save(buf,'WEBP',quality=70,method=5)
        if buf.tell()<p.stat().st_size:p.write_bytes(buf.getvalue())
    j['small']=1;f.write_text(json.dumps(j,separators=(',',':')))
