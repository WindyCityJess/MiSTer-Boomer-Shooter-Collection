Version 1.01

PaintBrawl was conceived and designed with the popular 3D shooting theme and the
 exciting sport of Paint Ball in mind.  We wanted to create a family style game that would
 appeal to a broad range of audiences.

If you need to contact us for any reason, including technical support, please do so 
at support@headgames.net
Or call us between the hours of 9 AM and 5 PM Central Standard Time,
Monday - Friday, except holidays at 1-612-942-5202.

Be certain to check out our web site for updates!!!

WWW.HEADGAMES.NET

Head Games Publishing, Creative Carnage and Crosman would like to express extra 
thanks to the following people...

Bill Doerfler, Mike Teff, Scott Sters, Mike Schwatrz, our wives, 
Jason Formo, and Jimmy Buffett who tried to keep me sane.

PS.-	Extra thanks to PeckerT, JediGod and 'Dre who slaved long hours 
through the afternoon. ;-)

Hail PumpMonkey~!

>>> Sterling.




2026-11-25 (WindyCityJess: "Put a red triangle shape with grey shadow over the heads of the Red Team members"): tile 4210
(make_pbmister.py REDMARK: a 32x28 red triangle pointing down, its grey shadow 2 px right and down) as
PB_REDMARK in DEFS.CON. make_pbgame.py: every red actor runs state pb_redmark with its armband (6b), which
spawns one PB_REDMARK per red (per-actor PB_MARK) owned by it; the marker's actor code puts it over the
owner's head every tic (owner z minus yrepeat*240 minus 1024, the owner's sector) and kills itself when the
owner is out (PB_OUT), deleted, or its sprite slot holds something that is not a red. Build: py -3.14 (the
3.14 interpreter has Pillow; python.exe is 3.12 without it).
