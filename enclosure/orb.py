"""Spindle Orb. CadQuery 2.6, millimetres. +Z toward viewer, +Y up, +X right.
Run python orb.py then python check.py. All component constructors use the
assembled coordinate frame. STLs are exported in their print orientations.
"""
from pathlib import Path
from math import sin, cos, radians, sqrt, asin, degrees
from dataclasses import dataclass
import cadquery as cq
import numpy as np
import trimesh as tm

ROOT=Path(__file__).resolve().parent
OUT=ROOT/'STL'
@dataclass(frozen=True)
class Design:
    R:float=44.
    wall:float=2.4
    glass_d:float=44.77
    glass_t:float=1.6
    glass_z:float=22.50
    glass_gap:float=.25
    lip:float=1.6
    panel_r:float=19.68
    flex_w:float=20.5
    flex_depth:float=2.4
    pcb_r:float=19.70
    pcb_back:float=7.65
    pin_depth:float=11.80
    pin_gap:float=1.50
    usb_depth:float=7.9
    usb_y:float=-21.65
    plug_w:float=13.5
    plug_h:float=9.
    plug_len:float=14.
    button_x:float=17.7
    button_depth:float=7.9
    button_drop:float=8.30
    travel:float=.75
    tray_r:float=26.2
    tray_t:float=2.
    pocket_w:float=42.9
    pocket_h:float=32.4
    pocket_d:float=9.60
    floor:float=1.35
    rim:float=1.65
    rail_x:float=14.5
    rail_y:float=18.6
    key_gap:float=3.8
    key_t:float=1.4
    key_len:float=16.6
    slope:float=.16
    key_half:float=21.25
    skirt:float=40.55
    skirt_t:float=1.2
    joint:float=.15
    bump:float=.4
    stand_gap:float=.30
    stand_wall:float=2.6
    angle:float=44.
    mouth:float=3.6
    lift:float=13.
    cable_z:float=-12.
    cable_d:float=4.6
    cable_w:float=7.4
    cable_h:float=8.6
D=Design()
R=D.R
Ri=R-D.wall
G=D.glass_z
gr=D.glass_d/2
seat=gr+D.glass_gap
lip=gr-D.lip
fl=G+D.lip
# Intersection of the 45 degree cone z=r+k with the 88 mm ball.
k=fl-lip
mr=(sqrt(2*R**2-k*k)-k)/2
mz=mr+k
c= k-D.wall*sqrt(2)
ir=(sqrt(2*Ri**2-c*c)-c)/2
iz=ir+c
collar=seat+2.6
usbz=G-D.usb_depth
ty=D.panel_r-1.62
holes=[(0,ty),(-11.77,ty-32.70),(11.77,ty-32.70)]
py=D.panel_r-D.button_drop
pz=G-D.button_depth
px=sqrt(R*R-py*py-pz*pz)
bore=26.5
tz=G-D.pin_depth-D.pin_gap
ct=tz-D.tray_t
cz=ct-D.pocket_d-D.floor
halfW=D.pocket_w/2+D.rim
halfH=D.pocket_h/2+D.rim
sk=D.skirt-D.skirt_t
socket=D.skirt+D.joint
si=R+D.stand_gap
so=si+D.stand_wall
foot=si+D.lift
rail=D.rail_x
ledge=cz-D.key_gap
V=cq.Vector
def box(x,X,y,Y,z,Z):
    return cq.Solid.makeBox(X-x,Y-y,Z-z,V(x,y,z))
def cyl(r,z,Z,x=0,y=0):
    return cq.Solid.makeCylinder(r,Z-z,V(x,y,z))
def xcyl(r,x,X,y=py,z=pz):
    return cq.Solid.makeCylinder(r,X-x,V(x,y,z),V(1,0,0))
def sphere(r):
    return cq.Solid.makeSphere(r,V(),V(0,0,1),-90,90)
