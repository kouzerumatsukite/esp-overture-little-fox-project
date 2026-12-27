# Lists the rig and project files that lie here, for the Open window. Run it after adding files; the studio also asks GitHub, which needs no list.
import json,os
here=os.path.dirname(os.path.abspath(__file__)); l=[f'{d}/{f}' for d in('projects','rigs') for f in sorted(os.listdir(f'{here}/{d}')) if f.endswith('.json')]
open(here+'/files.json','w').write(json.dumps(l,indent=1)+'\n'); print(len(l),'files')
