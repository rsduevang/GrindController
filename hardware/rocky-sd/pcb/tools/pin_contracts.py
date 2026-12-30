"""Electrical interface contracts and explicit power-source assertions."""
def apply(d):
 maps={
 'U1':{1:'input',2:'power_in',3:'passive',4:'input',5:'input',6:'input',7:'open_collector',8:'power_in',9:'open_collector',10:'power_out',11:'passive',12:'input',13:'power_in',14:'passive',15:'passive',16:'passive',17:'passive'},
 'U2':{1:'input',2:'input',3:'power_in',4:'power_in',5:'output',6:'power_out'},
 'U3':{1:'output',2:'power_in',3:'input',4:'input',5:'power_out',6:'power_in'},
 'U4':{1:'power_in',2:'output',3:'power_in',4:'input',5:'power_in',6:'power_out',7:'input',8:'input',9:'input',10:'input',11:'input',12:'output',13:'output',14:'input',15:'input',16:'power_in'},
 'U5':{1:'power_in',2:'power_in',3:'input',4:'open_collector',5:'passive',6:'power_out'},
 'U6':{1:'power_in',2:'power_in',3:'input',4:'no_connect',5:'open_collector',6:'power_out'},
 'U7':{1:'power_in',2:'power_in',3:'input',4:'no_connect',5:'open_collector',6:'power_out'},
 'U8':{1:'bidirectional',2:'bidirectional',3:'input',4:'input',5:'input',6:'open_collector',7:'open_collector',8:'open_collector',9:'open_collector',10:'power_in',11:'input',12:'power_in'},
 'U9':{1:'power_in',2:'power_in',3:'input',4:'no_connect',5:'power_out'},
 'U10':{1:'input',2:'input',3:'power_in',4:'output',5:'power_in'},
 'U11':{1:'power_in',2:'power_out',3:'power_in',4:'input',5:'passive',6:'power_in',7:'passive',8:'open_collector'},
 'U12':{1:'power_in',2:'power_in',3:'input',4:'passive',5:'passive',6:'power_out'},
 'U13':{1:'open_collector',2:'power_in',3:'input',4:'input',5:'power_in',6:'open_collector'},
 }
 for p in d['parts']:
  types={str(n):t for n,t in maps.get(p['ref'],{}).items()}
  if p['ref']=='J1':types['A4']='power_out'
  if p['ref']=='J3':types['1']='power_out'
  if p['ref']=='J2' and d['board']=='gc-c3':types['1']='power_out'
  if p['ref'].startswith('JESP'):
   already=set()
   for pin,net in p['pins'].items():
    if net is None:continue
    typ='passive'
    if net=='ESP_3V3' and net not in already:typ='power_out'
    elif net=='ESP_5V':typ='power_in'
    elif net=='HX_SCK' or net in ['OLED_SCL','GRIND_GPIO']:typ='output'
    elif net=='OLED_SDA':typ='bidirectional'
    elif net in ['HX_DT','PGOOD_N','CHG_ACTIVE_N','ENC_A','ENC_B','ENC_PUSH','BTN_BACK','BTN_CONFIRM']:typ='input'
    types[pin]=typ;already.add(net)
  if p['ref']=='J7':
   types.update({'3':'bidirectional','4':'input',**{str(n):'open_collector' for n in range(5,10)}})
  p['pin_types']=types
 d['power_flags']=['GND','USB_FUSED','BAT','SYS_SW','AVDD','CTRL_VIN','ESP_5V']
 return d
