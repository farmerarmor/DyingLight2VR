"""Run standalone checks, optionally mapping the user's game files as test data."""
from pathlib import Path
import argparse,subprocess,tempfile
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True);p.add_argument('--game-bin',type=Path);a=p.parse_args();build=a.build.resolve()
jobs={n:[] for n in ['Tracking','Horizon','Ui','Temporal','Marker','MapPanel','Crosshair','Controller','MenuContext','WeaponGrip','ModSettings','ModPanel','WeaponCalibration','Copy']}
if a.game_bin:
 game=a.game_bin.resolve();g=str(game/'gamedll_ph_x64_rwdi.dll');e=str(game/'engine_x64_rwdi.dll')
 for n in ['Rifle','MotionProbe']:jobs[n]=[g,e]
 for n in ['RifleRender','ControllerGamepad','ArmsIk']:jobs[n]=[e]
 for n in ['FirstPersonProjection','MeleeSource','ContactMelee','Accessory']:jobs[n]=[g]
with tempfile.TemporaryDirectory(prefix='dl2vr-checks-') as tmp:
 Path(tmp,'work').mkdir()
 for n,args in jobs.items():
  result=subprocess.run([str(build/f'Dx12{n}Checks.exe'),*args],cwd=tmp,capture_output=True,text=True,timeout=60)
  print(n,'PASS' if result.returncode==0 else 'FAIL')
  if result.returncode:print(result.stdout+result.stderr);raise SystemExit(result.returncode)
 if a.game_bin:
  result=subprocess.run([str(build/'Dx12AccessoryChecks.exe'),g,'--startup'],cwd=tmp,capture_output=True,text=True,timeout=60)
  if result.returncode:print(result.stdout+result.stderr);raise SystemExit(result.returncode)
  print('Combined native startup PASS')
print(f'PASS {len(jobs)+(1 if a.game_bin else 0)} standalone checks')
