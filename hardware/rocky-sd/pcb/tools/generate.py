"""Cloud KiCad placement and pin-map validation; NOT a fabrication release."""
from pathlib import Path
import csv,json,subprocess,xml.etree.ElementTree as ET
import pcbnew as k
from design import circuit,schematic,ident
import shutil
import cairosvg
OUT=Path(__file__).resolve().parents[1]/'generated'

def pt(x,y):return k.VECTOR2I(k.FromMM(x),k.FromMM(y))
def layers(*ids):
    result=k.LSET()
    for layer in ids:result.AddLayer(layer)
    return result
def line(board,a,b,layer=k.F_SilkS,width=.15):
    s=k.PCB_SHAPE();s.SetShape(k.SHAPE_T_SEGMENT);s.SetStart(pt(*a));s.SetEnd(pt(*b));s.SetWidth(k.FromMM(width));s.SetLayer(layer);board.Add(s)
def pad(fp,num,x,y,smd=False,size=(1.7,1.7)):
    p=k.PAD(fp);p.SetNumber(str(num));p.SetPosition(pt(x,y));p.SetSize(pt(*size))
    p.SetShape(k.PAD_SHAPE_RECT if smd else k.PAD_SHAPE_CIRCLE)
    p.SetAttribute(k.PAD_ATTRIB_SMD if smd else k.PAD_ATTRIB_PTH)
    p.SetLayerSet(layers(k.F_Cu,k.F_Paste,k.F_Mask) if smd else layers(k.F_Cu,k.B_Cu,k.F_Mask,k.B_Mask))
    if not smd:p.SetDrillSize(pt(1,1))
    fp.Add(p)
def custom(name):
    fp=k.FOOTPRINT(None);fp.SetFPID(k.LIB_ID('GC',name))
    if name.startswith('RA_1x'):
        for i in range(int(name.split('1x')[1])):pad(fp,i+1,i*2.54,0)
    elif 'ROW' in name:
        n=22 if name.startswith('S3') else 8
        for i in range(n):
            pad(fp,i+1,(n-1-i)*2.54 if n==22 else i*2.54,0)
            if name=='S3_ROW_R':pad(fp,i+1,(n-1-i)*2.54,-2.54)
    elif name=='L_4x4_REVIEW':
        for num,x in [(1,-1.7),(2,1.7)]:pad(fp,num,x,0,True,(1.6,3.8))
    else:raise ValueError(name)
    if 'ROW' in name:
        length=(21 if name.startswith('S3') else 7)*2.54
        y0=-4.04 if name=='S3_ROW_R' else -1.5
        corners=[(-1.5,y0),(length+1.5,y0),(length+1.5,1.5),(-1.5,1.5)]
        for i in range(4):
            a,z=corners[i],corners[(i+1)%4]
            item=k.PCB_SHAPE(fp);item.SetShape(k.SHAPE_T_SEGMENT);item.SetStart(pt(*a));item.SetEnd(pt(*z));item.SetWidth(k.FromMM(.05));item.SetLayer(k.F_CrtYd);fp.Add(item)
    return fp
def load(p):
    lib,name=p['footprint'].split(':')
    if lib=='GC':
        source=Path(__file__).resolve().parents[1]/'footprints/GC.pretty'
        candidate=source/(name+'.kicad_mod')
        return k.FootprintLoad(str(source),name) if candidate.exists() else custom(name)
    ep=lib=='Package_SO' and name.startswith('SOIC-8-1EP')
    if ep:name='SOIC-8_3.9x4.9mm_P1.27mm'
    fp=k.FootprintLoad('/usr/share/kicad/footprints/'+lib+'.pretty',name)
    if not fp:raise RuntimeError('Missing footprint '+lib+':'+name)
    if ep:pad(fp,9,0,0,True,(2.29,3.0))
    return fp
