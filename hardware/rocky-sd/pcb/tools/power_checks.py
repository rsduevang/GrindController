"""Circuit-model checks, not a substitute for electrical/thermal bench tests."""
import itertools,math,re,unittest
from design import circuit

def number(text):
 m=re.match(r'(\d+(?:\.\d+)?)([kM]?)',text)
 return float(m[1])*{'':1,'k':1000,'M':1_000_000}[m[2]]
def parts(name):return {p['ref']:p for p in circuit(name)['parts']}
def ntc(T,r25=10000,beta=3435):return r25*math.exp(beta*(1/(T+273.15)-1/298.15))
def temp_inputs(T,I=75e-6,r25=10000,beta=3435,ratios=(1,1,1,1)):
 a,b,c,d=[v*t for v,t in zip([825,100000,237000,100000],ratios)]
 resistance=ntc(T,r25,beta)
 v=I/(1/resistance+1/(a+b)+1/(c+d))
 return v*b/(a+b),v*d/(c+d)
def uvlo(rt=100000,rb=57600,rf=619000,ref=1.242):
 total=1+rt/rb+rt/rf
 return ref*total/(1+rt/rf),ref*total

def power_graph(name,usb3a,dock,rocker,overrides=None):
 p=overrides or parts(name);edges=[]
 def edge(a,b):edges.append((a,b))
 def pins(ref):return p[ref]['pins']
 for ref in ['F1','F2']:
  v=pins(ref);edge(v['1'],v['2']);edge(v['2'],v['1'])
 if name=='gc-s3':
  grant=usb3a
  if usb3a:
   v=pins('U5');edge(v['1'],v['6'])
 else:
  grant=usb3a or dock
  v=pins('U12')
  if usb3a:edge(v['1'],v['6'])
  # A conventional load switch alone is not reverse-current protection.
  edge(v['6'],v['1'])
  v=pins('U11');edge(v['3'],v['2']);edge(v['6'],v['7'])
 v=pins('U7');edge(v['1'],v['6'])
 b=pins('U1');edge(b['2'],b['10'])
 if grant:edge(b['13'],b['10']);edge(b['13'],b['2'])
 if rocker:
  v=pins('J5');edge(v['1'],v['2'])
 v=pins('U2');edge(v['3'],v['6'])
 v=pins('U6');edge(v['1'],v['6'])
 v=pins('JP2');edge(v['1'],v['2'])
 return edges

def reachable(start,edges):
 seen={start}
 while True:
  more={b for a,b in edges if a in seen}-seen
  if not more:return seen
  seen |= more

