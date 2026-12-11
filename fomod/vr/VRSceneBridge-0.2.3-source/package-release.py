from pathlib import Path
import shutil,zipfile,hashlib
r=Path(__file__).resolve().parent
version='0.2.3'
for name in ['README.md','사용안내.md','INI설정안내.md','PROVENANCE.md']:
 shutil.copy2(r/name,r/'package'/name)
shutil.copy2(r/'dist/VRSceneBridge.dll',r/'package/SKSE/Plugins/VRSceneBridge.dll')
for mode,restricted in [('experimental',False),('restricted',True)]:
 path=r/'dist'/f'VRSceneBridge-v{version}-{mode}.zip'
 with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED) as z:
  for p in sorted((r/'package').rglob('*')):
   if not p.is_file():continue
   data=p.read_bytes()
   if p.name=='VRSceneBridge.ini' and restricted:data=data.replace(b'RestrictMarkerToXMarker=0',b'RestrictMarkerToXMarker=1')
   z.writestr(str(p.relative_to(r/'package')),data)
names=set((r/'source-vendor-files.txt').read_text().splitlines())
for folder in ['src','tests','package/licenses']:
 names.update(str(p.relative_to(r)) for p in (r/folder).rglob('*') if p.is_file() and p.suffix in {'.h','.cpp','.txt','.md'})
names.update(str(p.relative_to(r)) for p in (r/'reference').rglob('*') if p.is_file())
names.add('RELOCATED-DEPENDENCIES.json')
names.update(['analysis/pose-0423-port.txt','analysis/pose-0425-port.txt','CMakeLists.txt','build.cmd','install-deps.cmd','package-release.py','source-vendor-files.txt','README.md','사용안내.md','INI설정안내.md','PROVENANCE.md','package/SKSE/Plugins/VRSceneBridge.ini','logs/tests.log'])
with zipfile.ZipFile(r/'dist'/f'VRSceneBridge-v{version}-source.zip','w',zipfile.ZIP_DEFLATED) as z:
 for name in sorted(names):z.write(r/name,name)
a=zipfile.ZipFile(r/'dist'/f'VRSceneBridge-v{version}-experimental.zip')
b=zipfile.ZipFile(r/'dist'/f'VRSceneBridge-v{version}-restricted.zip')
assert set(a.namelist())==set(b.namelist())
diff=[n for n in a.namelist() if a.read(n)!=b.read(n)]
assert diff==['SKSE/Plugins/VRSceneBridge.ini'],diff
for mode in ['experimental','restricted','source']:
 p=r/'dist'/f'VRSceneBridge-v{version}-{mode}.zip'
 with zipfile.ZipFile(p) as z:assert z.testzip() is None
 print(p.name,p.stat().st_size,hashlib.sha256(p.read_bytes()).hexdigest())
print('DLL SHA256',hashlib.sha256(a.read('SKSE/Plugins/VRSceneBridge.dll')).hexdigest())
print('Distribution difference:',diff)
