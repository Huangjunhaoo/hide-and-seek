from pathlib import Path
import json,subprocess,time,hashlib,shutil,sys
p=Path(__file__).resolve().parents[1];root=p.parents[1];label=sys.argv[1];directory=sys.argv[2] if len(sys.argv)>2 else 'build';san=directory!='build';e=p/label;e.mkdir(exist_ok=False);s=e/'sources';s.mkdir()
for q in [p/'CMakeLists.txt',*sorted((p/'plugin').glob('*')),*sorted((p/'tests').glob('*'))]:
 if q.is_file():d=s/q.relative_to(p);d.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(q,d)
(e/'source_hashes.json').write_text(json.dumps({str(q.relative_to(s)):hashlib.sha256(q.read_bytes()).hexdigest() for q in sorted(s.rglob('*')) if q.is_file()},indent=2))
cmake=root/'work/lostfound-software/deps/cmake/cmake/data/bin/cmake';juce=root/'work/plugin-fleet-audit/JUCE-au-memory-fix'
configure=[str(cmake),'-S',str(p),'-B',str(p/directory),'-DCMAKE_BUILD_TYPE=Release','-DJUCE_DIR='+str(juce),'-DLF_SANITIZE='+('ON' if san else 'OFF')]
build=[str(cmake),'--build',str(p/directory),'--parallel','3']
if san:build+=['--target','controls_tests','plugin_transport_tests','processor_tests','engine_replay']
for name,cmd in [('configure',configure),('build',build)]:
 t=time.time()
 with (e/(name+'.stdout.txt')).open('w') as out,(e/(name+'.stderr.txt')).open('w') as err:r=subprocess.run(cmd,stdout=out,stderr=err)
 (e/(name+'.json')).write_text(json.dumps({'command':cmd,'exit_code':r.returncode,'elapsed_seconds':time.time()-t},indent=2));print(name,r.returncode,flush=True)
 if r.returncode:print((e/(name+'.stderr.txt')).read_text()[-9000:],flush=True);sys.exit(r.returncode)