def board(d,path):
    b=k.BOARD();b.GetDesignSettings().SetCopperLayerCount(2);b.GetDesignSettings().SetBoardThickness(k.FromMM(1.6))
    nets={};fps={}
    for name in sorted({v for p in d['parts'] for v in p['pins'].values() if v is not None}):
        net=k.NETINFO_ITEM(b,name);b.Add(net);nets[name]=net
    for p in d['parts']:
        fp=load(p);fp.SetReference(p['ref']);fp.SetValue(p['value']);b.Add(fp);fp.SetPosition(pt(*p['xy']))
        if p.get('rotation'):fp.SetOrientationDegrees(p['rotation'])
        link=fp.GetPath()
        link.clear()
        append=getattr(link,'push_back',None) or getattr(link,'append',None)
        append(k.KIID(ident(d['board'])));append(k.KIID(ident(d['board']+p['ref'])))
        fp.SetPath(link)
        if p['footprint'].startswith('GC:'):
            lib=OUT/'GC.pretty';lib.mkdir(exist_ok=True)
            save=fp.Duplicate();save.SetPosition(pt(0,0));save.SetOrientationDegrees(0);save.SetReference('REF**')
            k.FootprintSave(str(lib),save)
            assert (lib/(p['footprint'].split(':')[1]+'.kicad_mod')).exists(),'Could not save project footprint'
        fp.Reference().SetTextSize(pt(1,1));fp.Reference().SetTextThickness(k.FromMM(.12));fp.Value().SetVisible(False);fp.Reference().SetVisible(False)
        connected=set()
        for pp in fp.Pads():
            num=pp.GetNumber();net=p['pins'].get(num)
            if net is not None:pp.SetNet(nets[net]);connected.add(num)
        expected={num for num,net in p['pins'].items() if net is not None}
        assert connected==expected,(p['ref'],'footprint map',connected,expected)
        fps[p['ref']]=fp
    w,h=d['size_mm']
    for a,z in [((0,0),(w,0)),((w,0),(w,h)),((w,h),(0,h)),((0,h),(0,0))]:line(b,a,z,k.Edge_Cuts,.05)
    for text,x,y in [(d['board'].upper()+' A0 REVIEW',w/2,1.5),('UNROUTED - DO NOT ORDER',w/2,h-7)]:
        t=k.PCB_TEXT(b);t.SetText(text);t.SetPosition(pt(x,y));t.SetTextSize(pt(1,1));t.SetTextThickness(k.FromMM(.15));t.SetLayer(k.F_SilkS);b.Add(t)
    x=93.5 if d['board']=='gc-s3' else 60
    z=k.ZONE(b);z.SetIsRuleArea(True);z.SetLayerSet(layers(k.F_Cu,k.B_Cu))
    z.SetDoNotAllowCopperPour(True);z.SetDoNotAllowTracks(True);z.SetDoNotAllowVias(True)
    outline=z.Outline();outline.NewOutline()
    for px,py in [(x,0),(w,0),(w,34),(x,34)]:outline.Append(k.FromMM(px),k.FromMM(py))
    b.Add(z);k.SaveBoard(str(path),b)
    assert len(list(k.LoadBoard(str(path)).GetFootprints()))==len(d['parts'])
    return fps
def csvfile(path,cols,rows):
    with path.open('w',newline='') as f:
        w=csv.writer(f);w.writerow(cols);w.writerows(rows)
def quoting(d,folder,fps):
    p=d['parts'];smt=[x for x in p if x['assembly']=='SMT']
    csvfile(folder/'bare-pcb-parts.csv',['Designator','Value','Footprint','Manufacturer Part Number','Fit','Status'],[[x['ref'],x['value'],x['footprint'],x['mpn'],x['assembly'],'PRELIMINARY - part/footprint review required'] for x in p if not x['ref'].startswith('TP')])
    csvfile(folder/'assembly-bom-PRELIMINARY.csv',['Comment','Designator','Footprint','LCSC Part #','Manufacturer Part Number'],[[x['value'],x['ref'],x['footprint'],x.get('lcsc',''),x['mpn']] for x in smt])
    csvfile(folder/'assembly-cpl-PRELIMINARY.csv',['Designator','Mid X','Mid Y','Layer','Rotation'],[[x['ref'],f'{x["xy"][0]:.4f}mm',f'{d["size_mm"][1]-x["xy"][1]:.4f}mm','top',f'{fps[x["ref"]].GetOrientationDegrees():.1f}'] for x in smt])
    csvfile(folder/'owner-fit-parts.csv',['Designator','Value','Footprint','Notes'],[[x['ref'],x['value'],x['footprint'],x['notes']] for x in p if x['assembly']=='hand'])
    (folder/'quote-settings.json').write_text(json.dumps({'status':'PRELIMINARY - not an order package','board':d['board'],'size_mm':d['size_mm'],'layers':2,'thickness_mm':1.6,'copper_oz':1,'quantities_to_compare':[5,10],'bare_option':'Bare boards plus all fitted parts and hand-assembly supplies','assembly_option':'Same PCB, top-side SMT only; owner-fitted sockets/modules/connectors listed separately','smt_component_count':len(smt),'owner_fit_component_count':sum(x['assembly']=='hand' for x in p),'not_price_ready':['No released Gerbers; unrouted placement','LCSC part IDs not yet matched','CPL rotation/polarity requires review after final routing'],'release_blockers':d['release_blockers']},indent=2)+'\n')
