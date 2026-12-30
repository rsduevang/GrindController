"""Review-stage carrier circuit data, common to bare and SMT options.

No manufacturing release: ESP geometry, source budget, thermal/NTC behavior,
cell ratings and PCB routing still need acceptance. No fabricated LCSC IDs.
"""
import json
from pathlib import Path
from uuid import uuid5, NAMESPACE_URL

ROOT=Path(__file__).resolve().parents[1]
R='Resistor_SMD:R_0603_1608Metric'
C='Capacitor_SMD:C_0805_2012Metric'
C6='Capacitor_SMD:C_0603_1608Metric'
SOT23='Package_TO_SOT_SMD:SOT-23'
SOT6='Package_TO_SOT_SMD:SOT-23-6'
SOD='Diode_SMD:D_SOD-123'
SMA='Diode_SMD:D_SMA'
PH2='Connector_JST:JST_PH_S2B-PH-K_1x02_P2.00mm_Horizontal'
FPUSB='Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12'

def ident(text): return str(uuid5(NAMESPACE_URL,'grindcontroller-pcb-review/'+text))

def base_circuit(board):
    coffee=board=='gc-s3'
    parts=[]
    def add(ref,value,footprint,pins,xy,mpn='',group='power',assembly='SMT',names=None,notes=''):
        parts.append(dict(ref=ref,value=value,footprint=footprint,pins={str(k):v for k,v in pins.items()},xy=xy,mpn=mpn,group=group,assembly=assembly,names=names or {},notes=notes))
    def r(ref,val,a,b,x,y,assembly='SMT',mpn=''):
        add(ref,val,R,{1:a,2:b},[x,y],mpn=mpn,assembly=assembly)
    def cap(ref,val,a,b,x,y,small=False):
        add(ref,val,C6 if small else C,{1:a,2:b},[x,y],mpn='VERIFY_CAPACITANCE_BIAS_RATING')
    def diode(ref,a,k,x,y):
        add(ref,'SS34',SMA,{1:k,2:a},[x,y],mpn='SS34',names={'1':'K','2':'A'})
    usb={'A1':'GND','A4':'USB_RAW','A5':'CC1','A6':None,'A7':None,'A8':None,'A9':'USB_RAW','A12':'GND',
         'B1':'GND','B4':'USB_RAW','B5':'CC2','B6':None,'B7':None,'B8':None,'B9':'USB_RAW','B12':'GND','S1':'GND'}
    add('J1','USB-C POWER ONLY',FPUSB,usb,[8,4],mpn='TYPE-C-31-M-12',assembly='SMT',notes='Power input; do not connect USB data to ESP here. USB current advertisement/controller still a release gate.')
    r('R1','5.1k 1%','CC1','GND',4,10,mpn='RC0603FR-075K1L')
    r('R2','5.1k 1%','CC2','GND',10,10,mpn='RC0603FR-075K1L')
    add('F1','1.5A hold PTC','Fuse:Fuse_1206_3216Metric',{1:'USB_RAW',2:'USB_FUSED'},[16,8],mpn='VERIFY_PTC_DERATING')
    diode('D1','USB_FUSED','INPUT_5V',16,13)
    cap('C1','10u 10V X7R','INPUT_5V','GND',22,12)
    if not coffee:
        add('J2','DOCK INPUT 5V/GND','GC:RA_1x02',{1:'DOCK_RAW',2:'GND'},[68,8],assembly='hand')
        diode('D4','DOCK_RAW','INPUT_5V',24,7)
    add('J3','BATTERY 1S PROTECTED',PH2,{1:'BAT',2:'GND'},[5,43],assembly='hand',notes='Verify polarity on actual pouch lead; requires approved current rating/protection.')
    add('J4','PACK NTC 10k B3435',PH2,{1:'NTC_PROBE',2:'GND'},[17,43],assembly='hand',notes='External insulated cell thermistor; actual temperature window must be validated.')
    add('U1','TP4056 ESOP8','Package_SO:SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.29x3mm',
        {1:'TEMP',2:'PROG',3:'GND',4:'INPUT_5V',5:'BAT',6:'CHG_DONE_N',7:'CHG_ACTIVE_N',8:'CHG_ENABLE',9:'GND'},[13,23],mpn='TP4056-42-ESOP8',
        names={'1':'TEMP','2':'PROG','3':'GND','4':'VCC','5':'BAT','6':'STDBY_N','7':'CHRG_N','8':'CE','9':'EP'},notes='Exact manufacturer/order code and EP drawing must be verified before release.')
    r('R3','6.04k 1%','PROG','GND',7,28,mpn='RC0603FR-076K04L')
    r('R4','7.15k 1%','INPUT_5V','TEMP',5,33)
    r('R5','590k 1%','TEMP','GND',11,33)
    r('R18','1k 1%','TEMP','NTC_PROBE',17,33)
    r('R6','100k','CHG_ENABLE','GND',23,30)
    add('JP1','CHARGE COMMISSION LINK','Jumper:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm',{1:'INPUT_5V',2:'CHG_ENABLE'},[24,24],assembly='DNP',notes='OPEN by default. Close only after cell, NTC window and source budget are accepted.')
    cap('C2','10u 10V X7R','BAT','GND',21,35)
    for ref,net,x in [('TP1','BAT',4),('TP2','INPUT_5V',9),('TP3','GND',14),('TP4','CHG_ACTIVE_N',19),('TP5','CHG_DONE_N',24)]:
        add(ref,net,'TestPoint:TestPoint_Pad_D1.5mm',{1:net},[x,38],assembly='DNP')
    # AN1149-style external load sharing. PMOS drain BAT / source SYS is intentional.
    diode('D2','INPUT_5V','SYS_UNSW',30,13)
    add('Q1','AO3401A P-MOS',SOT23,{1:'INPUT_5V',2:'SYS_UNSW',3:'BAT'},[29,22],mpn='AO3401A',names={'1':'G','2':'S','3':'D'})
    r('R7','100k','INPUT_5V','GND',31,28)
    add('J5','ROCKER SYSTEM POWER',PH2,{1:'SYS_UNSW',2:'SYS_SW'},[30,43],assembly='hand',notes='External SPST rocker. Charging/dock bypass this switch.')
    cap('C3','10u 10V X7R','SYS_SW','GND',36,32)
    add('U2','TPS61023DRLR','Package_TO_SOT_SMD:SOT-563',
        {1:'BOOST_FB',2:'BOOST_ENABLE',3:'SYS_SW',4:'GND',5:'BOOST_SW',6:'BOOST_5V'},[35,24],mpn='TPS61023DRLR',names={'1':'FB','2':'EN','3':'VIN','4':'GND','5':'SW','6':'VOUT'})
    add('L1','1uH shielded >=4A','GC:L_4x4_REVIEW',{1:'SYS_SW',2:'BOOST_SW'},[36,18],mpn='VERIFY_INDUCTOR_ISAT_DCR_HEIGHT')
    r('R8','732k 1%','BOOST_5V','BOOST_FB',40,20)
    r('R9','100k 1%','BOOST_FB','GND',41,26)
    cap('C4','22u 10V X7R','BOOST_5V','GND',42,31)
    cap('C5','22u 10V X7R','BOOST_5V','GND',47,31)
    add('U3','TLV809EA30DBZR',SOT23,{1:'GND',2:'BOOST_ENABLE',3:'SYS_SW'},[46,23],mpn='TLV809EA30DBZR',names={'1':'GND','2':'RESET_N','3':'VDD'},notes='3.0 V supervisor candidate; validate cutoff and low-cell recovery, not a battery protector.')
    cap('C6','100n 16V','SYS_SW','GND',47,18,True)
    diode('D3','BOOST_5V','CARRIER_5V',47,12)
    add('JP2','RUN / USB SERVICE DISCONNECT','GC:RA_1x02',{1:'CARRIER_5V',2:'ESP_5V'},[37,2.5],assembly='hand',notes='Remove shunt before plugging USB into ESP; never connect external supply and onboard USB simultaneously. OTA needs no change.')
    # HX711 independent analog regulator; powered from switched 5 V and ESP 3V3 logic.
    ax=64 if coffee else 49
    add('U4','HX711','Package_SO:SOIC-16_3.9x9.9mm_P1.27mm',
        {1:'CARRIER_5V',2:'ADC_BASE',3:'AVDD',4:'ADC_FB',5:'GND',6:'VBG',7:'GND',8:'GND',9:'AIN_N',10:'AIN_P',11:'HX_SCK',12:'HX_DT',13:None,14:'GND',15:'GND',16:'ESP_3V3'},[ax,39],mpn='HX711',group='analog',names={'1':'VSUP','2':'BASE','3':'AVDD','4':'VFB','5':'AGND','6':'VBG','7':'INB_N','8':'INB_P','9':'INA_N','10':'INA_P','11':'PD_SCK','12':'DOUT','13':'XO','14':'XI','15':'RATE','16':'DVDD'})
    add('Q2','MMBT3906 PNP',SOT23,{1:'ADC_BASE',2:'CARRIER_5V',3:'AVDD'},[ax-10,36],mpn='MMBT3906',group='analog',names={'1':'B','2':'E','3':'C'})
    add('R10','20k 1%',R,{1:'AVDD',2:'ADC_FB'},[ax-10,41],group='analog')
    add('R11','12k 1%',R,{1:'ADC_FB',2:'GND'},[ax-10,45],group='analog')
    add('C7','10u 10V X7R',C,{1:'AVDD',2:'GND'},[ax+10,34],group='analog')
    add('C8','100n 16V',C6,{1:'VBG',2:'GND'},[ax-5,46],group='analog')
    add('C9','100n 16V',C6,{1:'ESP_3V3',2:'GND'},[ax+9,39],group='analog')
    add('R12','1k',R,{1:'CELL_P',2:'AIN_P'},[ax+9,44],group='analog')
    add('R13','1k',R,{1:'CELL_N',2:'AIN_N'},[ax+14,44],group='analog')
    add('C10','10n C0G',C6,{1:'AIN_P',2:'AIN_N'},[ax+16,39],group='analog')
    add('J6','LOAD CELL E+ E- A+ A-','GC:RA_1x04',{1:'AVDD',2:'GND',3:'CELL_P',4:'CELL_N'},[ax+10,48],assembly='hand',group='analog',notes='Wire by function, not color; shield strain relief on stationary frame.')
    if coffee:
        left=['ESP_3V3','ESP_3V3',None,'HX_DT','HX_SCK',None,None,'BTN_CONFIRM',None,None,None,'OLED_SDA',None,None,'OLED_SCL','ENC_A','ENC_B','ENC_PUSH','BTN_BACK','GRIND_GPIO','ESP_5V','GND']
        right=['GND']+[None]*19+['GND','GND']
        add('JESP1','S3 LEFT 22 — VERIFY ACTUAL BOARD','GC:S3_ROW_L',{i+1:v for i,v in enumerate(left)},[39,6],assembly='hand',group='interface',notes='Provisional DevKitC-style logical order. Supplier clone pin map and row spacing must be verified.')
        add('JESP2','S3 RIGHT 22 — VERIFY ACTUAL BOARD','GC:S3_ROW_R',{i+1:v for i,v in enumerate(right)},[39,31.4],assembly='hand',group='interface')
        add('J7','OLED ENCODER BACK CONFIRM','GC:RA_1x10',{1:'ESP_3V3',2:'GND',3:'OLED_SDA',4:'OLED_SCL',5:'ENC_A',6:'ENC_B',7:'ENC_PUSH',8:'BTN_BACK',9:'BTN_CONFIRM',10:'GND'},[3,48],group='interface',assembly='hand',notes='Harness pin order is new carrier order, NOT a verified OLED PCB header order.')
        add('Q3','2N7002',SOT23,{1:'GRIND_GATE',2:'GND',3:'SSR_NEG'},[84,39],group='interface',mpn='2N7002',names={'1':'G','2':'S','3':'D'})
        add('R14','1k',R,{1:'GRIND_GPIO',2:'GRIND_GATE'},[84,34],group='interface')
        add('R15','100k',R,{1:'GRIND_GATE',2:'GND'},[89,34],group='interface')
        add('JP3','SSR DISABLED FOR BENCH','Jumper:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm',{1:'CARRIER_5V',2:'SSR_POS'},[87,43],assembly='DNP',group='interface')
        add('J8','FUTURE SSR INPUT + / -','GC:RA_1x02',{1:'SSR_POS',2:'SSR_NEG'},[90,48],group='interface',assembly='hand',notes='Low voltage ONLY. Open JP3; motor interlock review #10 remains separate.')
        add('U5','TPS2553DBVR',SOT6,{1:'USB_FUSED',2:'GND',3:'DOCK_EN',4:'DOCK_FAULT_N',5:'DOCK_ILIM',6:'DOCK_LIMITED'},[23,5],mpn='TPS2553DBVR',names={'1':'IN','2':'GND','3':'EN','4':'FAULT_N','5':'ILIM','6':'OUT'})
        add('R16','59k 1%',R,{1:'DOCK_ILIM',2:'GND'},[28,5])
        add('R17','100k',R,{1:'DOCK_EN',2:'GND'},[29,10])
        add('JP4','DOCK COMMISSION LINK','Jumper:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm',{1:'USB_FUSED',2:'DOCK_EN'},[33,4],assembly='DNP',notes='Default OFF until USB current budget and dock fault testing pass. 59k sets <=500mA candidate limit; water load + charging must fit.')
        diode('D4','DOCK_LIMITED','DOCK_OUT',4,19)
        add('J2','DOCK OUTPUT 5V / GND','GC:RA_1x02',{1:'DOCK_OUT',2:'GND'},[2,25],assembly='hand')
    else:
        left=['ESP_5V','GND','ESP_3V3','HX_DT',None,None,None,None]
        right=['HX_SCK',None,None,None,None,None,None,None]
        add('JESP1','C3 LEFT 8 — VERIFY ACTUAL BOARD','GC:C3_ROW_L',{i+1:v for i,v in enumerate(left)},[39,5],assembly='hand',group='interface')
        add('JESP2','C3 RIGHT 8 — VERIFY ACTUAL BOARD','GC:C3_ROW_R',{i+1:v for i,v in enumerate(right)},[39,20.24],assembly='hand',group='interface')
    return {'board':board,'revision':'A0 REVIEW ONLY','size_mm':[96,50] if coffee else [70,50],
            'thickness_mm':1.6,'layers':2,'copper_oz':1,'parts':parts,
            'release_blockers':['Actual ESP pinout and socket dimensions','USB-C advertised current and shared source budget','Battery current/protection and NTC validation','Thermal, UVLO recovery and radio peaks','Mechanical fit and RF clearance','Placement overlaps, routing and independent ERC/DRC review','Exact manufacturer/footprint and JLC/LCSC matches']}

