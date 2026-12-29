"""Camera and blocking marks that the moving buses, recruits and film rig share."""
from stage import *

ROUTES=json.loads((ROOT/"data/art/routes.json").read_text())
GROVE=ROUTES['grove']
BUS=ROUTES['bus']
ROAD=ROUTES['causeway']
CAMP=ROUTES['barracks']
APRON=ROUTES['hangar']


def yuzu(f):
    return V(GROVE["cadet"])+Y*GROVE["pace"]*(f-1009)/RATE


def lead(f):
    return Y*ROAD["pace"]*(f-1393)/RATE


def grove():
    a=make_cam("F05_Grove")
    for f,p,t in GROVE['crane']:
        shoot(a,f,p,t)
    b=make_cam("F05_Bus")
    for f,offset,height in GROVE['dolly']:
        cadet=yuzu(f)
        p=cadet+V(offset)
        shoot(b,f,p,cadet+Z*height+Y*.117,cadet+V((.129,.192,1.287)))
    return a,b


def causeway():
    a=make_cam("F06_Causeway")
    a.data.clip_end=8400
    for f,p,t in ROAD['flyby']:
        drive=lead(f)
        shoot(a,f,drive+V(p),drive+V(t))
    return a


def barracks():
    a=make_cam("F07_Barracks")
    for f,p,t in CAMP['rail']:
        shoot(a,f,p,t)
    return a


def hangar():
    a=make_cam("F08_Hangar")
    for f,p,t in APRON['dolly']:
        shoot(a,f,p,t,APRON['jets'][0][:3])
    b=make_cam("F08_Title")
    for f in FILM['markers'][b.name][:2]:
        shoot(b,f,p,t,APRON['jets'][0][:3])
    return a,b