def run(cmd):
    r=subprocess.run(cmd,text=True,capture_output=True);print(' '.join(cmd),r.returncode)
    if r.returncode:print((r.stdout+r.stderr)[-2500:])
    return r
def main():
    OUT.mkdir(exist_ok=True);summaries=[]
    for name in ['gc-s3','gc-c3']:
        d=circuit(name);folder=OUT/name;folder.mkdir(exist_ok=True)
        (folder/'circuit.json').write_text(json.dumps(d,indent=2)+'\n')
        sch=folder/(name+'.kicad_sch');schematic(d,sch)
        pcb=folder/(name+'.kicad_pcb');fps=board(d,pcb);quoting(d,folder,fps)
        (folder/(name+'.kicad_pro')).write_text(json.dumps({'meta':{'filename':name+'.kicad_pro','version':1}},indent=2))
        (folder/'fp-lib-table').write_text('(fp_lib_table (version 7) (lib (name "GC") (type "KiCad") (uri "${KIPRJMOD}/../GC.pretty") (options "") (descr "GrindController project footprints")))\n')
        (folder/(name+'.kicad_dru')).write_text('(version 1)\n(rule "Fine-pitch package clearance" (constraint clearance (min 0.15mm)))\n')
        nf=folder/'pin-map.net'
        assert run(['kicad-cli','sch','export','netlist','--format','kicadxml','-o',str(nf),str(sch)]).returncode==0,'Schematic parse failed'
        actual={}
        for net in ET.parse(nf).findall('.//nets/net'):
            for node in net.findall('node'):actual[(node.attrib['ref'],node.attrib['pin'])]=net.attrib['name'].removeprefix('/')
        expected={(p['ref'],pin):net for p in d['parts'] for pin,net in p['pins'].items() if net is not None}
        actual={key:value for key,value in actual.items() if not key[0].startswith('#FLG')}
        no_connects={(p['ref'],pin) for p in d['parts'] for pin,net in p['pins'].items() if net is None}
        assert set(actual)==set(expected)|no_connects,'Missing or unexpected schematic pins'
        assert all(actual[key].startswith('unconnected-') for key in no_connects),'A no-connect pin was wired'
        connected={key:value for key,value in actual.items() if key not in no_connects}
        assert connected==expected,('Pin-map mismatch',set(connected.items())^set(expected.items()))
        preview=folder/'preview';preview.mkdir(exist_ok=True)
        assert run(['kicad-cli','pcb','export','svg','-l','F.Cu,F.Silkscreen,Edge.Cuts','--mode-single','--page-size-mode','2','-o',str(preview/(name+'-placement.svg')),str(pcb)]).returncode==0
        cairosvg.svg2png(url=str(preview/(name+'-placement.svg')),write_to=str(preview/(name+'-placement.png')),output_width=1600)
        assert run(['kicad-cli','sch','export','svg','-o',str(preview)+'/',str(sch)]).returncode==0
        assert run(['kicad-cli','pcb','drc','--format','json','-o',str(folder/'drc-OPEN.json'),str(pcb)]).returncode==0
        assert run(['kicad-cli','sch','erc','--format','json','-o',str(folder/'erc-OPEN.json'),str(sch)]).returncode==0
        erc=json.loads((folder/'erc-OPEN.json').read_text())
        erc_count=sum(len(sheet.get('violations',[])) for sheet in erc.get('sheets',[]))
        findings=json.loads((folder/'drc-OPEN.json').read_text())
        s={'board':name,'kicad_version':k.GetBuildVersion(),'connected_pins_checked':len(expected),'schematic_netlist_matches_manifest':True,'native_board_roundtrip':True,'tracks_routed':0,'unconnected_items':len(findings.get('unconnected_items',[])),'violations':len(findings.get('violations',[])),'erc_violations':erc_count,'manufacturing_release':False}
        summaries.append(s);print(json.dumps(s))
    (OUT/'checks.json').write_text(json.dumps(summaries,indent=2)+'\n')
if __name__=='__main__':main()
