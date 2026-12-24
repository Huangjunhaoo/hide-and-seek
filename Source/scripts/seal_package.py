from pathlib import Path
import json,hashlib,shutil,subprocess,os
P=Path(__file__).resolve().parents[1];ROOT=P.parents[1];O=ROOT/'outputs/LostFound_Research_v15_AU_VST3_0.1.2_20261204';Q=P/'qualification';sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();read=lambda p:json.loads(p.read_text())
def save(p,x):p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(x,ensure_ascii=False,indent=2)+'\n')
rows=[]
for kind,run in [('AU','copied-au-v1'),('VST3','copied-vst3-v1')]:
 receipt=read(P/'runs'/run/'receipt.json');report=read(O/'Validation/copied_factory_tests'/kind/'report.json');assert receipt['exit_code']==0 and report['passed']
 for rate in [44100,48000,96000]:
  actual=O/'Validation/copied_factory_tests'/kind/f'{rate}.f32';expected=P/'probe-output/h15-bridge-v1'/f'{rate}.f32';assert actual.read_bytes()==expected.read_bytes();rows.append({'format':kind,'host_rate':rate,'frames':65536,'byte_exact_to_immutable_bridge':True,'sha256':sha(actual)})
 shutil.copytree(P/'runs'/run,O/'Validation/runs'/run)
save(Q/'copied_bundle_review.json',{'date':'2026-12-04','passed':True,'kind':'actual_copied_AU_VST3_factory_render_and_state_review','rows':rows,'audio_frames_per_format':196608,'deadband_state_and_sibling_controller_verified':True,'installation_or_audio_MIDI_device_access':False,'full_voice_or_live_DAW_acceptance':False})
latency=Q/'latency';assert read(latency/'run.json')['exit_code']==0;latencyRows=[json.loads(line)for line in(latency/'run.stdout.txt').read_text().splitlines()];assert len(latencyRows)==7 and all(x['passed']for x in latencyRows)
save(Q/'latency_review.json',{'date':'2026-12-04','passed':True,'kind':'measured_synthetic_passthrough_adapter_latency_not_physical_pedal','rows':latencyRows,'peak_and_energy_centroid_within_one_host_sample_of_fractional_nominal':True,'reported_integer_is_ceil_nominal':True,'effect_intrinsic_delay_or_physical_clock_identified':False})
for name in ['copied_bundle_review.json','latency_review.json']:shutil.copy2(Q/name,O/'Validation/qualification'/name)
shutil.copytree(latency,O/'Validation/qualification/latency')
shutil.copy2(Path(__file__),O/'Source/scripts/seal_package.py')
manifest=O/'manifest.sha256';assert not manifest.exists();files=[p for p in sorted(O.rglob('*'))if p.is_file()];manifest.write_text(''.join(f'{sha(p)}  {p.relative_to(O)}\n'for p in files))
archive=Path(str(O)+'.zip');assert not archive.exists();commands=[]
cmd=['/usr/bin/ditto','-c','-k','--keepParent','--norsrc',str(O),str(archive)];r=subprocess.run(cmd,capture_output=True,text=True);commands.append({'command':cmd,'exit_code':r.returncode,'stderr':r.stderr});assert r.returncode==0
extract=P/'archive-check';extract.mkdir(exist_ok=False);cmd=['/usr/bin/ditto','-x','-k',str(archive),str(extract)];r=subprocess.run(cmd,capture_output=True,text=True);commands.append({'command':cmd,'exit_code':r.returncode,'stderr':r.stderr});assert r.returncode==0
copy=extract/O.name;left={str(p.relative_to(O)):p for p in O.rglob('*')if p.is_file()};right={str(p.relative_to(copy)):p for p in copy.rglob('*')if p.is_file()};assert set(left)==set(right)
for name,a in left.items():assert sha(a)==sha(right[name]),name
signatures=[]
for kind,ext in [('AU','.component'),('VST3','.vst3')]:
 bundle=copy/'Plug-Ins'/kind/('LostFound Research v15'+ext);cmd=['/usr/bin/codesign','--verify','--deep','--strict',str(bundle)];r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stderr
 exe=bundle/'Contents/MacOS/LostFound Research v15';assert exe.stat().st_mode&0o111;signatures.append({'format':kind,'exit_code':r.returncode,'executable_sha256':sha(exe),'executable_mode_preserved':True})
save(Q/'package_archive_review.json',{'date':'2026-12-04','passed':True,'package':str(O.relative_to(ROOT)),'archive':str(archive.relative_to(ROOT)),'archive_sha256':sha(archive),'archive_bytes':archive.stat().st_size,'files':len(left),'all_extracted_files_byte_equal':True,'package_manifest_sha256':sha(manifest),'extracted_AU_VST3_signatures_and_execute_modes_verified':signatures,'commands':commands,'copied_bundle_review':str((Q/'copied_bundle_review.json').relative_to(ROOT)),'copied_bundle_review_sha256':sha(Q/'copied_bundle_review.json'),'device_access':False,'installed_products_changed':False,'whole_goal_complete':False})
print(json.dumps({'passed':True,'files':len(left),'archive':str(archive.relative_to(ROOT)),'archive_bytes':archive.stat().st_size,'whole_goal_complete':False}))