def ring(points,angle=360):
    return cq.Workplane('XZ').polyline(points).close().revolve(angle,(0,0),(0,1)).val()
def xz(points,y,Y):
    return cq.Workplane('XZ',origin=(0,Y,0)).polyline(points).close().extrude(Y-y).val()
def rot(s,a):
    return s.rotate((0,0,0),(0,0,1),a)
def rounded(x,y,z,Z,r):
    return cq.Workplane(obj=box(-x,x,-y,y,z,Z)).edges('|Z').fillet(r).val()
def ballarc(r,a,b):
    u=(a+b)/2
    return (r*cos(u),r*sin(u))
def trim_seat(s):
    # Allow the folded tab behind the glass. Extra local head relief at USB.
    s=s.cut(box(-D.flex_w/2,D.flex_w/2,-D.panel_r-D.flex_depth,-16,15,G-D.glass_t+.3))
    return s.cut(box(-7.6,7.6,-32,-20,15,usbz+D.plug_h/2+.55))
def front_ring():
    # The coupon retains the entire glass seat, lip, flex and USB relief.
    return trim_seat(ring([(seat,18.75),(collar,18.75),(collar,fl+1.2),
        (lip+1.2,fl+1.2),(lip,fl),(lip,G),(seat,G)]))
def front_skin():
    a=asin(mz/R)
    b=asin(iz/Ri)
    h=asin(3.4/Ri)
    p=(cq.Workplane('XZ').moveTo(R,0).threePointArc(ballarc(R,0,a),(mr,mz))
       .lineTo(lip,fl).lineTo(lip,G).lineTo(seat,G).lineTo(seat,18.75)
       .lineTo(collar,18.75).lineTo(collar,collar+c).lineTo(ir,iz)
       .threePointArc(ballarc(Ri,h,b),(sqrt(Ri**2-3.4**2),3.4))
       .lineTo(sk,1.05).lineTo(sk,0).close())
    return trim_seat(p.revolve(360,(0,0),(0,1)).val())
def joint_front():
    # Seven ramped tongues. The eighth position is the cable entry.
    q=D.skirt
    section=[(sk,.25),(q,.25),(q,-5.05),(q-.38,-5.55),(sk,-5.55)]
    bead=[(q-.1,-2.65),(q,-2.65),(q+D.bump,-3.05),
          (q+D.bump,-3.42),(q,-4.1),(q-.1,-4.1)]
    s=ring(section)
    for a in range(0,360,45):
        if a!=270: s=s.fuse(rot(ring(bead,11),a-5.5))
    return s
def guides():
    # Fixed front guides. A key goes in sideways only AFTER loading the cell.
    # Its ears bear on the inclined faces outside the drop-in cradle envelope.
    parts=[]
    for j in (-1,1):
        col=box(rail,20.7,D.rail_y,24.0,cz+.65,35)
        footblock=box(rail,20.7,22.,24.,ledge-2.5,cz+1.1)
        ramp=xz([(rail,ledge-2.5),(20.7,ledge-2.5),
            (20.7,ledge+(20.7-rail)*D.slope),(rail,ledge)],D.rail_y,22.5)
        side=box(halfW+.7,27.0,5.0,8.0,cz+1.15,36)
        shapes=[col.fuse(footblock,ramp).clean(),side]
        if j==-1: shapes=[v.mirror('XZ') for v in shapes]
        for v in shapes: parts.extend([v,v.mirror('YZ')])
    return parts
def front():
    s=front_skin().fuse(joint_front()).clean()
    for a in range(0,360,45):
        if a==270: continue
        for side in (-1,1):
            # Slot runs slightly into the backing ledge.
            s=s.cut(rot(box(sk-.4,D.skirt+.15,-.58,.58,-6.2,1.0),a+side*7.15))
    s=s.cut(box(-4.2,4.2,-46,-36,-6,.05))
    stop=sphere(R-1.0)
    # Terminate ribs inside the intact funnel and shell, never on the touch side.
    safe=stop.cut(cq.Solid.makeCone(0,52,52,V(0,0,c+1.25)))
    ribs=[v.intersect(safe) for v in guides()]
    guide=xcyl(3.65,bore,45).intersect(stop)
    return s.fuse(*ribs,guide).cut(xcyl(2.2,bore-1,48)).clean()
