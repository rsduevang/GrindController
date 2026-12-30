"""BQ24074 revision approved by owner. Native draft; hardware qualification pending."""
from copy import deepcopy
R='Resistor_SMD:R_0603_1608Metric'
C='Capacitor_SMD:C_0805_2012Metric'
C6='Capacitor_SMD:C_0603_1608Metric'
SOT='Package_TO_SOT_SMD:SOT-23'
SOT5='Package_TO_SOT_SMD:SOT-23-5'
SOT6='Package_TO_SOT_SMD:SOT-23-6'
JUMP='Jumper:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm'

def revise(d):
 coffee=d['board']=='gc-s3'
 remove={'U1','U3','Q1','D1','D2','D3','D4','R1','R2','R3','R4','R5','R6','R7','R18','JP1','U5','R16','R17','JP4'}
 parts=[deepcopy(p) for p in d['parts'] if p['ref'] not in remove]
 by={p['ref']:p for p in parts}
 def add(ref,value,fp,pins,xy,mpn='',names=None,notes='',assembly='SMT',lcsc=''):
  parts.append(dict(ref=ref,value=value,footprint=fp,pins={str(n):v for n,v in pins.items()},xy=xy,mpn=mpn,names=names or {},notes=notes,group='power',assembly=assembly,lcsc=lcsc))
 def r(ref,value,a,b,xy):add(ref,value,R,{1:a,2:b},xy)
 def c(ref,value,a,b,xy,small=True):add(ref,value,C6 if small else C,{1:a,2:b},xy)
 def mos(ref,gate,drain,xy):add(ref,'AO3400A',SOT,{1:gate,2:'GND',3:drain},xy,'AO3400A',{'1':'G','2':'S','3':'D'})
 def ideal(ref,source,sink,xy):
  add(ref,'LM66100DCKR','Package_TO_SOT_SMD:SOT-363_SC-70-6',{1:source,2:'GND',3:sink,4:None,5:None,6:sink},xy,'LM66100DCKR',{'1':'VIN','2':'GND','3':'CE','4':'NC','5':'ST','6':'VOUT'},'CE tied to VOUT for reverse blocking.',lcsc='C2869734')
 by['J3']['pins']['1']='PACK_POS'
 add('F2','1.5A battery fuse - select exact 1206 part','Fuse:Fuse_1206_3216Metric',{1:'PACK_POS',2:'BAT'},[8,40],notes='Protected pouch still required; fuse does not protect a short before the connector.')
 by['J1']['xy']=[93 if coffee else 67,42];by['J1']['rotation']=90
 by['JP2'].update(value='RUN LINK 0 ohm',footprint=R,mpn='RC0603JR-070RL',assembly='SMT',notes='For onboard USB service, remove the ESP from its sockets. This link is not a user control.')
 by['JP2']['xy']=[35,3]
 by['J1']['notes']='5 V USB-C power input. Bulk input is suspended unless source advertises 3 A. No USB data here.'
 by['F1'].update(value='3A fuse - select exact 1206 part',mpn='VERIFY_3A_FUSE_CURVE',xy=[27,7])
 by['C3']['xy']=[32,27]
 by['C1']['pins']={'1':'CHARGER_IN','2':'GND'}
 by['J4']['pins']={'1':'NTC_TS','2':'GND'};by['J4']['value']='CELL NTC 10k B3435 1%'
 by['J4']['notes']='Cell-mounted 103AT-2-class 10k B3435 probe; exact part, bond and open/short tests required.'
 for ref,xy in {'C4':[39,25],'C5':[43,25],'R8':[39,21.5],'R9':[43,21.5],'L1':[33,18],'C6':[48,15]}.items():by[ref]['xy']=xy
 if not coffee:
  by['R8']['xy']=[40,24];by['R9']['xy']=[44,24];by['L1']['xy']=[33,18];by['C4']['xy']=[39,27];by['C5']['xy']=[43,27]
  by['J2']['xy']=[2,25];by['C7']['xy']=[59,36]
 by['TP2']['pins']={'1':'CHARGER_IN'};by['TP2']['value']='CHARGER_IN'
 by['TP4']['pins']={'1':'CHG_ACTIVE_N'};by['TP5']['pins']={'1':'PGOOD_N'};by['TP5']['value']='PGOOD_N'
 # Precision charger, input-current mode and power path.
 add('U1','BQ24074RGTR','Package_DFN_QFN:VQFN-16-1EP_3x3mm_P0.5mm_EP1.7x1.7mm',
  {1:'NTC_TS',2:'BAT',3:'BAT',4:'CE_N',5:'CTRL_3V3',6:'MODE_EN1',7:'PGOOD_N',8:'GND',9:'CHG_ACTIVE_N',10:'SYS_UNSW',11:'SYS_UNSW',12:'IN_ILIM',13:'CHARGER_IN',14:'CHG_TIMER',15:None,16:'CHG_ISET',17:'GND'},[13,23],'BQ24074RGTR',
  {'1':'TS','2':'BAT','3':'BAT','4':'CE_N','5':'EN2','6':'EN1','7':'PGOOD_N','8':'VSS','9':'CHG_N','10':'OUT','11':'OUT','12':'ILIM','13':'IN','14':'TMR','15':'ITERM','16':'ISET','17':'EP'},'Owner-approved replacement for TP4056. ITERM left open = default 10%.',lcsc='C54313')
 r('R3','1.78k 1%','CHG_ISET','GND',[8,29])
 r('R4','1.50k 1%' if coffee else '2.21k 1%','IN_ILIM','GND',[14,29])
 r('R5','70.6k 1%','CHG_TIMER','GND',[20,29])
 r('R6','100k','SYS_UNSW','CE_N',[24,27])
 r('R7','47k','CTRL_3V3','MODE_EN1',[27,20])
 # USB source detector is a sink, GPIO mode. OUT1/OUT2 low-low means 3 A.
 add('U8','TUSB320LAIRWBR','Package_DFN_QFN:Texas_X2QFN-12_1.6x1.6mm_P0.4mm',
  {1:'CC1',2:'CC2',3:'GND',4:'VBUS_DETECT',5:None,6:None,7:'CC_OUT1',8:'CC_OUT2',9:None,10:'GND',11:'GND',12:'CTRL_3V3'},[8,12],'TUSB320LAIRWBR',
  {'1':'CC1','2':'CC2','3':'PORT_UFP','4':'VBUS_DET','5':'ADDR_GPIO','6':'OUT3','7':'OUT1','8':'OUT2','9':'ID','10':'GND','11':'EN_N','12':'VDD'},'Internal Rd; no parallel external 5.1k pulldowns. ADDR floating selects GPIO.',lcsc='C132554')
 r('R1','47k','CTRL_3V3','CC_OUT1',[4,12]);r('R2','47k','CTRL_3V3','CC_OUT2',[12,12])
 r('R18','887k 1%','USB_FUSED','VBUS_DETECT',[8,16])
 add('U9','AP2112K-3.3TRG1',SOT5,{1:'CTRL_VIN',2:'GND',3:'CTRL_VIN',4:None,5:'CTRL_3V3'},[19,12],'AP2112K-3.3TRG1',{'1':'VIN','2':'GND','3':'EN','4':'NC','5':'VOUT'})
 add('U10','SN74LVC1G02DBVR',SOT5,{1:'CC_OUT1',2:'CC_OUT2',3:'GND',4:'USB_3A_OK',5:'CTRL_3V3'},[24,15],'SN74LVC1G02DBVR',{'1':'A','2':'B','3':'GND','4':'Y','5':'VCC'})
 r('R19','100k','USB_3A_OK','GND',[29,12])
 mos('Q5','USB_3A_OK','MODE_EN1',[27,24])
 c('C11','1u 10V','CTRL_3V3','GND',[16,15]);c('C12','1u 10V','CTRL_VIN','GND',[19,8])
 c('C13','100n 16V','CTRL_3V3','GND',[5,16]);c('C14','100n 16V','CTRL_3V3','GND',[24,11])
 # Control-only diodes do not carry charging or system current.
 add('D5','BAT54WS-7-F','Diode_SMD:D_SOD-323',{1:'CTRL_VIN',2:'USB_FUSED'},[17,17],'BAT54WS-7-F')
 if coffee:
  # BQ suspend mode itself disconnects the unqualified USB source.
  for p in parts:
   p['pins']={pin:('USB_FUSED' if net=='CHARGER_IN' else net) for pin,net in p['pins'].items()}
  # Keep a canonical charger-input test label alias in metadata, not a shorted net.
  by['TP2']['value']='USB_FUSED / charger input'
  add('U5','TPS2553DBVR',SOT6,{1:'USB_FUSED',2:'GND',3:'DOCK_ENABLE',4:None,5:'DOCK_ILIM',6:'DOCK_LIMITED'},[23,5],'TPS2553DBVR',{'1':'IN','2':'GND','3':'EN','4':'FAULT_N','5':'ILIM','6':'OUT'})
  r('R16','24.9k 1%','DOCK_ILIM','GND',[29,5]);r('R17','100k','DOCK_ENABLE','GND',[33,9])
  add('JP4','DOCK COMMISSION LINK',JUMP,{1:'USB_3A_OK',2:'DOCK_ENABLE'},[33,4],assembly='DNP')
  ideal('U7','DOCK_LIMITED','DOCK_OUT',[4,19])
 else:
  ideal('U7','DOCK_RAW','DOCK_SAFE',[4,19])
  add('D6','BAT54WS-7-F','Diode_SMD:D_SOD-323',{1:'CTRL_VIN',2:'DOCK_SAFE'},[21,18],'BAT54WS-7-F')
  add('U11','LM66200DRLR','GC:LM66200_DRL0008A',{1:'GND',2:'CHARGER_IN',3:'USB_ACCEPTED',4:'GND',5:'GND',6:'DOCK_SAFE',7:'CHARGER_IN',8:None},[28,16],'LM66200DRLR',{'1':'GND','2':'VOUT','3':'VIN1','4':'ON_N','5':'GND','6':'VIN2','7':'VOUT','8':'ST'})
  add('U12','TPS22918DBVR',SOT6,{1:'USB_FUSED',2:'GND',3:'USB_3A_OK',4:'USB_SLEW',5:None,6:'USB_ACCEPTED'},[28,8],'TPS22918DBVR',{'1':'VIN','2':'GND','3':'ON','4':'CT','5':'QOD','6':'VOUT'})
  c('C15','4.7n','USB_SLEW','GND',[23,8])
  mos('Q6','DOCK_PRESENT','MODE_EN1',[24,24]);r('R20','100k','DOCK_SAFE','DOCK_PRESENT',[22,20]);r('R21','150k','DOCK_PRESENT','GND',[23,27])
 # Shared precise pack temperature window. Native TS monitoring also remains.
 add('U13','TLV6700DDCR','Package_TO_SOT_SMD:TSOT-23-6',{1:'TEMP_OK',2:'GND',3:'TEMP_HOT',4:'TEMP_COLD',5:'CTRL_3V3',6:'TEMP_OK'},[5,25],'TLV6700DDCR',{'1':'OUTA','2':'GND','3':'INA_P','4':'INB_N','5':'VDD','6':'OUTB'},'External conservative 5..40 C model; verify TS bias while CE disabled and fault recovery on hardware.',lcsc='C2868382')
 r('R25','825 1%','NTC_TS','TEMP_HOT',[4,30]);r('R26','100k 1%','TEMP_HOT','GND',[4,34])
 r('R27','237k 1%','NTC_TS','TEMP_COLD',[10,34]);r('R28','100k 1%','TEMP_COLD','GND',[16,34])
 r('R29','47k','CTRL_3V3','TEMP_OK',[22,33])
 add('JP1','CHARGE COMMISSION LINK',JUMP,{1:'TEMP_OK',2:'CHARGE_GATE'},[25,36],assembly='DNP',notes='Open until selected pack and NTC guard are qualified.')
 mos('Q4','CHARGE_GATE','CE_N',[25,30]);r('R30','100k','CHARGE_GATE','GND',[29,34])
 c('C20','100n 16V','CTRL_3V3','GND',[4,21]);c('C21','10n','NTC_TS','GND',[17,31])
 c('C22','1n','TEMP_HOT','GND',[7,33]);c('C23','1n','TEMP_COLD','GND',[13,33])
 # Switched converter supply and hysteretic low-cell inhibit.
 xy=[47,19] if coffee else [50,12]
 add('U3','TLV3012BDBVR',SOT6,{1:'BOOST_ENABLE',2:'GND',3:'UV_SENSE',4:'UV_REF',5:'UV_REF',6:'SYS_SW'},xy,'TLV3012BDBVR',{'1':'OUT','2':'VSS','3':'IN_P','4':'IN_N','5':'REF','6':'VDD'})
 r('R22','100k 1%','SYS_SW','UV_SENSE',[51,18] if coffee else [52,9])
 r('R23','57.6k 1%','UV_SENSE','GND',[51,22] if coffee else [52,15])
 r('R24','619k 1%','BOOST_ENABLE','UV_SENSE',[47,26] if coffee else [56,12])
 c('C18','100n 16V','UV_SENSE','GND',[52,26] if coffee else [56,16]);c('C19','10n','UV_REF','GND',[48,22] if coffee else [48,15])
 ideal('U6','BOOST_5V','CARRIER_5V',[49,10] if coffee else [47,28])
 c('C16','10u 10V X7R','SYS_UNSW','GND',[32,37],False)
 c('C17','10u 10V X7R','CARRIER_5V','GND',[34,6],False)
 # Open-drain status lines cannot feed 5 V into an unpowered ESP.
 r('R31','47k','ESP_3V3','PGOOD_N',[58,34.5] if coffee else [35,35]);r('R32','47k','ESP_3V3','CHG_ACTIVE_N',[58,38] if coffee else [35,39])
 if coffee:
  by['JESP1']['pins']['9']='PGOOD_N';by['JESP1']['pins']['10']='CHG_ACTIVE_N'
  by['Q3'].update(value='AO3400A',mpn='AO3400A')
 else:
  by['JESP2']['pins']['2']='PGOOD_N';by['JESP2']['pins']['3']='CHG_ACTIVE_N'
 d.update(parts=parts,revision='A1 BQ24074 REVIEW',socket_options_mm=[22.86,25.4] if coffee else [15.24],
  pin_count_owner_confirmed=True,manufacturing_release=False)
 d['release_blockers']=['Actual ESP pin labels and low-profile socket/mating-pin stack','Qualified protected pouch pack: >=2A discharge and >=0.75A charge rating','Temperature guard bias/fault recovery and full-charge timer qualification','USB source/dock hot-plug, reverse polarity, current and voltage tests','Placement, routing, ERC/DRC and antenna/enclosure fit','Exact remaining parts and JLC/LCSC matches']
 from pin_contracts import apply
 return apply(d)
