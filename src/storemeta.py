"""help.json and the screen-reader UI that the Schwung catalog requires."""
import json,textwrap

def ui(name,octave):
    return """import {createSoundGeneratorUI} from '/data/UserData/schwung/shared/sound_generator_ui.mjs';
import {announce} from '/data/UserData/schwung/shared/screen_reader.mjs';
const ui=createSoundGeneratorUI({moduleName:'%s',showPolyphony:false,showOctave:%s,
 drawCustom:(y)=>{const note=host_module_get_param('preset_note');if(note){print(2,y,note,1);y+=9;}return y;}});
let spoken='',ticks=0;
globalThis.init=()=>{ui.init();spoken='';announce('%s');};
globalThis.tick=()=>{ui.tick();if(++ticks%%8)return;const n=host_module_get_param('preset_name');
 if(n&&n!==spoken){spoken=n;announce(n);}};
globalThis.onMidiMessageInternal=ui.onMidiMessageInternal;
globalThis.onMidiMessageExternal=ui.onMidiMessageExternal;
"""%(name,'true' if octave else 'false',name)

def leaf(title,*paragraphs):
    lines=[]
    for p in paragraphs:
        if lines:lines.append('')
        lines+=textwrap.wrap(p,18)
    assert all(l.isascii() for l in lines)
    return dict(title=title,lines=lines)

def help_(ident):
    name,what={'om_instruments':('OM Instruments','Melodic synths and instruments.'),
               'om_drums':('OM Drums','Drum kits and drum engines.'),
               'om_fx':('OM FX','Audio effects.')}[ident]
    item='effect' if ident=='om_fx' else 'sound'
    kids=[leaf('Overview',what+' One module, many %ss.'%item,'By Moongriffin. Engines by their original authors.'),
          leaf('Choosing','Open Category and pick a group.','Then turn Preset to choose one.'),
          leaf('Controls','Each %s has its own controls. The first ones are on the knobs.'%item,'Level sets the output.'),
          leaf('Browser','On the same Wi-Fi, open','move.local:7700','/remote-ui','to browse and edit every control.'),
          leaf('CPU! message','A CPU limit protects Move.',
               'A heavy effect then passes the dry signal. Turn a setting down.' if ident=='om_fx' else 'A heavy instrument then drops its oldest notes.')]
    if ident=='om_fx':kids.append(leaf('Pads','Hold Move\'s pads to play Touch Pad FX, Scratch Deck and effects with a Hold, Freeze or Stop.'))
    if ident=='om_instruments':kids.append(leaf('DX voices','Twin Operators can browse your own DX7 voice library with DX Type, Bank and Voice.'))
    if ident=='om_drums':kids.append(leaf('Pads','Use on a drum track. Kick, snare, clap, hat, tom and cymbal have their own pages.'))
    return dict(title=name,children=kids)

def write(root,ident):
    (root/'help.json').write_text(json.dumps(help_(ident),indent=1))
    if ident!='om_fx':
        (root/'ui.js').write_text(ui({'om_instruments':'OM Instruments','om_drums':'OM Drums'}[ident],ident=='om_instruments'))
