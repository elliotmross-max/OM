# one double-click installer per module
import pathlib,sys,re
here=pathlib.Path(__file__).parent
V=re.search(r"VERSION='([^']+)'",(here/'build_gc.py').read_text()).group(1)
out=pathlib.Path('/mnt/user-data/outputs/OM-install');out.mkdir(parents=True,exist_ok=True)
MODS=[('om_instruments','OM Instruments','sound_generators',800000,True),('om_drums','OM Drums','sound_generators',300000,False),('om_fx','OM FX','audio_fx',300000,True)]
ASK='''echo "Show a small notice on Move when new GreasyCratez engines are published? (Move checks over Wi-Fi.)"
read -r -p "Turn update notices on? [Y/n] " answer
case "$answer" in [nN]*) notices="touch /data/UserData/schwung/om-updates-off";; *) notices="rm -f /data/UserData/schwung/om-updates-off";; esac
'''
for ident,name,kind,need,asks in MODS:
    script=f'''#!/bin/bash
# Installs {name} {V} on Move over Wi-Fi, then restarts Move.  Only this module is changed.
cd "$(dirname "$0")" || exit 1
{ASK if asks else 'notices=true'+chr(10)}install() {{
  ssh ableton@move.local 'free=$(df -k /data/UserData | awk "NR==2{{print \\$4}}"); echo "Free space on Move: $((free/1024)) MB"; [ "$free" -gt {need} ] || {{ echo "Not enough space: {need//1000} MB needed"; exit 1; }}' &&
  scp {ident}-{V}.tar.gz ableton@move.local:/data/UserData/ &&
  ssh ableton@move.local 'set -e
M=/data/UserData/schwung/modules/{kind}
mkdir -p $M /data/UserData/om-new
tar -xzf /data/UserData/{ident}-{V}.tar.gz -C /data/UserData/om-new
rm /data/UserData/{ident}-{V}.tar.gz
rm -rf /data/UserData/{ident}-before-*
if [ -d $M/{ident} ]; then mv $M/{ident} /data/UserData/{ident}-before-{V}; fi
mv /data/UserData/om-new/{ident} $M/{ident}
rmdir /data/UserData/om-new' &&
  ssh ableton@move.local "$notices; sh /data/UserData/schwung/restart-move.sh"
}}
if install; then echo "Done. Move is restarting."; else echo "Install FAILED - copy the lines above."; fi
read -r -p "Press Return to close."
'''
    f=out/f'Install {name} {V}.command';f.write_text(script);f.chmod(0o755)
    print(f.name)

names=[f'Install {n} {V}.command' for _,n,*_ in MODS]
allf=out/f'Install all OM {V}.command'
allf.write_text(f"""#!/bin/bash
# Installs all three OM modules {V}, with update notices on, then restarts Move once.
cd "$(dirname "$0")" || exit 1
ssh ableton@move.local 'free=$(df -k /data/UserData | awk "NR==2{{print \\$4}}"); echo "Free space on Move: $((free/1024)) MB"; [ "$free" -gt 1400000 ] || {{ echo "Not enough space: 1400 MB needed"; exit 1; }}' &&
scp """+' '.join(f'{m[0]}-{V}.tar.gz' for m in MODS)+f""" ableton@move.local:/data/UserData/ &&
ssh ableton@move.local 'set -e
for pair in sound_generators/om_instruments sound_generators/om_drums audio_fx/om_fx; do
  id=${{pair#*/}}; M=/data/UserData/schwung/modules/${{pair%/*}}
  rm -rf /data/UserData/om-new; mkdir -p $M /data/UserData/om-new
  tar -xzf /data/UserData/$id-{V}.tar.gz -C /data/UserData/om-new
  rm /data/UserData/$id-{V}.tar.gz
  rm -rf /data/UserData/$id-before-*
  if [ -d $M/$id ]; then mv $M/$id /data/UserData/$id-before-{V}; fi
  mv /data/UserData/om-new/$id $M/$id
done
rmdir /data/UserData/om-new
rm -f /data/UserData/schwung/om-updates-off
sh /data/UserData/schwung/restart-move.sh' && echo "Done. Move is restarting." || echo "Install FAILED - copy the lines above."
read -r -p "Press Return to close."
""");allf.chmod(0o755);print(allf.name)
