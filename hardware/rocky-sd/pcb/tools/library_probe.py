from pathlib import Path
import json,re
out=Path(__file__).resolve().parents[1]/'generated'
out.mkdir(exist_ok=True)
names=['LM66200','LM66100','TUSB320','TPS22918','TLV3012','AP2112','SN74LVC1G02','TP4056','BQ24074','TLV6700']
matches={}
for f in Path('/usr/share/kicad/symbols').glob('*.kicad_sym'):
 text=f.read_text()
 for name in names:
  for m in re.finditer(r'\(symbol "('+name+r'[^"\n]*)"',text):
   snippet=text[m.start():m.start()+15000]
   matches[m.group(1)]={'library':f.name,'snippet':snippet}
fps={}
for lib in ['Package_TO_SOT_SMD','Package_DFN_QFN','Jumper']:
 fps[lib]=[x.stem for x in Path('/usr/share/kicad/footprints',lib+'.pretty').glob('*.kicad_mod') if any(t in x.stem for t in ['5X3','SOT-','QFN-12','SolderJumper-2'])]
(out/'library-reference.json').write_text(json.dumps({'symbols':matches,'footprints':fps},indent=2))
print('Component library lookup:',list(matches))
