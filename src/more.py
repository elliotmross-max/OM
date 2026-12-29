# the second wave: our names and categories for engines added after the first download
INSTRUMENTS = {   # repo: (category, our name)
 'acousticz':('Plucked','Strummed Acoustic'),'electricz':('Plucked','Electric Six'),'steelz':('Plucked','Pedal Steel'),
 'harpz':('Plucked','Pedal Harp'),'clavz':('Keys and Organ','Clav and Harpsichord'),'grandz':('Keys and Organ','Modelled Grand'),
 'roadcasez':('Keys and Organ','Stage Pianos'),'operatorz':('Keys and Organ','Twin Operators'),'pipez':('Keys and Organ','Church Organ'),
 'spoolz':('Keys and Organ','Tape Keys'),'malletz':('Mallets','Modelled Bars'),'saxz':('Bowed and Wind','Reeds'),
 'uprightz':('Bass','Double Bass'),'bassz':('Bass','Electric Bass'),
 'bladez':('Analog Synth','Twin Layer Poly'),'ladderz':('Analog Synth','East Modular'),
 'softkeyz':('Analog Synth','Soft Poly'),'sirenz':('Analog Synth','Dub Siren'),'blurtz':('Analog Synth','Chaos Box'),
 'digitz':('Digital Synth','Eighties Digital'),'glimmerz':('Digital Synth','Wave Scanner'),'haikuz':('Digital Synth','Five Tone'),
 'tankz':('Digital Synth','Chip Tank'),'tribalz':('Digital Synth','Two Part Groover'),
 'gloomz':('Texture','Eclipse Pad'),'wildz':('Texture','Outdoor Synth'),'scenez':('Texture','Mood Layers'),'dronez':('Texture','Drone Weather'),
 'orpheuz':('Texture','Touch Drones'),'pondz':('Texture','Chord Pond'),'mixtapez':('Texture','Worn Media'),
 'samplemorphz':('Texture','Corner Morph'),'vowelz':('Voices','Choir Models'),'voxbotz':('Voices','Tin Talker'),
}
RESTORED = {'randomizer':('Digital Synth','Idea Roller'),'etchez':('Digital Synth','Sketch Synth'),'paintedscore':('Digital Synth','Painted Score'),
 'bytez':('Digital Synth','Byte Math'),'strataz':('Texture','Core Strata')}
DRUMS = {   # repo: category in OM Drums
 'drumz':'Recorded Kits','machinez':'Drum Machines','tribaldrumz':'Synth Drums','handz':'Hand Percussion'}
