import adsk.core as c, adsk.fusion as f, math

def run(_context: str):
    app=c.Application.get()
    M=f.TemporaryBRepManager.get()
    P=lambda x,y,z:c.Point3D.create(x/10,y/10,z/10)
    def cyl(x,y,r,lo,hi,r2=None):
        return M.createCylinderOrCone(P(x,y,lo),r/10,P(x,y,hi),(r2 if r2 else r)/10)
    def block(x,y,w,h,lo,hi):
        return M.createBox(c.OrientedBoundingBox3D.create(P(x,y,(lo+hi)/2),c.Vector3D.create(1,0,0),c.Vector3D.create(0,1,0),w/10,h/10,(hi-lo)/10))
    def cut(a,b):
        assert M.booleanOperation(a,b,f.BooleanTypes.DifferenceBooleanType)
    def join(a,b):
        assert M.booleanOperation(a,b,f.BooleanTypes.UnionBooleanType)
    # mm, origin at the middle of the exterior rear face
    OD=57
    boardR=26.5
    postR=23.65
    holes=[(postR*math.cos(math.radians(t)),postR*math.sin(math.radians(t))) for t in (90,210,330)]
    tray=cyl(0,0,OD/2,0.65,6.6)
    join(tray,cyl(0,0,OD/2-.65,0,.65,OD/2))
    cut(tray,cyl(0,0,26.9,1,8))
    # Keyed recess engages a raised fin on the dock
    cut(tray,block(0,-28.8,5.6,2.4,-.3,2.4))
    bezel=cyl(0,0,OD/2,6.6,9.35)
    join(bezel,cyl(0,0,OD/2,9.35,10,OD/2-.65))
    cut(bezel,cyl(0,0,19,6,11))
    cut(bezel,cyl(0,0,20.95,8.15,11))
    cut(bezel,cyl(0,0,21.2,6,7.1))
    cut(bezel,block(0,-19,14,4.6,6,9))
    board=cyl(0,0,boardR,5.7,6.5)
    parts=[('01 Rear tray',tray,'Gray'),('02 Display bezel',bezel,'Black'),('03 PCB blank',board,'Green')]
    for i,(x,y) in enumerate(holes):
        join(tray,cyl(x,y,2.65,.9,5.7))
        # Rear entry, low head M2 x 7. Blind threads and locators in bezel.
        cut(tray,cyl(x,y,1.18,-.2,6))
        cut(tray,cyl(x,y,2.10,-.2,1.65))
        cut(board,cyl(x,y,1.9,5,7))
        cut(tray,cyl(x,y,1.86,4.85,6))
        join(bezel,cyl(x,y,1.6,5.15,6.8))
        cut(bezel,cyl(x,y,.82,5,9.2))
    # The asymmetric rim key prevents a 120-degree rotation.
    key=block(27.65,0,1.60,4.8,6.45,7.50)
    assert M.booleanOperation(key,cyl(0,0,28.5,6.3,7.6),f.BooleanTypes.IntersectionBooleanType)
    join(tray,key)
    cut(bezel,block(27.9,0,2.6,5.4,6.4,7.8))
    def stop(x,y,w,h,top):
        # Round plan-view ends with no sharp corners against a pouch.
        r=min(w,h)/2
        a=block(x,y,w if w<h else w-2*r,h if w>h else h-2*r,.90,top)
        for sign in [-1,1]:
            join(a,cyl(x+sign*(w/2-r),y+sign*(h/2-r),r,.90,top))
        join(tray,a)
    # Speaker sealed front cavity, three independent side slots along +Y
    sx,sy=-9.4,10.85
    land=block(sx,sy,12.9,17.9,.9,2.4)
    cut(land,block(sx,sy,10.9,15.9,.5,3))
    join(tray,land)
    duct=block(sx,25.3,11.5,10.1,.9,3.5)
    assert M.booleanOperation(duct,cyl(0,0,27.6,0,4),f.BooleanTypes.IntersectionBooleanType)
    join(tray,duct)
    join(tray,block(sx,20,11.5,1.0,.9,2.4))
    for i in [-1,0,1]:
        x=sx+3.45*i
        cut(tray,block(x,23.6,2.4,13,.95,1.90))
        cut(tray,block(x,25.65,2.4,10.7,.95,2.65))
    # Open-top speaker guides, leave gaps for leads. Low east rail clears ESP.
    stop(-16.75,14.9,1,5,4.35)
    stop(-16.75,4.0,1,2.0,4.35)
    stop(-2.05,9.3,1,12,3.0)
    stop(-2.05,18.25,1,2.2,4.25)
    stop(-10.4,1.125,4.2,.82,3.45)
    join(tray,block(sx,20.90,8.8,1.3,3.32,4.20))
    # Surround the whole microphone, seal to the PCB around its perimeter.
    ax,ay=-20,7.35
    join(tray,block(ax,ay,6.6,5.6,.90,5.50))
    join(tray,block(-23,ay,7,3.8,.9,4.1))
    cut(tray,block(ax,ay,4.8,3.8,1.55,5.8))
    cut(tray,block(-25,ay,10.2,1.9,1.55,3.25))
    mx,my=-21.15,-1.85
    # Drop-in motor cup, two independently flexible sectors.
    def radial(angle,r,length,width,lo,hi):
        u,v=math.cos(math.radians(angle)),math.sin(math.radians(angle))
        return M.createBox(c.OrientedBoundingBox3D.create(P(mx+r*u,my+r*v,(lo+hi)/2),c.Vector3D.create(u,v,0),c.Vector3D.create(-v,u,0),length/10,width/10,(hi-lo)/10))
    well=cyl(mx,my,6.10,.9,3.35)
    cut(well,cyl(mx,my,5.24,1,4))
    for angle in (55,235):
        tab=cyl(mx,my,6.10,.9,4.72)
        cut(tab,cyl(mx,my,5.24,.7,3.78))
        cut(tab,cyl(mx,my,5.24,3.78,4.14,4.88))
        cut(tab,cyl(mx,my,4.88,4.14,4.32))
        cut(tab,cyl(mx,my,4.88,4.32,4.80,5.36))
        assert M.booleanOperation(tab,radial(angle,5.6,2,2.6,.7,5),f.BooleanTypes.IntersectionBooleanType)
        join(well,tab)
        for offset in [-18,18]:
            cut(well,radial(angle+offset,5.65,2.1,.85,1.05,4.95))
    cut(well,radial(270,5.5,3,2.75,.6,5))
    cut(well,block(mx+6.3,my,1.55,8,.5,5))
    join(tray,well)
    for x in [-4,4]:
        cut(tray,cyl(x,-23,1.5,-.2,1.5))

    # Four-sided location only, no hold-down across the pouch.
    for x in [-10.8,10.8]:
        stop(x,-20.95,5,.95,2.8)
    stop(17.98,-10,1,10,2.9)
    stop(-16.4,-14,1,7,2.9)
    stop(6.3,1.45,12,.94,2.65)
    # Open guides locate the target carrier, leaving wire ends accessible.
    stop(0,-25.65,8,.8,2.6)
    for x in [-8.24,8.24]:
        stop(x,-23,.9,2.6,1.85)
    parts += [
        ('04 AMOLED envelope',cyl(0,0,20.5,8.25,9.83),'Glass'),
        ('05 Protected 402030 max',block(.85,-9.75,32.5,20.5,1,5.20),'Blue'),
        ('06 S3 MINI max',block(8.15,9,20.7,15.6,3.15,5.7),'Gray'),
        ('07 Speaker',block(sx,sy,13.2,18.2,2.40,5.10),'Black'),
        ('08 ERM',cyl(mx,my,5,1,3.70),'Gray'),
        ('09 Mic',block(ax,ay,4.1,3.1,4.60,5.7),'Blue'),
        ('10 NFC IC',block(21,1,3,3,5.15,5.7),'Yellow'),
        ('11 Haptic driver',block(20,-5,3,4.9,4.6,5.7),'Blue'),
        ('12 Amplifier',block(-19,12,3,3,4.95,5.7),'Yellow'),
        ('13 Tilt option',block(-5.2,21.7,3,3,4.7,5.7),'Blue'),
        ('14 Power area reserve',block(8,20.1,8,5,4.1,5.7),'Red'),
        ('15 Flex reserve',block(0,-11,13,18,6.55,8.1),'Yellow')]
    for j,(x,y) in enumerate(holes):
        screw=cyl(x,y,.8,1.65,8.65)
        join(screw,cyl(x,y,1.9,.20,1.65))
        cut(screw,block(x,y,2.4,.55,0,.80))
        cut(screw,block(x,y,.55,2.4,0,.80))
        parts.append(('Screw '+str(j+1)+' pilot envelope',screw,'Gray'))
    for j,x in enumerate([-4,4]):
        stud=cyl(x,-23,1.18,.28,.92)
        join(stud,cyl(x,-23,1.08,.92,1))
        parts.append(('Dock target '+str(j+1),stud,'Yellow'))
    # Auxiliary carrier rests on floor. Wire pads at ends, spacer above targets.
    parts.append(('21 Target PCB 15 x 4',block(0,-23,15,4,1,1.4),'Green'))
    parts.append(('22 Contact spacer',block(0,-23,10.6,3.4,1.4,5.55),'Gray'))
    for i,(name,a,color) in enumerate(parts):
        assert a.isSolid and a.lumps.count==1,name
        for label,b,_ in parts[:i]:
            if not a.boundingBox.intersects(b.boundingBox):continue
            check=M.copy(a)
            assert M.booleanOperation(check,b,f.BooleanTypes.IntersectionBooleanType)
            assert not check.lumps.count or check.volume<1e-8,(name,label,check.volume*1000)
    for label,gauge in [
        ('Battery',block(.85,-9.75,32.5,20.5,1.001,9)),
        ('Speaker',block(sx,sy,13.2,18.2,2.401,9)),
        ('Carrier',block(0,-23,15,4,1.001,9)),
        ('Mic',block(ax,ay,4.1,3.1,4.60,9)),
        ('Module',block(8.15,9,20.7,15.6,3.15,9)),
        ('Bare PCB',cyl(0,0,boardR,5.701,9))]:
        assert M.booleanOperation(gauge,tray,f.BooleanTypes.IntersectionBooleanType)
        assert not gauge.lumps.count or gauge.volume<1e-8,label
    print('Solid and vertical insertion checks finished')
    doc=app.documents.add(c.DocumentTypes.FusionDesignDocumentType)
    design=f.Design.cast(app.activeProduct)
    design.designType=f.DesignTypes.DirectDesignType
    root=design.rootComponent
    mat=next(lib.appearances for lib in app.materialLibraries if lib.name=='Fusion Appearance Library')
    for name,solid,color in parts:
        oc=root.occurrences.addNewComponent(c.Matrix3D.create())
        oc.component.name=name
        body=oc.component.bRepBodies.add(solid)
        body.name=name
        body.appearance=mat.itemByName('Plastic - Glossy (Black)' if color=='Glass' else 'Plastic - Matte ('+color+')')
    view=app.activeViewport
    cam=view.camera
    cam.viewOrientation=c.ViewOrientations.IsoTopRightViewOrientation
    cam.isFitView=True
    cam.isSmoothTransition=False
    view.camera=cam
    view.fit()
    print(doc.name,root.occurrences.count)