def back():
    z=-6.4
    r=sqrt(Ri*Ri-z*z)
    a=asin(z/Ri)
    q=socket
    p=(cq.Workplane('XZ').moveTo(R,0)
       .threePointArc(ballarc(R,-np.pi/2,0),(0,-R)).lineTo(0,-Ri)
       .threePointArc(ballarc(Ri,-np.pi/2,a),(r,z)).lineTo(q,-5.95)
       .lineTo(q,-4.25).lineTo(q+D.bump,-3.57).lineTo(q+D.bump,-2.90)
       .lineTo(q,-2.50).lineTo(q,-.55).lineTo(q+.35,0).close())
    s=p.revolve(360,(0,0),(0,1)).val()
    # Open to seam, so the cable can be installed without passing a plug.
    w=D.cable_w/2
    s=s.cut(box(-w,w,-49,-34,D.cable_z-D.cable_h/2,1))
    # Seven round-ended sound slots with an unobstructed rear air volume.
    for i in range(-3,4):
        h=18-abs(i)*3
        slot=(cq.Workplane('XY',origin=(i*3.7,14,-48))
              .slot2D(h,2,90).extrude(22).val())
        s=s.cut(slot)
    return s.clean()
def tray():
    t=cyl(D.tray_r,ct,tz)
    for sign in (1,-1):
        t=t.cut(box(23.1,32,-35,35,ct-1,tz+1))
        t=t.cut(box(13.8,32,17.95,35,ct-1,tz+1))
        t=t.cut(box(13.8,32,-35,-17.95,ct-1,tz+1))
        t=rot(t,180)
    t=t.cut(box(-7.8,7.8,-33,-20,ct-1,tz+1))
    t=t.cut(box(19.85,30,-4.1,4.1,ct-1,tz+1))
    for x,y in holes:
        z=G-D.pcb_back
        base=cyl(2.05,tz-.12,z,x,y)
        pilot=cyl(.765,z-.12,z+.45,x,y).fuse(cq.Solid.makeCone(.765,.585,.18,V(x,y,z+.45)))
        t=t.fuse(base,pilot)
    # Acoustic passages through the unused outer segment.
    for x in (-8.,0.,8.):
        t=t.cut(cyl(1.75,ct-.5,tz+.5,x,21.9))
    return t.clean()
def cradle():
    outside=rounded(halfW,halfH,cz,ct,2.15)
    inside=rounded(D.pocket_w/2,D.pocket_h/2,cz+D.floor,ct+1,.50)
    return outside.cut(inside).cut(box(20,27,-4,4,cz+D.floor,ct+.4)).clean()
def key(tip=None):
    # Flat top against floor. The outer leading edge is the thin end.
    if tip is None: tip=rail+(D.key_gap-D.key_t)/D.slope
    trail=tip-D.key_len
    top=cz
    wedge=xz([(trail,top),(tip,top),(tip,top-D.key_t),
             (trail,top-D.key_t-D.key_len*D.slope)],-D.key_half,D.key_half)
    # Use the finger window for insertion and release.
    return wedge.cut(cyl(3.6,cz-6,cz+1,trail+6.5,0)).clean()
def plunger(extra=0.):
    tip=D.button_x+.40-extra
    rr=extra/2
    # Dual flex fingers, 4.8 mm barb, 1.40 mm split. Rod lies on X.
    contour=[(tip,0),(tip,1.32+rr),(tip+1.8,1.32+rr),(tip+2.7,2+rr),
             (bore-2.1,2+rr),(bore-.45,2.40+rr),(bore,2.40+rr),(bore,2+rr),
             (px+1.50,2+rr),(px+1.50,0)]
    rod=(cq.Workplane('XY').polyline(contour).close().revolve(360,(0,0),(1,0))
         .val().translate(V(0,py,pz)))
    return rod.cut(box(tip-1,bore+11.5,py-.7,py+.7,pz-4,pz+4)).clean()
