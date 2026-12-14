"""Supplement check.py with exact B-rep contacts and the seated assembly."""
from check import *
def exact():
    # Broad face-on-face contacts are where STL roundoff is most visible.
    a=front()
    b=back()
    t=tray()
    d=cradle()
    w=key()
    pl=plunger()
    parts={'front':a,'back':b,'tray':t,'cradle':d,'key':w,'key_L':rot(w,180),
           'plunger':pl,'stand':stand()}
    overlap=[]
    for i,j in [('front','back'),('front','plunger'),('front','key'),('front','key_L'),
                ('tray','cradle'),('cradle','key'),('cradle','key_L')]:
        common=parts[i].intersect(parts[j])
        v=sum(abs(s.Volume()) for s in common.Solids())
        print('exact common',i,j,round(v,8),flush=True)
        overlap.append([i,j,round(v,8)])
        assert v<1e-5
    write('cad_contacts',[['part A','part B','exact solid overlap mm^3']]+overlap)
    # STEP contains the eight installed printed components. Electronics, cable
    # and fit ring are excluded so it cannot be confused with the PCB drawing.
    asm=cq.Assembly(name='Spindle Orb')
    clr={'front':'dfdbd1','back':'747b78','stand':'393f43','plunger':'ef7743',
         'tray':'66879b','cradle':'58aa94','key':'f59949','key_L':'f59949'}
    for n,p in parts.items():
        color=cq.Color(*(int(clr[n][i:i+2],16)/255 for i in (0,2,4)))
        if n!='stand':
            p=p.rotate((0,0,0),(1,0,0),-18).translate(V(0,-D.stand_gap,0))
        asm.add(p,name=n,color=color)
    asm.export(str(ROOT/'Spindle Orb.step'))
def seated(p):
    # Facets change tangent support height by hundredths. Solve actual rest
    # via first surface contact, with world X/Z and theta fixed.
    rows=[['angle deg','downshift mm','lowest ball above desk mm','STL contact threshold mm']]
    for angle in [6.,18.,29.]:
        # Unit shifts are relative to the spherical seat, Y positive up.
        f=p['front'].rotate((-angle,0,0));b=p['back'].rotate((-angle,0,0))
        support=p['stand']
        low=0.;high=.8
        for step in range(13):
            mid=(low+high)/2
            if any(fcl.collide(obj(q.translate((0,-mid,0))),obj(support),
               fcl.CollisionRequest(),fcl.CollisionResult()) for q in (f,b)):
                high=mid
            else: low=mid
        assert high<.8
        height=min(v.bounding_box()[1] for v in (f,b))-low+foot
        rows.append([angle,round(low,5),round(height,5),round(high-low,6)])
        print('seated',rows[-1],flush=True)
    write('seated',rows)
def worst(p):
    s=stress(p)
    cap=s['back']
    rows=[['moving item','obstacle','min gap mm','max overlap mm^3']]
    for name in ['tray','cradle']:
        path=[s[name].translate((0,0,-z)) for z in np.arange(0,34,1)]
        values=[comparison(q,s['front']) for q in path]
        rows.append([name+' oversize insertion','front',min(v[0] for v in values),max(v[1] for v in values)])
    # Worst case secondary check: shelf faces 0.3 proud in addition to
    # oversized internals. The wedge engages over a shorter length.
    sp=.3
    overtip=rail+(D.key_gap-5*sp-D.key_t)/D.slope
    keyr=s['key'].translate((-sp/D.slope,0,0))
    keyl=keyr.mirror((1,0,0))
    move=overtip-rail+.3
    path=[keyr.translate((-move,0,-v)) for v in np.arange(1,28)]
    path += [keyr.translate((-v,0,0)) for v in np.linspace(move,0,21)]
    for label,m in [('nominal guides',p['front']),('other adjusted key',keyl),('cradle',s['cradle'])]:
        values=[comparison(q,m) for q in path]
        rows.append(['oversize key (extra .30 shelf reserve)',label,min(v[0] for v in values),max(v[1] for v in values)])
    # Actual rear housing with closed over-size internals and keys positioned
    # on NOMINAL ramp contact. Probe 1.5 extra axial clearance directly.
    for n in ['tray','cradle','key','key_L','cell','plunger']:
        m=s[n].translate((0,0,-1.5))
        dist,v=comparison(m,cap)
        rows.append([n+' oversize shifted rearward 1.50','back',dist,v])
    # Rigid front guides are inside the skirt and project beyond the seam.
    inner=p['front'] ^ geo(cyl(sk-1,-20,-.03))
    d,v=comparison(inner,cap)
    rows.append(['integral front guide tails','back',d,v])
    low,high=0.,D.R
    # Bracket the first rear wall intersection before passing through it.
    for k in range(1,int(D.R)+1):
        if (inner.translate((0,0,-k))^cap).volume()>.0001:
            low,high=k-1.,float(k);break
    for _ in range(15):
        mid=(low+high)/2
        if (inner.translate((0,0,-mid))^cap).volume()>.0001: high=mid
        else: low=mid
    assert low>=1.5
    write('guide_travel',[['feature','axial clearance to rear mm'],['fixed rail tails',round(low,4)]])
    for row in rows[1:]:
        assert row[3]<.001, row
        row[2]=round(row[2],5);row[3]=round(row[3],6)
    write('tolerance',rows)
    print(rows[1:],flush=True)
if __name__=='__main__':
    import sys
    p=partset()
    p.update(stage_parts())
    if 'exact' in sys.argv or len(sys.argv)==1: exact()
    if 'worst' in sys.argv or len(sys.argv)==1: worst(p)
    if 'seated' in sys.argv or len(sys.argv)==1: seated(p)
