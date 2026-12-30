"""Generate printable button fit pieces and a dimensioned layout study.

Run with Python plus manifold3d, trimesh, networkx, numpy, matplotlib and pillow.
No firmware compilation or printer connection. Dimensions are mm.
"""
from pathlib import Path
import json
import zipfile
import numpy as np
import manifold3d as md
import trimesh
import matplotlib
matplotlib.use('Agg')
matplotlib.rcParams['svg.hashsalt']='grindcontroller-revision-b'
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Rectangle, Circle
from mpl_toolkits.mplot3d.art3d import Poly3DCollection

HERE = Path(__file__).resolve().parent
BUTTONS = HERE.parent / 'interface' / 'buttons'

def rounded(w, d, r):
    return md.CrossSection.square((w - 2*r, d - 2*r), center=True).offset(r, quality=48)

ICONS = {
    'back': [(-2.2,0),(-0.2,1.8),(-0.2,0.65),(2.2,0.65),(2.2,-0.65),(-0.2,-0.65),(-0.2,-1.8)],
    'confirm': [(-2,-0.1),(-1.2,-0.9),(-0.4,-0.1),(1.5,1.8),(2.2,1.1),(-1.2,-2.2)],
}

def button(kind, stem):
    body = rounded(8,6,0.7).extrude(3.2)
    flange = rounded(9.5,7.5,1).extrude(0.8).translate((0,0,3.2))
    shaft = rounded(3,3,0.4).extrude(stem).translate((0,0,4))
    # Mirror X: underside symbol reads correctly when viewed from the face.
    points = [(-x,y) for x,y in ICONS[kind]]
    cut = md.CrossSection([points]).extrude(0.41).translate((0,0,-0.01))
    return body + flange + shaft - cut

def gauge():
    shape = rounded(44,14,2).extrude(2.4)
    for i in range(3):
        cut = rounded(8.2+0.2*i,6.2+0.2*i,0.8+0.1*i).extrude(2.6)
        shape -= cut.translate((-14+14*i,0,-0.1))
    return shape

def mesh(solid):
    result = solid.to_mesh()
    return trimesh.Trimesh(vertices=np.array(result.vert_properties)[:,:3],
                           faces=np.array(result.tri_verts), process=True)

def export(name, solid, expected=None, count=1):
    m = mesh(solid)
    assert m.is_watertight and m.is_winding_consistent and m.volume > 0, name
    assert len(m.split()) == count, (name, len(m.split()), count)
    if expected is not None:
        assert np.allclose(m.extents, expected, atol=0.01), (name,m.extents)
    path = BUTTONS / name
    m.export(path)
    # Check the serialized STL too, rather than only the in-memory solid.
    loaded = trimesh.load_mesh(path)
    assert loaded.is_watertight and loaded.is_winding_consistent
    return {'file':name,'dimensions_mm':m.extents.round(3).tolist(),
            'solid_count':count,'watertight':True,'volume_mm3':round(float(m.volume),3)}

def button_preview():
    fig = plt.figure(figsize=(12,5), facecolor='#f4f6f7')
    for n, (kind, title) in enumerate([('back','BACK — outward face'),('confirm','CONFIRM — outward face'),('back','4 mm stem — inside view')]):
        ax = fig.add_subplot(1,3,n+1, projection='3d')
        m = mesh(button(kind,4))
        light=np.array([0.6,0.3,-1.0] if n<2 else [-0.5,-0.5,1.0])
        light /= np.linalg.norm(light)
        brightness=0.55+0.45*np.maximum(0,m.face_normals@light)
        colors=np.array([0.29,0.66,0.68])[None,:]*brightness[:,None]
        pocket=np.all(np.isclose(m.triangles[:,:,2],0.4,atol=0.005),axis=1)
        colors[pocket]=[0.10,0.25,0.27]
        ax.add_collection3d(Poly3DCollection(m.triangles, facecolors=colors, edgecolors='none'))
        ax.set(xlim=(-6,6),ylim=(-5,5),zlim=(0,9),title=title)
        ax.view_init(elev=-70 if n<2 else 28, azim=90 if n<2 else -55)
        ax.set_facecolor('#f4f6f7'); ax.set_box_aspect((12,10,9)); ax.set_axis_off()
    fig.suptitle('Printed captive buttons • 2 / 4 / 6 mm stem variants',fontsize=17,fontweight='bold')
    fig.text(0.5,0.04,'8 × 6 mm cap  |  recessed symbols  |  test actual switch travel before final lid',ha='center',fontsize=11)
    fig.savefig(BUTTONS/'button-preview.png',dpi=180,bbox_inches='tight'); plt.close(fig)

