"""Read-only GitHub Actions review helper; standard library, no printed tokens."""
import io,json,os,subprocess,sys,urllib.request,urllib.error,urllib.parse,zipfile
from pathlib import Path
REPO='rsduevang/GrindController'
class Redirect(urllib.request.HTTPRedirectHandler):
 def redirect_request(self,req,fp,code,msg,headers,newurl):
  new=super().redirect_request(req,fp,code,msg,headers,newurl)
  if new and urllib.parse.urlsplit(req.full_url).netloc!=urllib.parse.urlsplit(newurl).netloc:new.remove_header('Authorization')
  return new
class Reply:
 def __init__(self,data):self.content=data
 @property
 def text(self):return self.content.decode('utf-8',errors='replace')
 def json(self):return json.loads(self.content)
def main():
 r=subprocess.run(['git','credential','fill'],input='protocol=https\nhost=github.com\n\n',text=True,capture_output=True,env=dict(os.environ,GIT_TERMINAL_PROMPT='0',GCM_INTERACTIVE='never'))
 if r.returncode:raise SystemExit('Saved authentication unavailable')
 c=dict(x.split('=',1) for x in r.stdout.splitlines() if '=' in x)
 opener=urllib.request.build_opener(Redirect())
 def get(path):
  url=path if path.startswith('https://') else 'https://api.github.com/repos/'+REPO+path
  headers={'Accept':'application/vnd.github+json','User-Agent':'GrindController-PCB-review'}
  if urllib.parse.urlsplit(url).netloc=='api.github.com':headers['Authorization']='Bearer '+c['password']
  try:
   with opener.open(urllib.request.Request(url,headers=headers),timeout=30) as f:return Reply(f.read())
  except urllib.error.HTTPError as e:raise SystemExit('GitHub request failed: '+str(e.code)) from None
 mode=sys.argv[1]
 if mode=='latest':
  for v in get('/actions/runs?branch=feature%2Fbattery-dock&per_page=3').json()['workflow_runs']:print(v['id'],v['status'],v['conclusion'],v['head_sha'])
 elif mode=='logs':
  for j in get('/actions/runs/'+sys.argv[2]+'/jobs').json()['jobs']:
   print(j['id'],j['status'],j['conclusion'])
   if j['status']=='completed':
    t=get('/actions/jobs/'+str(j['id'])+'/logs').text;i=t.index('Traceback') if 'Traceback' in t else max(0,len(t)-3500);print(t[i:i+5000])
 elif mode=='download':
  a=next(x for x in get('/actions/runs/'+sys.argv[2]+'/artifacts').json()['artifacts'] if x['name']=='pcb-design-review')
  z=zipfile.ZipFile(io.BytesIO(get(a['archive_download_url']).content))
  dest=(Path(__file__).resolve().parents[1]/'generated').resolve();dest.mkdir(exist_ok=True)
  assert sum(v.file_size for v in z.infolist())<100_000_000
  for name in z.namelist():
   out=(dest/name).resolve();assert out.is_relative_to(dest)
   if name.endswith('/'):continue
   out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(z.read(name))
  print('Downloaded',len(z.namelist()),'design files')
 else:raise SystemExit('Use latest / logs RUN / download RUN')
if __name__=='__main__':main()
