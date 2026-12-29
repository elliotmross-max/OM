"""Which effects Move's pads play, and how. Also the extra controls and presets added with them."""
# pads hold these switches on while pressed: (engine's parameter name, value while held); bottom row, left to right
HOLD=dict(mantraz=[('Hold',1),('Send',1)],vesperz=[('Freeze',1)],tapeheadz=[('Tape Stop',1),('Twist',1)],
 mementoz=[('Runaway',1)],tailz=[('Freeze',1),('Reverse',1)],throatz=[('Freeze',1),('Stutter',4/7)],fogz=[('Freeze',1),('Catch',1)],
 stutterz=[('Freeze',1),('Glitch',1),('Reverse',1)],backspinz=[('Freeze',1)],stillz=[('Freeze',1)],petalz=[('Freeze',1)],
 moodring=[('Freeze',1)],minicosm=[('Hold',1),('Stop',1),('Loop Reverse',1)],riftz=[('Freeze',1)],frostz=[('Freeze',1)],
 murmurfx=[('Freeze',1)],rewindz=[('Stop',1),('Reverse',1)],springz=[('Kick',1),('Hold',1)],warpz=[('Hold',1)],chirpz=[('Scratch',1),('Hold',1)])
# the whole pad grid is one touch surface
XY=dict(mayhemz=('Touch X','Touch Y'))
# the controls on Move's encoders for these
KNOBS=dict(mayhemz=['Effect A','Effect B','Effect C','Depth','Tail','Hold'])
# setups added after the engine's own
EXTRA=dict(mayhemz=[
 ('Neon Shimmer',{'Effect A':11/31,'Effect B':4/31,'Effect C':18/31}),
 ('Machine Voice',{'Effect A':28/31,'Effect B':8/31,'Effect C':16/31}),
 ('Data Burst',{'Effect A':6/31,'Effect B':13/31,'Effect C':23/31}),
 ('Deep Void',{'Effect A':1/31,'Effect B':27/31,'Effect C':17/31}),
 ('Four Deck Looper',{'Effect A':20/31,'Effect B':4/31,'Effect C':26/31}),
 ('Break Freeze',{'Effect A':24/31,'Effect B':13/31,'Effect C':17/31}),
 ('Vinyl Brake',{'Effect A':25/31,'Effect B':19/31,'Effect C':27/31}),
 ('Pitch Roller',{'Effect A':22/31,'Effect B':10/31,'Effect C':18/31}),
 ('Siren Dub',{'Effect A':30/31,'Effect B':17/31,'Effect C':27/31}),
 ('Vowel Shift',{'Effect A':5/31,'Effect B':12/31,'Effect C':26/31})])