# Component envelopes in the actual coordinate system of the existing SCAD.
# No PCB, pin, switch or mounting-hole position is manufacturing geometry.
def layout_preview():
    fig = plt.figure(figsize=(15,10.5),facecolor='#f5f7fa')
    ax = fig.add_axes((0.05,0.19,0.69,0.70)); ax.set_aspect('equal')
    ax.set_facecolor('#f5f7fa')
    def rect(x,y,w,h,label,color,fs=9,alpha=1):
        ax.add_patch(FancyBboxPatch((x-w/2,y-h/2),w,h,boxstyle='round,pad=0,rounding_size=2',facecolor=color,edgecolor='#304252',linewidth=1,alpha=alpha))
        if label: ax.text(x,y,label,ha='center',va='center',fontsize=fs,color='#162b39')
    rect(0,0,120,120,'','#dce5ed'); rect(0,-94,120,68,'','#dce5ed')
    rect(139,0,150,150,'','#dce5ed')
    for x,w in [(0,120),(139,150)]:
        ax.add_patch(Rectangle((x-w/2+3,-w/2+3),w-6,w-6,fill=False,edgecolor='#8c9aa8',linestyle='--'))
        rect(x,0,80,12.7,'Load cell zone','#b6c0c9',8)
    rect(-18,37,62,26,'Socketed S3\ncarrier zone','#9dc9e1')
    rect(39,-30,26,40,'HX711','#cbbce5')
    rect(-20,-96,51,30.8,'Flat LiPo\n750 mAh candidate','#f2d191')
    rect(39,-102,16.5,28,'USB-C\ncharger','#b2dcc6',8)
    rect(0,-64,108,10,'OLED / encoder / BACK / CONFIRM interface','#85cbd0',8)
    # Power-stage space reservations, not component choices.
    rect(-37,-34,29,27,'Power\nstage','#b2dcc6',8)
    rect(181,51,18,22.52,'C3','#9dc9e1',8)
    rect(94,48,26,40,'HX711','#cbbce5')
    rect(139,-43,51,30.8,'Flat LiPo\n750 mAh candidate','#f2d191')
    rect(139,48,16.5,28,'USB-C\ncharger','#b2dcc6',8)
    rect(187,-21,29,27,'Power\nstage','#b2dcc6',8)
    rect(-63,-94,6,20,'','#e9a1a0'); ax.text(-71,-94,'Rocker',ha='left',va='center',fontsize=9)
    rect(217,-43,6,20,'','#e9a1a0'); ax.text(225,-43,'Rocker',ha='right',va='center',fontsize=9)
    for y in [-35,35]:
        for x in [59.5,64.5]: ax.add_patch(Circle((x,y),2.5,color='#cc718e'))
    rect(62,20,6,10,'','#cc718e')
    ax.annotate('Fixed-frame dock\n5 V / GND + alignment magnets',xy=(62,20),xytext=(90,-99),fontsize=9,arrowprops={'arrowstyle':'->','color':'#6d4659'},ha='right')
    ax.add_patch(Rectangle((-45,60),90,10,fill=False,edgecolor='#dc7445',linestyle='--',linewidth=1.5))
    ax.text(0,77,'Existing-hole attachment zone\ngeometry still to recover',ha='center',fontsize=9,color='#9c4a24')
    ax.text(139,88,'GC-C3 • water scale',ha='center',fontsize=12,fontweight='bold')
    ax.text(0,-142,'GC-S3 • coffee scale + front console',ha='center',fontsize=12,fontweight='bold')
    def dim(a,b,y,label):
        ax.annotate('',xy=(a,y),xytext=(b,y),arrowprops={'arrowstyle':'<->','lw':0.8})
        ax.text((a+b)/2,y+2,label,ha='center',fontsize=9)
    dim(-60,60,101,'120 mm'); dim(64,214,101,'150 mm')
    ax.set(xlim=(-103,269),ylim=(-154,115))
    # Mirror the component study to put water LEFT as requested. Text stays
    # readable; layout.scad mirrors the actual 3D geometry in the same way.
    ax.invert_xaxis(); ax.axis('off')
    fig.text(0.06,0.95,'Low-profile battery scales • proposed layout',fontsize=23,fontweight='bold',color='#182d40')
    fig.text(0.06,0.915,'Water LEFT of coffee • top view, covers removed • mm • revision B space study',fontsize=12,color='#536474')
    notes = [
      ('POWER','Both scales charge/run from USB-C.\nCoffee exports dock 5 V only with USB.\nRocker OFF leaves charging available.'),
      ('PCB DIRECTION','Two removable-ESP carrier PCBs.\nKiCad → JLCPCB prototype manufacture.\nPower-stage circuit is not yet validated.'),
      ('BUTTONS','Printed BACK / CONFIRM plungers.\n2, 4 and 6 mm test stems supplied.\nFinal hole centers follow actual OLED.'),
      ('FIT STATUS','Compact LiPo drawn to supplier size.\nOther zones include provisional envelopes.\n4 mm case gap is a design study.\nNo verified new mount or carrier holes.'),
    ]
    for i,(title,body) in enumerate(notes):
        yy=0.84-i*0.16
        fig.text(0.77,yy,title,fontsize=11,fontweight='bold',color='#24455e')
        fig.text(0.77,yy-0.027,body,fontsize=9.5,va='top',linespacing=1.6,color='#465a6b')
    fig.text(0.06,0.11,'HEIGHT STUDY',fontsize=11,fontweight='bold',color='#24455e')
    fig.text(0.06,0.077,'Existing envelope: 24.7 mm plus feet. Flat pack: 5.5 mm. Socketed ESP stack, wiring and moving-plate clearance still require measurement.',fontsize=10,color='#465a6b')
    fig.text(0.06,0.035,'LAYOUT REVIEW ONLY • Button fit pieces are printable; the revised full housings and grinder mount are not released for printing.',fontsize=10,fontweight='bold',color='#9c4a24')
    fig.savefig(HERE/'layout-preview.png',dpi=160)
    svg=HERE/'layout-preview.svg'
    fig.savefig(svg,metadata={'Date':None}); plt.close(fig)
    svg.write_text('\n'.join(line.rstrip() for line in svg.read_text(encoding='utf-8').splitlines())+'\n',encoding='utf-8')

def main():
    BUTTONS.mkdir(parents=True,exist_ok=True)
    report=[]; solids=[]
    for row,kind in enumerate(['back','confirm']):
        for col,stem in enumerate([2,4,6]):
            solid=button(kind,stem)
            report.append(export(f'{kind}-stem-{stem}mm.stl',solid,(9.5,7.5,4+stem)))
            solids.append(solid.translate((16*col,13*row,0)))
    report.append(export('lid-clearance-gauge.stl',gauge(),(44,14,2.4)))
    solids.append(gauge().translate((16,29,0)))
    combined=solids[0]
    for solid in solids[1:]:
        combined += solid
    report.append(export('button-test-set.stl',combined,count=7))
    (BUTTONS/'mesh-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    button_preview(); layout_preview()
    with zipfile.ZipFile(BUTTONS/'button-test-kit.zip','w',zipfile.ZIP_DEFLATED) as z:
        for p in sorted(BUTTONS.iterdir()):
            if p.suffix in {'.stl','.scad','.md','.json','.png'}: z.write(p,p.name)
    print(json.dumps({'checked_meshes':len(report),'all_watertight':True,'test_set_solids':7,'output':str(BUTTONS)},indent=2))

if __name__=='__main__': main()
