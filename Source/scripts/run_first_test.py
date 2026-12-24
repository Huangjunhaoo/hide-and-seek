from pathlib import Path
import subprocess,hashlib,json,time,sys
p=Path(__file__).resolve().parents[1];name=sys.argv[1];destination=p/('test-'+name+'-attempt-01');destination.mkdir(exist_ok=False)
binary=p/'build'/name
receipt={'command':[str(binary)],'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),'device_access':False}
t=time.time()
with (destination/'stdout.txt').open('w') as out,(destination/'stderr.txt').open('w') as err:r=subprocess.run([str(binary)],stdout=out,stderr=err)
receipt.update(exit_code=r.returncode,elapsed_seconds=time.time()-t)
(destination/'receipt.json').write_text(json.dumps(receipt,indent=2));print(json.dumps(receipt));print((destination/'stdout.txt').read_text()[-5000:]);print((destination/'stderr.txt').read_text()[-2000:])
sys.exit(r.returncode)
