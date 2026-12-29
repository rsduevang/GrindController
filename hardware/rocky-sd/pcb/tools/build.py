"""KiCad carrier generator. Runs on the cloud runner, not the owner's PC."""
from pathlib import Path
import json
import pcbnew

OUT=Path(__file__).resolve().parents[1]/'generated'
OUT.mkdir(exist_ok=True)
probe={'version':pcbnew.GetBuildVersion()}
for name in ['ExportSpecctraDSN','ImportSpecctraSES','FootprintLoad','PCB_ZONE','ZONE','PCB_TRACK','VECTOR2I']:
    value=getattr(pcbnew,name,None)
    probe[name]=str(getattr(value,'__doc__',''))[:1600] if value else None
(OUT/'toolchain.json').write_text(json.dumps(probe,indent=2))
print(json.dumps(probe,indent=2))