def circuit(board):
    from bq_power import revise
    return revise(base_circuit(board))

def q(value):return json.dumps(str(value))

def schematic(d,dest):
    """Editable typed schematic, on-grid pins, project-local symbol library."""
    import math
    rootid=ident(d['board']);syms=[];instances=[];wires=[]
    columns=9;rows=math.ceil(len(d['parts'])/columns)
    pitch=min(95,680/max(1,rows-1))
    for i,p in enumerate(d['parts']):
        ref=p['ref'];name='GC_Review:'+ref;uid=ident(d['board']+ref)
        x=25.4+(i%columns)*127;y=50.8+round((i//columns)*pitch/1.27)*1.27
        n=len(p['pins']);half=(n+1)//2;h=2*max(5.08,half*1.27+2.54)
        body=f'(rectangle (start -17.78 {h/2}) (end 17.78 {-h/2}) (stroke (width 0.254) (type default)) (fill (type background)))'
        defs=[]
        for j,(num,net) in enumerate(p['pins'].items()):
            left=j<half;row=j if left else j-half;px=-22.86 if left else 22.86;py=half*1.27-row*2.54
            typ=p.get('pin_types',{}).get(num,'passive')
            defs.append(f'(pin {typ} line (at {px} {py} {0 if left else 180}) (length 5.08) (name {q(p["names"].get(num,num))} (effects (font (size 1 1)))) (number {q(num)} (effects (font (size 1 1)))))')
            wx=round(x+px,6);wy=round(y-py,6)
            if net is not None:
                wires.append(f'(label {q(net)} (at {wx} {wy} {0 if left else 180}) (effects (font (size 1 1)) (justify {"right" if left else "left"} bottom)) (uuid {ident(uid+num+"label")}))')
            else:wires.append(f'(no_connect (at {wx} {wy}) (uuid {ident(uid+num+"nc")}))')
        syms.append(f'(symbol {q(name)} (pin_names (offset 0.508)) (in_bom yes) (on_board yes) (property "Reference" "U" (at 0 0 0) (effects (font (size 1 1)))) (property "Value" {q(p["value"])} (at 0 -3 0) (effects (font (size 1 1)))) (symbol {q(ref+"_0_1")} {body}) (symbol {q(ref+"_1_1")} {" ".join(defs)}))')
        pins=' '.join(f'(pin {q(num)} (uuid {ident(uid+num)}))' for num in p['pins'])
        props=' '.join(f'(property {q(k)} {q(v)} (at {x} {y-h/2-3-j*2.54} 0) (effects (font (size 1 1)){" hide" if k=="Footprint" else ""}))' for j,(k,v) in enumerate([('Reference',ref),('Value',p['value']),('Footprint',p['footprint'])]))
        instances.append(f'(symbol (lib_id {q(name)}) (at {x} {y} 0) (unit 1) (in_bom yes) (on_board yes) (dnp no) (uuid {uid}) {props} {pins} (instances (project {q(d["board"])} (path "/{rootid}" (reference {q(ref)}) (unit 1)))))')
    flag='(symbol "GC_Review:SupplyFlag" (power) (pin_numbers hide) (pin_names (offset 0) hide) (in_bom no) (on_board no) (property "Reference" "#FLG" (at 0 0 0) (effects (font (size 1 1)) hide)) (property "Value" "PWR_FLAG" (at 0 2.54 0) (effects (font (size 1 1)))) (symbol "SupplyFlag_0_1" (polyline (pts (xy 0 0) (xy 0 2.54) (xy -1.27 1.27) (xy 0 0) (xy 1.27 1.27) (xy 0 2.54)) (stroke (width 0) (type default)) (fill (type none)))) (symbol "SupplyFlag_1_1" (pin power_out line (at 0 0 90) (length 0) (name "pwr" (effects (font (size 1 1)))) (number "1" (effects (font (size 1 1)))))))'
    syms.append(flag)
    for i,net in enumerate(d.get('power_flags',[])):
        x=50.8+i*76.2;y=779.78;uid=ident(d['board']+'flag'+net);ref='#FLG'+str(i+1)
        wires.append(f'(label {q(net)} (at {x} {y} 0) (effects (font (size 1 1)) (justify left bottom)) (uuid {ident(uid+"label")}))')
        instances.append(f'(symbol (lib_id "GC_Review:SupplyFlag") (at {x} {y} 0) (unit 1) (in_bom no) (on_board no) (dnp no) (uuid {uid}) (property "Reference" {q(ref)} (at {x} {y} 0) (effects (font (size 1 1)) hide)) (property "Value" "PWR_FLAG" (at {x} {y+3.81} 0) (effects (font (size 1 1)))) (pin "1" (uuid {ident(uid+"pin")})) (instances (project {q(d["board"])} (path "/{rootid}" (reference {q(ref)}) (unit 1)))))')
    text='\n'.join([f'(kicad_sch (version 20250114) (generator "grindcontroller_review") (uuid {rootid}) (paper "A0")',
        '(title_block (title "'+d['board']+' - prototype circuit review") (rev "A1") (comment 1 "Typed pins; explicit power flags; hardware qualification pending"))',
        '(lib_symbols '+'\n'.join(syms)+')',*wires,*instances,')'])
    dest.write_text(text,encoding='utf-8')
    local=[s.replace('GC_Review:','',1) for s in syms]
    (dest.parent/'GC_Review.kicad_sym').write_text('(kicad_symbol_lib (version 20241209) (generator "kicad_symbol_editor") '+'\n'.join(local)+')\n',encoding='utf-8')
    (dest.parent/'sym-lib-table').write_text('(sym_lib_table (version 7) (lib (name "GC_Review") (type "KiCad") (uri "${KIPRJMOD}/GC_Review.kicad_sym") (options "") (descr "Project circuit symbols")))\n',encoding='utf-8')

if __name__=='__main__':
    out=ROOT/'generated';out.mkdir(exist_ok=True)
    for board in ['gc-s3','gc-c3']:
        d=circuit(board);p=out/board;p.mkdir(exist_ok=True)
        (p/'circuit.json').write_text(json.dumps(d,indent=2)+'\n')
        schematic(d,p/(board+'.kicad_sch'))
