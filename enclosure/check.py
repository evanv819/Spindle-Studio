"""Reload exported STLs. Collision and clearance analysis in the assembled frame.
All checks use mm. Contact surfaces may differ by a few microns after float STL.
"""
from orb import *
import manifold3d as mf
from itertools import combinations, product
import json,csv,fcl
from functools import lru_cache
@lru_cache(maxsize=40)
def obj(a):
    m=a.to_mesh64()
    v=np.array(m.vert_properties[:,:3],dtype=np.float64,order='C')
    f=np.array(m.tri_verts,dtype=np.int32,order='C')
    model=fcl.BVHModel()
    model.beginModel(len(f),len(v))
    model.addSubModel(v,f)
    model.endModel()
    return fcl.CollisionObject(model)
def gap(a,b):
    return max(0.,fcl.distance(obj(a),obj(b),fcl.DistanceRequest(),fcl.DistanceResult()))
REPORT=ROOT/'checks'
xf=json.loads((REPORT/'transforms.json').read_text())
def get(n):
    m=tm.load_mesh(OUT/(n+'.stl'))
    assert m.is_volume and m.body_count==1 and m.is_watertight,n
    return m.apply_transform(np.linalg.inv(xf[n]))
def as_mf(m):
    a=mf.Manifold(mf.Mesh64(np.asarray(m.vertices,dtype=np.float64,order='C'),
                           np.asarray(m.faces,dtype=np.uint64,order='C')))
    assert a.status()==mf.Error.NoError,a.status()
    return a
def geo(s):
    return as_mf(triangulate(s))
def write(name,rows):
    with open(REPORT/(name+'.csv'),'w',newline='') as f: csv.writer(f).writerows(rows)
def partset():
    res={n:as_mf(get(n)) for n in build}
    res['key_L']=res['key'].mirror((1,0,0))
    del res['ring']
    return res
def pin_keepout(extra=0):
    # Entire PCB footprint down to the tips, ex connector and peg seats.
    rear=G-D.pin_depth
    z=G-D.pcb_back
    a=cyl(D.pcb_r,rear,z)
    a=a.fuse(box(-13.2,13.2,D.usb_y,-10,rear,z))
    a=a.cut(box(-4.47,4.47,D.usb_y-.1,-13,usbz-1.63,usbz+1.63))
    for x,y in holes:
        a=a.cut(cyl(2.45,rear-.3,z+.4,x,y))
    return geo(a.clean())
def stage_parts():
    glass=cyl(gr,G-D.glass_t,G)
    # Unknown detailed board geometry: use maximum solid envelopes.
    board=cyl(D.pcb_r,G-D.pcb_back,G-D.glass_t)
    board=board.fuse(box(-13.2,13.2,D.usb_y,-10,G-D.pcb_back,G-D.pcb_back+1.25))
    board=board.fuse(box(-4.47,4.47,D.usb_y,-13,usbz-1.63,usbz+1.63))
    # 2 mm through holes as a lower fit bound at the 3 pilot locations.
    for x,y in holes: board=board.cut(cyl(1,G-D.pcb_back-.1,G-D.pcb_back+2,x,y))
    flex=box(-8.75,8.75,-21.68,-19.68,G-3.1,G-D.glass_t)
    board=board.fuse(flex)
    # The fold above is tangent to the panel. Join the component proxies in Manifold.
    if len(board.Solids())>1:
        lens=mf.Manifold.batch_boolean([geo(s) for s in board.Solids()],mf.OpType.Add)
    else: lens=geo(board)
    plug=box(-D.plug_w/2,D.plug_w/2,D.usb_y-D.plug_len,D.usb_y,usbz-D.plug_h/2,usbz+D.plug_h/2)
    return {'glass':geo(glass),'board':lens,'plug':geo(plug),'pin_zone':pin_keepout(),
            'cell':geo(box(-21,21,-15.75,15.75,cz+D.floor,cz+D.floor+9.2))}
def comparison(a,b):
    v=abs((a^b).volume())
    return gap(a,b),v
def wire(points,rad):
    # Inflate the capsules by chord error so the swept tube is conservative.
    balls=[mf.Manifold.sphere(rad+.027,32).translate((0,y,z)) for y,z in points]
    return mf.Manifold.batch_boolean([mf.Manifold.batch_hull([a,b]) for a,b in zip(balls,balls[1:])],mf.OpType.Add)
def inside_path():
    y=D.usb_y-D.plug_len+4.3
    r=8.
    pts=[(y,usbz-D.plug_h/2)]+[(y-r+r*cos(a),D.cable_z+r-r*sin(a)) for a in np.linspace(0,np.pi/2,13)]
    return pts
