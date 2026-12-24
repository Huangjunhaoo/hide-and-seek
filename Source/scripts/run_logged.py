from pathlib import Path
import subprocess,hashlib,json,time,sys,os
p=Path(__file__).resolve().parents[1];name=sys.argv[1];d=p/'runs'/name;d.mkdir(parents=True,exist_ok=False);cmd=sys.argv[2:]
receipt={'command':cmd,'executable_sha256':hashlib.sha256(Path(cmd[0]).read_bytes()).hexdigest(),'device_access':False,'started_unix':time.time(),'sanitizer_environment':{k:os.environ[k] for k in ['ASAN_OPTIONS','UBSAN_OPTIONS','TSAN_OPTIONS'] if k in os.environ}}
with (d/'stdout.txt').open('w') as out,(d/'stderr.txt').open('w') as err:r=subprocess.run(cmd,stdout=out,stderr=err)
receipt.update(exit_code=r.returncode,elapsed_seconds=time.time()-receipt['started_unix']);(d/'receipt.json').write_text(json.dumps(receipt,indent=2));print(json.dumps(receipt));print((d/'stdout.txt').read_text()[-9000:]);print((d/'stderr.txt').read_text()[-3000:]);sys.exit(r.returncode)
