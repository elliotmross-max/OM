#!/usr/bin/env python3
"""Turns each engine's original screen (its own skin scripts, MIT) into a small web version."""
import sys,os,json,subprocess,pathlib,shutil,re,concurrent.futures as cf
from PIL import Image
G=pathlib.Path('/home/claude/greasycratez');HERE=pathlib.Path(__file__).parent;OUT=HERE/'skins';RAW=pathlib.Path('/tmp/dxwork/skin')
AUDIT=json.load(open(HERE/'gc/audit.json'))
ENV=dict(os.environ,MPC_SDK=str(G/'_sdk'))
def make(repo):
    d=RAW/repo;out=d/'out';d.mkdir(parents=True,exist_ok=True)
    script=next((p for n in ('make_skin','dyn_skin','build_skin','*_skin') for p in sorted((G/repo/'tools').glob(n+'.py'))),G/repo/'tools/make_skin.py')
    if not (out/'TUI.json').is_file():
        if not script.is_file():return repo,'no script'
        p=subprocess.run(['qemu-aarch64-static','-L','/usr/aarch64-linux-gnu',str(RAW/'host_sim'),str(G/'_build'/f'{repo}.so'),'dump'],capture_output=True,timeout=600)
        (d/'params.json').write_bytes(p.stdout)
        try:r=subprocess.run(['python3',str(HERE/'skinrun.py'),str(script),str(d/'params.json'),str(out),'--preview',str(d/'prev')],capture_output=True,text=True,timeout=900,env=ENV)
        except subprocess.TimeoutExpired:return repo,'timeout'
        if not (out/'TUI.json').is_file():return repo,(r.stderr.strip().split('\n') or ['?'])[-1][:150]
    try:return repo,convert(repo,out)
    except Exception as e:return repo,'convert: %r'%e
def convert(repo,out):
    t=json.load(open(out/'TUI.json'))['pageData'];dest=OUT/repo
    if dest.exists():shutil.rmtree(dest)
    dest.mkdir(parents=True)
    defs={x['key']:x['value'] for x in t['componentDefinitions'].get('localComponentDefinitions',[])}
    images={};unknown=set()
    def img(name,frames=1):
        if not name or not (out/name).is_file():return None
        if name not in images:
            im=Image.open(out/name).convert('RGBA');w,h=im.size;new=re.sub(r'\.png$','',name)+'.webp'
            alpha=im.getextrema()[3][0]<255
            if not alpha:im=im.convert('RGB')
            per=0
            if h>16000 and frames>1:          # too tall for one picture: lay the frames out in columns
                fh=h//frames;per=16000//fh;grid=Image.new(im.mode,(w*((frames+per-1)//per),per*fh))
                for k in range(frames):grid.paste(im.crop((0,k*fh,w,(k+1)*fh)),((k//per)*w,(k%per)*fh))
                im=grid
            im.save(dest/new,quality=78,method=4)
            images[name]=(new,w,h,per)
        new,w,h,per=images[name];return [new,w,h]+([per] if per else [])
    def param(v):
        m=re.fullmatch(r'(?:ResetOnGestureEnd/)?Parameter (\d+)',v or '');return int(m[1]) if m else None
    def walk(items,ox,oy,remap,conds,depth):
        res=[]
        for c in items:
            cd=c['componentData'];typ=cd['type'];data=cd.get('data',{});b=c['bounds']
            x,y,w,h=[float(v) for v in b['bounds'].split()];x+=ox;y+=oy
            if b.get('whenVisible')=='WhenFocussed':continue
            own=dict(remap)
            for m in c.get('handle remapping',{}).get('map',[]):own[m['key']]=remap.get(m['value'],m['value'])
            when=list(conds)
            for s in b.get('additionalInvalidatingHandles',[]):
                m=re.fullmatch(r'IndexedEnabling/(\d+)/(\d+)/(.+)',s)
                if m and param(own.get(m[3],m[3])) is not None:when.append([param(own.get(m[3],m[3])),int(m[1]),int(m[2])])
            h_=lambda key='handleName':param(own.get(data.get(key),data.get(key)))
            box=[round(x),round(y),round(w),round(h)];it=None
            if typ in defs:
                if depth<4:res+=walk(defs[typ]['componentsData'],x,y,own,when,depth+1)
                continue
            if typ=='Image':
                film=data.get('imageType')=='FilmStrip';i=img(data.get('image'),data.get('numFrames',1) if film else 1)
                if i:it={'t':'f' if film else 'i','img':i,'p':h_() if film else None,'n':data.get('numFrames',1)}
            elif typ=='Knob':
                i=img(data.get('filmStrip'),data.get('numFrames',1))
                if i:it={'t':'k','img':i,'p':h_(),'n':data.get('numFrames',1),'inv':bool(data.get('invert'))}
            elif typ=='Button':
                it={'t':'b','on':img(data.get('onImage')),'off':img(data.get('offImage')),'p':h_(),'id':data.get('buttonId',1),'n':data.get('numButtonsInGroup',1),'g':data.get('gestureBehaviour','')}
            elif typ=='Label':
                st=data.get('textStyle',{});col=st.get('colour','ffffffff')
                it={'t':'l','p':h_(),'k':data.get('type'),'c':'#'+col[2:],'s':st.get('font',{}).get('height',20),'j':st.get('justification',''),'text':data.get('text','')}
            elif typ=='XYPad':
                it={'t':'x','x':h_('xPositionHandle'),'y':h_('yPositionHandle'),'img':img(data.get('image')),'reset':'ResetOnGestureEnd' in data.get('xPositionHandle',''),'look':b.get('acceptsHWFocus')=='No'}
            elif typ in('Focus','KnobOverlay','MenuOverlay'):continue
            else:unknown.add(typ);continue
            if it:
                it['r']=box
                if when:it['w']=when
                res.append(it)
        return res
    pages=[]
    for tab in t['tabs']:
        cd=tab['componentDefinition'];bg=cd['backgroundData']['unfocussed']
        pages.append({'name':tab.get('tabName',''),'bg':img(bg.get('image')),'colour':'#'+bg.get('colour','ff000000')[2:],'items':walk(cd['componentsData'],0,0,{},[],0)})
    used={it[k] for pg in pages for it in pg['items'] for k in('p','x','y') if it.get(k) is not None}
    used|={w[0] for pg in pages for it in pg['items'] for w in it.get('w',[])}
    have={p['i']:p for p in AUDIT[repo]['params']}
    params={i:{'v':round(have[i]['v'],4),'n':have[i]['n'],'o':[[round(v,4),d] for v,d in have[i].get('opt',[])]} for i in used if i in have}
    try:
        dumped=json.load(open(out.parent/'params.json'));dumped=dumped['params'] if isinstance(dumped,dict) else dumped
        for q in dumped:
            if q['index'] in params and q.get('choices'):params[q['index']]['c']=q['choices']
    except Exception:pass
    (dest/'skin.json').write_text(json.dumps({'w':1280,'h':628,'pages':pages,'params':params},separators=(',',':')))
    shutil.copy(G/repo/'LICENSE',dest/'LICENSE.txt')
    size=sum(f.stat().st_size for f in dest.iterdir())
    return 'ok %d KB%s'%(size//1024,' unknown:%s'%sorted(unknown) if unknown else '')
if __name__=='__main__':
    repos=sys.argv[1:]
    with cf.ThreadPoolExecutor(2) as ex:
        for repo,r in ex.map(make,repos):print(repo,r,flush=True)