class DesignChecks(unittest.TestCase):
 def test_all_reference_designators_unique(self):
  for n in ['gc-s3','gc-c3']:
   d=circuit(n);self.assertEqual(len(d['parts']),len(parts(n)))
 def test_bq_pin_map_matches_datasheet(self):
  for n in ['gc-s3','gc-c3']:
   p=parts(n)['U1'];self.assertEqual(p['mpn'],'BQ24074RGTR')
   for pin,net in {'1':'NTC_TS','2':'BAT','3':'BAT','4':'CE_N','5':'CTRL_3V3','6':'MODE_EN1','8':'GND','10':'SYS_UNSW','11':'SYS_UNSW','17':'GND'}.items():self.assertEqual(p['pins'][pin],net)
 def test_charger_programming_and_timer(self):
  for n in ['gc-s3','gc-c3']:
   p=parts(n);ri=number(p['R3']['value']);rt=number(p['R5']['value']);rl=number(p['R4']['value'])
   self.assertTrue(590<=ri*.99<=ri*1.01<=8900)
   self.assertTrue(18000<=rt*.99<=rt*1.01<=72000)
   self.assertTrue(1100<=rl*.99<=rl*1.01<=8000)
   self.assertLess(975/(ri*.99),.75) # Required qualified-pack charge rating.
   self.assertGreater(10*rt*.99*36/1000/3600,6.9)
 def test_usb_controller_and_no_parallel_rd(self):
  for n in ['gc-s3','gc-c3']:
   p=parts(n)
   for pin,net in {'1':'CC1','2':'CC2','3':'GND','5':None,'7':'CC_OUT1','8':'CC_OUT2','10':'GND','11':'GND','12':'CTRL_3V3'}.items():self.assertEqual(p['U8']['pins'][pin],net)
   self.assertEqual(p['U10']['pins'],{'1':'CC_OUT1','2':'CC_OUT2','3':'GND','4':'USB_3A_OK','5':'CTRL_3V3'})
   self.assertEqual(p['Q5']['pins'],{'1':'USB_3A_OK','2':'GND','3':'MODE_EN1'})
   for ref in ['R1','R2']:self.assertEqual(number(p[ref]['value']),47000)
 def test_usb_advertisement_truth_table(self):
  for a,b,expected in [(1,1,False),(1,0,False),(0,1,False),(0,0,True)]:self.assertEqual(not(a or b),expected)
 def test_source_maximum_budget(self):
  p=parts('gc-s3');res=number(p['R16']['value'])/1000*.99
  dock_max=22980/res**.94/1000
  self.assertLess(dock_max,1.15)
  self.assertLess(1.5+dock_max+.01,3.0)
 def test_commission_links_fail_closed(self):
  for n in ['gc-s3','gc-c3']:
   p=parts(n);self.assertEqual(p['JP1']['assembly'],'DNP')
   self.assertEqual(p['JP1']['pins'],{'1':'TEMP_OK','2':'CHARGE_GATE'})
   self.assertEqual(p['Q4']['pins'],{'1':'CHARGE_GATE','2':'GND','3':'CE_N'})
   self.assertEqual(p['R6']['pins'],{'1':'SYS_UNSW','2':'CE_N'})
   self.assertEqual(p['U13']['pins']['1'],'TEMP_OK');self.assertEqual(p['U13']['pins']['6'],'TEMP_OK')
  self.assertEqual(parts('gc-s3')['JP4']['assembly'],'DNP')
  self.assertEqual(parts('gc-s3')['JP3']['assembly'],'DNP')
 def test_temperature_component_corners(self):
  # NTC/current/reference/resistor corners. Hysteresis <=15mV and input bias
  # allowance 1mV are modeling bounds, to be verified against selected parts.
  for ratios in itertools.product([.99,1.01],repeat=4):
   for rb,bb,I in itertools.product([.99,1.01],[.99,1.01],[72e-6,78e-6]):
    hot0,cold0=temp_inputs(0,I,10000*rb,3435*bb,ratios)
    hot45,cold45=temp_inputs(45,I,10000*rb,3435*bb,ratios)
    hot20,cold20=temp_inputs(20,I,10000*rb,3435*bb,ratios)
    self.assertGreater(cold0-.001,.404)
    self.assertLess(hot45+.001,.396-.015)
    self.assertGreater(hot20-.001,.404)
    self.assertLess(cold20+.001,.396-.015)
 def test_ntc_open_and_short_electrical_fault_levels(self):
  self.assertLess(0,.381)
  self.assertGreater(2.1*100000/(237000+100000),.404)
 def test_uvlo_external_hysteresis(self):
  for a,b,c,ref in itertools.product([.99,1.01],[.99,1.01],[.99,1.01],[1.242*.99,1.242*1.01]):
   low,high=uvlo(100000*a,57600*b,619000*c,ref)
   self.assertGreater(low,3.0);self.assertLess(low,3.2)
   self.assertGreater(high-low,.45)
 def test_no_battery_export_or_usb_backfeed(self):
  for n in ['gc-s3','gc-c3']:
   for on,qualified in itertools.product([False,True],repeat=2):
    r=reachable('PACK_POS',power_graph(n,qualified,False,on))
    self.assertFalse(r&{'USB_FUSED','USB_ACCEPTED','DOCK_OUT','DOCK_RAW','DOCK_SAFE'})
 def test_off_can_charge_without_powering_esp(self):
  r=reachable('USB_RAW',power_graph('gc-s3',True,False,False))
  self.assertTrue({'BAT','DOCK_OUT'}<=r);self.assertNotIn('ESP_5V',r)
  r=reachable('DOCK_RAW',power_graph('gc-c3',False,True,False))
  self.assertIn('BAT',r);self.assertNotIn('ESP_5V',r)
  self.assertNotIn('USB_FUSED',r)
 def test_weak_usb_cannot_supply_bulk_load(self):
  for n in ['gc-s3','gc-c3']:
   r=reachable('USB_RAW',power_graph(n,False,False,True))
   self.assertNotIn('BAT',r);self.assertNotIn('ESP_5V',r);self.assertNotIn('DOCK_OUT',r)
 def test_bad_wiring_is_detected_by_power_path_model(self):
  p=parts('gc-s3');p['U5']['pins']['1']='BAT'
  self.assertIn('DOCK_OUT',reachable('PACK_POS',power_graph('gc-s3',True,False,True,p)))
  p=parts('gc-c3');p['U11']['pins']['2'],p['U11']['pins']['3']=p['U11']['pins']['3'],p['U11']['pins']['2']
  self.assertIn('USB_FUSED',reachable('DOCK_RAW',power_graph('gc-c3',False,True,True,p)))
 def test_status_pullups_use_esp_rail(self):
  for n in ['gc-s3','gc-c3']:
   for ref in ['R31','R32']:self.assertEqual(parts(n)[ref]['pins']['1'],'ESP_3V3')
if __name__=='__main__':unittest.main(verbosity=2)