EFFECTS = {
 'Delay':dict(atomz='Grain Pitch Delay',driftroom='Drift Room Echo',gildedecho='Two Clock Echo',gusherz='Oil Can',mantraz='Hand Tape Echo',
   mementoz='Dark Bucket',tapeheadz='Three Head Echo',sirenz_fx=None,frayz='Fray Repeats'),
 'Reverb':dict(hallz='Desk Halls',nocturnez='Tape Room',skyz='Shimmer Plates',tailz='Frozen Tail',vesperz='Loop Room'),
 'Modulation':dict(alloyz='Ring Shifter',divide='Optical Split Trem',geminiz='Twin Phaser',jetz='Metal Flanger',rotorz='Rotary Cabinet',
   whirlz='Horn and Drum',vibez='Lamp Swirl',orbitz='Orbit Pan',trunkz='Suitcase Vibrato',sidebandz='Frequency Shifter',braidz='Three Path'),
 'Lo-Fi and Tape':dict(reelz='Tape Deck',rewindz='Video Deck',pawnz='Pawn Shelf'),
 'Dynamics':dict(levelz='Tube Leveller',limitz='Master Limiter',otterz='Three Band Squeeze',sneakz='Envelope Shaper'),
 'Filter and EQ':dict(bandz='Band Cutter',blinkerz='Blinking Filters',combz='Tuned Combs',mutantz='Twin Ladder Rack',tubez='Tube EQ'),
 'Pitch and Synth':dict(consolez='Nine Voice Keys',doublez='Pitch Rack',lowendz='Bass Voices',octavez='Poly Octaves',organz='Organ Voices',
   stringz='String Voices',subz='Sub Maker',throatz='Voice Changer',orpheuzfx='Drone Answer'),
 'Loop and Glitch':dict(dustz='Dusty Box',fogz='Buffer Fog',frostz='Loop Freezer',petalz='Wave Rhythms',stillz='Hold Pedal',mayhemz='Touch Pad FX'),
}
for _c in EFFECTS.values():_c.pop('sirenz_fx',None)
# self-playing features held off:  parameter -> option
LOCKS = {
 'acousticz':{'Play':'Notes','Song':'Off'},'steelz':{'Play':'Notes','Song':'Off'},'electricz':{},
 'bassz':{'Play':'Notes','Song':'Off','Groove On':'Off'},'uprightz':{'Play':'Notes','Song':'Off'},
 'blurtz':{'Play':'Keys'},'dronez':{'Hold':'Off'},'glimmerz':{'Arp':'Off','Arp Hold':'Off'},'haikuz':{'Auto Chord':'Off'},
 'ladderz':{'Seq Run':'Off'},'malletz':{'Latch':'Off'},'orpheuz':{'Latch':'Off','Play':'Keys'},
 'tankz':{'Band Plays':'With MPC'},'machinez':{'Groove Run':'Off'},'tribaldrumz':{'Play':'Off'},'tribalz':{'Play':'Off','Song':'Off'},
 'randomizer':{'Keys':'Play All'},'etchez':{'Play Stop':'Off','Keep Playing':'Off'},'paintedscore':{'Scan':'Freeze'},
}
# drive, distortion, fuzz and amp effects are not wanted
DROPPED=['crushz','goldz','growlz','harmonicfet','rodentdrive','rockz','skullcrushz','squealz','stadiumz','twinz','vulturez','phatz','bigfuzz','chainsawz','hairz','moltenz','picklez','shriekz']

# Ampz is in for keys and synths: the four cleaner amps only, with the drive controls held down
import cats
cats.EFFECTS['Amps and Cabinets']=['Amp and Cab']   # its label is already in names.py
LOCKS['ampz']=dict({'Bend':'Off','Edge':0.0,'Amps':'One'},**{n:0.0 for n in ['Starve','Crossover','Choke','Howl','Hum','Loose Tube']})
ONLY={'ampz':{'Amp':['Tweed','Black Panel','Chime','Jazz Clean']}}
CAPS={'ampz':{'Gain':.40,'Master':.50,'Input':.50}}
def _amp(amp,cab,gain,**more):return dict({'Amp':amp,'Cabinet':cab,'Gain':gain,'Master':.45,'Input':.5,'Air':.14,'Amps':'One'},**more)
PRESETS={'ampz':[('Suitcase Keys',_amp('Tweed','1x15 Combo',.22,Air=.24,Level=0.6250)),('Black Panel Clean',_amp('Black Panel','2x12 Black',.25,Air=.20,Level=0.7500)),
 ('Jazz Wide',_amp('Jazz Clean','2x12 Jazz',.30,Air=.16,Level=0.8056)),('Glass Chime',_amp('Chime','2x12 Chime',.22,Treble=.55,Level=0.7639)),
 ('Organ Rotor',_amp('Black Panel','Rotor',.25,Wild=.14,Level=0.7500)),('Warm Synth',_amp('Tweed','4x10 Tweed',.34,Treble=.45,Level=0.6250)),
 ('Small Box',_amp('Jazz Clean','Pocket Radio',.30,Level=0.8056)),('Old Gramophone',_amp('Black Panel','Gramophone',.22,Wild=.35,Level=0.6667))]}

# repeats, left out: a plain "Init" that sounds the same as the first named preset, and pairs stored twice
SKIP={l:(21,[0]) for l in ['Drift Room Echo','Two Clock Echo','Optical Split Trem','Three Path']}
SKIP_PORT={'guru600':set(range(6,127,10))}