def external_path(angle):
    a=radians(angle)
    r=7.3
    ye=-foot+D.cable_h/2
    y=ye+r*(1+sin(a))
    z=D.cable_z/cos(a)-(y+D.stand_gap)*np.tan(a)
    yc=y-r*sin(a)
    zc=z-r*cos(a)
    pts=[(yc+r*sin(t),zc+r*cos(t)) for t in np.linspace(a,-np.pi/2,16)]
    # Start on the straight section of the internal cable.
    iy,iz=inside_path()[-1]
    pts=[(iy*cos(a)+iz*sin(a)-D.stand_gap,-iy*sin(a)+iz*cos(a))]+pts+[(ye,-48.)]
    return pts
def matrix(parts,label):
    rows=[('A','B','minimum gap mm','intersection mm^3')]
    for (i,a),(j,b) in combinations(parts.items(),2):
        d,v=comparison(a,b)
        rows.append((i,j,round(d,5),round(v,6)))
        if d<.60 or v>.001: print(label,i,j,round(d,5),round(v,6),flush=True)
    write(label,rows)
    return max(float(row[3]) for row in rows[1:])
def stress(p):
    # +0.3 on each outside dimension, including separate 0.3 errors
    # on tray plate and posts. Pilot centres stay on the hole datums.
    s=dict(p)
    h=.30
    disc=tray().intersect(box(-40,40,-40,40,ct,tz))
    disk=geo(disc).translate((0,0,-h))
    # Offset planar features by 0.15 on each side (square-corner bound).
    disk=mf.Manifold.batch_boolean([disk.translate((x,y,z)) for x,y,z in
          product((-.15,.15),(-.15,.15),(-h,0))],mf.OpType.Add)
    s['tray']=disk
    for x,y in holes:
        post=cyl(2.05+.15,tz-h-.1,G-D.pcb_back,x,y)
        pilot=cyl(.765+.15,G-D.pcb_back-.1,G-D.pcb_back+.93,x,y)
        s['tray']=s['tray']+geo(post.fuse(pilot))
    bottom=cz-3*h
    ctr=ct-2*h
    # Pocket shrinks 0.3 each side and loses 0.3 depth too.
    cradle_big=rounded(halfW+.15,halfH+.15,bottom,ctr,2.15)
    cavity=box(-D.pocket_w/2+h,D.pocket_w/2-h,-D.pocket_h/2+h,D.pocket_h/2-h,ctr-D.pocket_d+h,ctr+.5)
    s['cradle']=geo(cradle_big.cut(cavity).cut(box(20,28,-3.7,3.7,ctr-D.pocket_d+h,ctr+1)))
    s['cell']=geo(box(-21,21,-15.75,15.75,ctr-D.pocket_d+h,ctr-D.pocket_d+h+8.5))
    # Advance keys until they touch the ramp with all removable pieces oversize.
    tip=rail+(D.key_gap-4*h-D.key_t)/D.slope
    tail=tip-D.key_len-h
    s['key']=geo(xz([(tail,bottom),(tip,bottom),(tip,bottom-D.key_t-h),
        (tail,bottom-D.key_t-h-(tip-tail)*D.slope)],-D.key_half-.15,D.key_half+.15))
    s['key_L']=s['key'].mirror((1,0,0))
    s['plunger']=geo(plunger(h))
    # The actual housing is nominal. A second study adds .30 to the shelf below.
    return s
def read_min(p):
    return min(gap(p['back'],p[n]) for n in ('tray','cradle','key','cell','key_L','plunger'))
def radial(p):
    v=p.to_mesh64().vert_properties[:,:3]
    return np.linalg.norm(v[:,:2],axis=1).max()
def insert(p):
    rows=[('stage','opponent','min gap mm','max clash mm^3','limiting shift mm')]
    # End positions plus consecutive samples through the entire seam.
    for name,obs,direction,end,steps in [
        ('glass',['front'],(0,0,-1),36,18),('board',['front'],(0,0,-1),36,18),
        ('plug',['front'],(0,0,-1),36,18),('tray',['front'],(0,0,-1),32,16),
        ('cradle',['front'],(0,0,-1),28,14),('plunger',['front','board','pin_zone'],(-1,0,0),D.travel,5),('key',['front','key_L'],(-1,0,0),15.3,17)]:
        for other in obs:
            vals=[]
            for v in np.linspace(0,end,steps+1):
                a=p[name].translate(tuple(v*k for k in direction))
                d,m=comparison(a,p[other]);vals.append((d,m,v))
            rows.append([name,other,round(min(vals)[0],5),round(max(b for a,b,c in vals),6),min(vals)[2]])
    for name in ('key','key_L'):
        a=p[name].translate(((-15.3 if name=='key' else 15.3),0,0))
        values=[comparison(a.translate((0,0,-float(z))),p['front']) for z in np.arange(0,24,1.)]
        rows.append([name+' drop-in','front',round(min(d for d,v in values),4),round(max(v for d,v in values),6),0])
    write('insertion',rows);print('insertion',rows[1:],flush=True)
    return max(row[3] for row in rows[1:])
