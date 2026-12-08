"""Create an allowlisted Windows release with file and archive checksums."""
from pathlib import Path
import argparse,hashlib,json,zipfile
ROOT=Path(__file__).resolve().parents[1];VERSION='0.3.0'
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--mod',type=Path,required=True);p.add_argument('--helper',type=Path,required=True);p.add_argument('--output',type=Path,default=ROOT/'releases');a=p.parse_args()
sha=lambda b:hashlib.sha256(b).hexdigest()
names=['README.md','CONTROLS.md','RELEASE_NOTES.md','LICENSE','THIRD_PARTY_NOTICES.md','baseline.json','DyingLight2VR.ini','Install-VR.cmd','Install-VR.ps1','Configure-VR.ps1','Launch-VR.cmd','Launch-VR.ps1','Uninstall-VR.cmd','Uninstall-VR.ps1']
payload={n:(ROOT/n).read_bytes() for n in names}
payload.update({'bin/winmm.dll':a.mod.read_bytes(),'bin/XrRuntimeChecks.exe':a.helper.read_bytes(),'licenses/MinHook.txt':(ROOT/'vendor/minhook/LICENSE.txt').read_bytes(),'licenses/OpenXR.txt':(ROOT/'vendor/openxr/LICENSE.txt').read_bytes()})
for n in ['bin/winmm.dll','bin/XrRuntimeChecks.exe']:
 if payload[n][:2]!=b'MZ':raise SystemExit(f'Expected a compiled Windows binary: {n}')
manifest={'version':VERSION,'steamBuild':'26889205','graphicsApi':'DirectX 12','files':{n:sha(b) for n,b in sorted(payload.items())}}
payload['release-manifest.json']=(json.dumps(manifest,indent=2)+'\n').encode()
payload['SHA256SUMS.txt']=''.join(f'{sha(b)}  {n}\n' for n,b in sorted(payload.items())).encode()
a.output.mkdir(parents=True,exist_ok=True);target=a.output/f'DyingLight2VR-{VERSION}-DX12.zip'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for n,b in sorted(payload.items()):z.writestr(n,b)
target.with_suffix('.zip.sha256').write_text(f'{sha(target.read_bytes())}  {target.name}\n',encoding='utf-8')
print('Created',target,'entries',len(payload),'SHA256',sha(target.read_bytes()))
