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
DROPPED=['ampz','crushz','goldz','growlz','harmonicfet','rodentdrive','rockz','skullcrushz','squealz','stadiumz','twinz','vulturez','phatz','bigfuzz','chainsawz','hairz','moltenz','picklez','shriekz']
