from pathlib import Path
import concurrent.futures,hashlib,json,subprocess,tempfile,time,shutil,sys
H=Path(__file__).resolve().parent;ROOT=H.parents[1];R=ROOT/'LostFound_ReverseEngineering';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();groups=[(R/'09_Validation/PureEngineIntegration/round17_cross_controls/frozen_work','regression_saved33',False),(R/'09_Validation/PureEngineIntegration/round17_cross_controls/frozen_work','replay_saved6',True),(R/'09_Validation/PureEngineIntegration/round19_spread_gate/frozen_work','replay_saved12',True)];cases=[];sources=[]
for f,sub,rebase in groups:
 manifest=f/sub/'case_manifest.json';m=json.loads(manifest.read_text());sources.append(manifest)
 for c in m['rows']:
  scope=f/'arm_runs'/Path(c['scope']).name if rebase else ROOT/c['scope'];report=scope/'dynamic_history_original_result.json'if rebase else ROOT/c['report'];assert sha(report)==c['report_sha256'];cases.append(dict(c,scope=scope,report=report))
assert len(cases)==51
san='--sanitized'in sys.argv;profile='asan_ubsan'if san else'ordinary';(H/'engine_validation_runs').mkdir(exist_ok=True);RUN=Path(tempfile.mkdtemp(prefix=str(time.time_ns())+'_'+profile+'_',dir=H/'engine_validation_runs'));exe=H/('build_asan'if san else'build')/'engine_replay'
for i,p in enumerate([Path(__file__),H/'host/ResearchEngine.cpp',H/'host/ResearchEngine.hpp',H/'tests/engine_replay.cpp',H/'tests/rack_map.hpp',exe,H/'source_provenance.json',*sources]):
 q=RUN/'executed_sources'/(str(i)+'_'+p.name);q.parent.mkdir(exist_ok=True);shutil.copyfile(p,q)
def one(c):
 out=RUN/c['name'];cmd=[str(exe),str(c['scope']),str(out)];r=subprocess.run(cmd,capture_output=True,text=True,timeout=180)
 try:d=json.loads(r.stdout)
 except ValueError:d=None
 old=json.loads(c['report'].read_text());checks={}
 if r.returncode==0 and d:
  checks={'blocks':d['blocks']==c['blocks'],'all7_original_endpoint_digests':d['digests']==old['digests'],'Frame172':sha(out/'Frame172.bin')==sha(c['scope']/'candidate_Frame172.bin'),'PCM64':sha(out/'PCM64.bin')==sha(c['scope']/'original_PCM64.bin'),'typed_reference_terminal':sha(out/'final_engine1276496.bin')==sha(c['scope']/'final_reference_math_engine1276496.bin')}
 passed=len(checks)==5 and all(checks.values());print(json.dumps({'case':c['name'],'passed':passed}),flush=True);return {'case':c['name'],'passed':passed,'checks':checks,'exit_code':r.returncode,'stderr':r.stderr,'result':d,'source_report':str(c['report'].relative_to(ROOT)),'source_report_sha256':sha(c['report']),'frames':c['blocks']*32,'output':str(out.relative_to(ROOT))}
with concurrent.futures.ThreadPoolExecutor(max_workers=2)as pool:rows=list(pool.map(one,cases))
d={'date':'2026-12-04','passed':all(x['passed']for x in rows),'kind':'new_plugin_archive_native_stream_wrapper_saved51_regression_not_actual_format_or_resampled_or_physical_acceptance','native_profile':profile,'cases':51,'saved_frame_observations':sum(x['frames']for x in rows),'new_original_calls':0,'device_access':False,'DSP_modified':False,'rows':rows,'sources':[{'path':str(p.relative_to(ROOT)),'sha256':sha(p)}for p in RUN.glob('executed_sources/*')]};p=RUN/'engine_validation_result.json';p.write_text(json.dumps(d,indent=2)+'\n');(H/('last_engine_validation_'+profile+'.txt')).write_text(str(p.relative_to(ROOT))+'\n');print(json.dumps({'passed':d['passed'],'report':str(p.relative_to(ROOT))}));raise SystemExit(0 if d['passed']else 1)
