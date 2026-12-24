"""Seal completed local macOS bundles after all resources/manifests exist.

Usage: python3 seal_local_bundles.py path.app path.component path.vst3
This uses a local ad hoc signature; it does not install or notarize anything.
"""
from pathlib import Path
import hashlib,json,subprocess,sys,time

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

rows=[]
for value in sys.argv[1:]:
    path=Path(value).absolute()
    assert path.is_dir() and path.suffix in ['.app','.component','.vst3'],path
    before=subprocess.run(['/usr/bin/codesign','--verify','--deep','--strict',str(path)],capture_output=True,text=True)
    command=['/usr/bin/codesign','--force','--sign','-','--timestamp=none',str(path)]
    start=time.monotonic();signed=subprocess.run(command,capture_output=True,text=True)
    after=subprocess.run(['/usr/bin/codesign','--verify','--deep','--strict',str(path)],capture_output=True,text=True)
    row=dict(bundle=str(path),before_verify_exit=before.returncode,before_verify_stderr=before.stderr,
             command=command,sign_exit=signed.returncode,sign_stderr=signed.stderr,
             after_verify_exit=after.returncode,after_verify_stderr=after.stderr,elapsed_seconds=time.monotonic()-start,
             members=[dict(path=str(p.relative_to(path)),sha256=digest(p))for p in sorted(path.rglob('*'))if p.is_file()])
    rows.append(row)
    if signed.returncode or after.returncode:
        print(json.dumps(dict(passed=False,rows=rows),ensure_ascii=False,indent=2));raise SystemExit(1)
assert rows
print(json.dumps(dict(passed=True,local_ad_hoc_only=True,installed_or_notarized=False,rows=rows),ensure_ascii=False,indent=2))