def closure(p,s):
    rows=[('scenario','part','max radius mm','through skirt spare mm','gap to back mm','axial travel to rear obstruction mm')]
    for kind,parts in [('nominal',p),('oversize',s)]:
        for n in ('glass','board','plug','tray','cell','cradle','key','key_L'):
            item=parts[n]
            # Rearward travel of each component alone. Bracket the first
            # intersection with the inner dome using a thin incremental sweep.
            dz=0.
            for q in range(1,81):
                if (item.translate((0,0,-q))^p['back']).volume()>.0001:
                    dz=float(q-1)
                    break
            assert dz>0,n
            high=dz+1
            for _ in range(10):
                mid=(high+dz)/2
                if (item.translate((0,0,-mid))^p['back']).volume()>.0001: high=mid
                else: dz=mid
            r=radial(item)
            rows.append([kind,n,round(r,4),round(sk-r,4),round(gap(item,p['back']),4),round(dz,4)])
            assert sk-r>.6 and dz>1.5
    write('closure',rows)
    print('closure nominal/oversize min axial',min(r[-1] for r in rows[1:9]),min(r[-1] for r in rows[9:]),flush=True)
    for n,t in [('nominal',p),('oversize',s)]:
        q=t['plunger'].translate((-D.travel,0,0))
        print(n,'plunger pressed PCB gap',gap(q,t['board']),flush=True)
        assert comparison(q,t['board'])[1]<.001 and comparison(q,t['front'])[1]<.001
    print('worst shelf error extra .30, still engaged mm', (D.key_gap-1.5-D.key_t)/D.slope)
def tilt(p):
    s=p['stand']
    out=[('tilt deg','ball to stand centered mm','button to stand mm','cable to stand mm','cable to ball exit mm','cable overlap mm^3','shell overlap mm^3')]
    # Both halves and all protrusions. Stand sphere clearance is specified
    # concentric. Gravity seating at the tangent point is checked separately.
    for angle in sorted({*range(6,30),17.5}):
        front=p['front'].rotate((-angle,0,0))
        back=p['back'].rotate((-angle,0,0))
        button=p['plunger'].rotate((-angle,0,0))
        tube=wire(external_path(angle),D.cable_d/2)
        d1,v1=comparison(front,s)
        d2,v2=comparison(back,s)
        db,v3=comparison(button.translate((0,-D.stand_gap,0)),s)
        dc,v4=comparison(tube,s)
        dt,v5=comparison(tube.translate((0,D.stand_gap,0)).rotate((angle,0,0)),p['back'])
        out.append([angle,*[round(v,6) for v in (min(d1,d2),db,dc,dt,v4+v5,v1+v2+v3)]])
        if angle in (6,17.5,29): print('tilt',out[-1],flush=True)
    write('tilt',out)
    print('mins/max',np.min(np.array(out[1:]),axis=0),np.max(np.array(out[1:]),axis=0),flush=True)
    return max(max(row[-2:]) for row in out[1:])
if __name__=='__main__':
    import sys
    p=partset()
    p.update(stage_parts())
    # A hose capsule has round end caps. Clip it square at the head exit.
    p['cable']=wire(inside_path()+[(-42,D.cable_z)],D.cable_d/2).trim_by_plane((0,0,-1),-(usbz-D.plug_h/2))
    s=stress(p)
    print('seam clearance',[(n,round(sk-radial(v),3)) for n,v in s.items() if n not in ('stand','front','back','plunger','cable')])
    print('min hard clearance back',read_min(p),read_min(s),flush=True)
    checks=[]
    if 'tilt' in sys.argv: checks.append(tilt(p))
    elif 'closure' in sys.argv: closure(p,s)
    else:
        for name,parts in [('nominal',p),('oversize',s)]:
            checks.append(matrix({i:v for i,v in parts.items() if i!='stand'},name))
        checks.append(insert(p))
        if 'quick' not in sys.argv: closure(p,s); checks.append(tilt(p))
    if not checks: checks.append(0.)
    print('peak intersected volume by test (mm^3)',checks)
    assert max(checks)<.01 and read_min(s)>1.5
