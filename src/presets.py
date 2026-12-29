# presets for the instruments whose engines ship none of their own
# sampled: Tone, Attack, Decay, Release, Warmth, Dynamics
def _s(*rows):return [(n,dict(zip(['Tone','Attack','Decay','Release','Warmth','Dynamics'],v))) for n,*v in rows]
# modelled: Tone, Ring, Position, Body, Attack, Release
def _m(*rows):return [(n,dict(zip(['Tone','Ring','Position','Body','Attack','Release'],v))) for n,*v in rows]
PRESETS={
 'Upright Bass':_s(('Natural',1,0,1,.5,.5,.5),('Warm Room',.62,0,1,.6,.75,.45),('Short Walk',.8,0,.45,.3,.6,.55),('Muted',.4,0,.3,.25,.7,.4),('Bright Finger',1,0,1,.5,.3,.7),('Bowed Swell',.6,.55,1,.75,.6,.3)),
 'Grand Piano':_s(('Concert',1,0,1,.5,.5,.5),('Soft Felt',.45,.08,1,.6,.65,.35),('Bright Studio',1,0,1,.45,.35,.7),('Ballad',.7,0,1,.8,.6,.4),('Staccato',.9,0,.3,.15,.5,.6),('Far Swell',.55,.6,1,.85,.55,.3)),
 'Concert Harp':_s(('Concert',1,0,1,.5,.5,.5),('Gentle',.55,.05,1,.5,.6,.35),('Damped',.85,0,.35,.15,.5,.5),('Glass',1,0,1,.6,.25,.6),('Long Halo',.75,0,1,.85,.55,.4),('Slow Bloom',.6,.5,1,.8,.55,.3)),
 'Marimba':_s(('Rosewood',1,0,1,.5,.5,.5),('Soft Mallet',.5,.1,1,.5,.65,.35),('Hard Mallet',1,0,1,.5,.3,.75),('Dry',.85,0,.3,.5,.5,.55),('Deep',.65,0,1,.5,.85,.4)),
 'Glockenspiel':_s(('Bright Bars',1,0,1,.5,.5,.5),('Celeste',.6,.06,1,.5,.6,.35),('Short Tick',1,0,.25,.5,.3,.6),('Dim',.45,0,.7,.5,.7,.4),('Swell',.7,.55,1,.5,.5,.3)),
 'Nylon Guitar':_m(('Classical',.5,.5,.3,.5,0,.5),('Over Hole',.35,.6,.5,.7,0,.6),('Near Bridge',.75,.45,.1,.35,0,.4),('Palm Mute',.3,.12,.25,.55,0,.15),('Warm Lull',.25,.7,.45,.75,.12,.75)),
 'Steel Guitar':_m(('Dreadnought',.6,.55,.22,.5,0,.5),('Bright Pick',.85,.6,.12,.4,0,.55),('Soft Thumb',.3,.5,.45,.65,.04,.5),('Muted Chug',.55,.12,.18,.55,0,.15),('Long Sustain',.65,.9,.25,.45,0,.85)),
 'Koto':_m(('Silk',.55,.5,.2,.5,0,.5),('Ivory Pick',.85,.55,.1,.4,0,.5),('Soft Finger',.3,.55,.4,.65,.03,.6),('Damped',.6,.15,.2,.5,0,.2),('Temple',.5,.9,.3,.7,0,.9)),
 'Vibraphone':_m(('Ballroom',.5,.6,.3,.5,0,.5),('Soft Yarn',.25,.65,.5,.6,.08,.55),('Hard Cord',.8,.55,.15,.4,0,.45),('Damped',.5,.2,.3,.5,0,.15),('Long Bars',.45,.95,.4,.6,0,.9)),
 'Kalimba':_m(('Thumb',.5,.5,.3,.5,0,.5),('Bright Tine',.8,.55,.15,.4,0,.5),('Gourd',.3,.5,.45,.85,0,.55),('Short',.55,.15,.3,.5,0,.2),('Dream',.4,.85,.4,.65,.06,.85)),
 # name: Osc1 Wave, Osc2 Wave, Osc2 Cents, Filter cutoff, Resonance, amp attack, decay, sustain, release, unison
 'Nova Poly':[(n,dict(zip(['Osc1 Wave','Osc2 Wave','Osc2 Cents','@cutoff','Resonance','Env1 Attack','Env1 Decay','Env1 Sustain','Env1 Release','Uni Detune'],v))) for n,*v in [
  ('Twin Saw',.25,.25,.56,.8,.1,.02,.4,.8,.2,0),('Square Lead',0,0,.53,.7,.25,0,.3,1,.15,0),('Soft Pad',.25,.25,.58,.45,.1,.55,.5,.85,.6,0),
  ('Pluck',.25,0,.52,.4,.35,0,.35,0,.3,0),('Brassy',.25,.25,.55,.5,.2,.18,.45,.75,.2,0),('Hollow Bell',.75,0,.5,.65,.45,0,.6,.1,.55,0)]],
}