def stand():
    # Revolve around Y. Tangent cubic Beziers meet the outside sphere
    # and the foot, followed by ONE planar mouth and an open underside.
    y=-27.
    x=sqrt(so**2-y**2)
    p=(cq.Workplane('XY').moveTo(0,so)
        .threePointArc((so,0),(x,y))
        .bezier([(x+8*y/x,y-8),(31.6,-37.8),(31.6,-42.2)],includeCurrent=True)
        .bezier([(31.6,-49.0),(39.6,-53.8),(39.6,-foot+1.2)],includeCurrent=True)
        .lineTo(39.6,-foot).lineTo(0,-foot).close())
    s=p.revolve(360,(0,0),(0,1)).val().cut(sphere(si))
    plane=box(-90,90,-105,105,D.mouth,100).rotate((0,0,0),(1,0,0),-D.angle)
    s=s.cut(plane)
    half=D.cable_w/2
    # Taller swept throat for tilt, then a 7.4 x 8.6 mm lay-in rear passage.
    s=s.cut(box(-half,half,-foot-1,-37,-16.5,16.5))
    s=s.cut(box(-half,half,-foot-1,-foot+D.cable_h,-54,-15.5))
    return s.clean()
build={'front':front,'back':back,'tray':tray,'cradle':cradle,'key':key,
       'plunger':plunger,'stand':stand,'ring':front_ring}
# Store the rigid print transforms as well, so checks can reload the actual STLs.
def triangulate(s):
    if not s.isValid() or len(s.Solids())!=1:
        raise ValueError(f'Invalid OCC part or disconnected bodies ({len(s.Solids())})')
    vs,fs=s.tessellate(.018,.063)
    mesh=tm.Trimesh([v.toTuple() for v in vs],fs,process=False)
    mesh.merge_vertices(digits_vertex=6)
    mesh.update_faces(mesh.nondegenerate_faces(height=1e-7))
    mesh.remove_unreferenced_vertices()
    if mesh.volume<0: mesh.invert()
    return mesh
def orient(name,m):
    # Front rests opening down. Stand prints foot down. Others rest on flat face.
    axis,deg={'front':('x',180),'plunger':('y',90),'stand':('x',90),
              'key':('x',180)}.get(name,('x',0))
    M=tm.transformations.rotation_matrix(radians(deg),[1,0,0] if axis=='x' else [0,1,0])
    m.apply_transform(M)
    shift=-m.bounds.mean(axis=0)
    shift[2]=-m.bounds[0,2]
    m.apply_translation(shift)
    M[:3,3]=shift
    return M
def main(names):
    import json,time
    OUT.mkdir(exist_ok=True)
    xf=ROOT/'checks'/'transforms.json'
    xf.parent.mkdir(exist_ok=True)
    transforms=json.loads(xf.read_text()) if xf.exists() else {}
    for name in names or build:
        t=time.time()
        s=build[name]()
        m=triangulate(s)
        transforms[name]=orient(name,m).tolist()
        path=OUT/(name+'.stl')
        m.export(path)
        m=tm.load_mesh(path)
        print(name,len(m.faces),'triangles',np.round(m.extents,2),round(m.volume/1000,2),'cm3',
              'watertight',m.is_volume,'bodies',m.body_count,'time',round(time.time()-t,2),flush=True)
        xf.write_text(json.dumps(transforms,indent=2))
        if not m.is_volume or m.body_count!=1: raise ValueError('STL needs repair '+name)
if __name__=='__main__':
    import sys
    main(sys.argv[1:])
