"""Runs a plugin's own make_skin.py; Windows-only fonts it asks for are replaced."""
import sys,runpy,os
from PIL import ImageFont
real=ImageFont.truetype
FALL='/home/claude/greasycratez/vesperz/tools/fonts/BarlowSemiCondensed-SemiBold.ttf'
def truetype(font=None,size=10,*a,**k):
    try:return real(font,size,*a,**k)
    except OSError:return real(FALL,size)
ImageFont.truetype=truetype
script=sys.argv[1];sys.argv=sys.argv[1:];sys.path.insert(0,os.path.dirname(script))
runpy.run_path(script,run_name='__main__')
