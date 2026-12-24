from pathlib import Path
import json,hashlib,shutil,subprocess,plistlib,struct,math,re
P=Path(__file__).resolve().parents[1];ROOT=P.parents[1];Q=P/'qualification';Q.mkdir(exist_ok=False)
O=ROOT/'outputs/LostFound_Research_v15_AU_VST3_0.1.2_20261204'
read=lambda p:json.loads(p.read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def save(p,x):p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(x,ensure_ascii=False,indent=2)+'\n')
def run_result(name):
 d=P/'runs'/name;r=read(d/'receipt.json');assert r['exit_code']==0,(name,r);assert sha(Path(r['command'][0]))==r['executable_sha256']
 return json.loads((d/'stdout.txt').read_text().splitlines()[-1])
def text_section(p):
 data=p.read_bytes();assert struct.unpack_from('<I',data)[0]==0xfeedfacf;at=32
 for _ in range(struct.unpack_from('<I',data,16)[0]):
  cmd,size=struct.unpack_from('<II',data,at)
  if cmd==0x19:
   for n in range(struct.unpack_from('<I',data,at+64)[0]):
    s=at+72+n*80
    if data[s:s+16].rstrip(b'\0')==b'__text' and data[s+16:s+32].rstrip(b'\0')==b'__TEXT':
     length=struct.unpack_from('<Q',data,s+40)[0];offset=struct.unpack_from('<I',data,s+48)[0];return hashlib.sha256(data[offset:offset+length]).hexdigest()
  at+=size
 raise AssertionError('missing text section')
provenance=read(P/'source_provenance.json');assert len(provenance['files'])==126
for f in provenance['files']:assert sha(ROOT/f['source'])==f['sha256']==sha(ROOT/f['copy'])
assert len(list((P/'core').glob('*.cpp')))==51 and len(list((P/'core').glob('*.hpp')))==58
native={n:run_result(n) for n in ['controls-v2','transport-v2','processor-v2','processor-boundaries-v1']}
san={n:run_result('asan-'+n+'-v1') for n in ['controls_tests','plugin_transport_tests','processor_tests']}
assert all(v['passed'] for v in [*native.values(),*san.values()])
assert read(P/'tsan-attempt-01/run.json')['exit_code']==0
tsan=read(P/'tsan-attempt-01/run.stdout.txt');assert tsan['passed'] and tsan['incoherent_snapshots']==0 and not tsan['writer_wait_free']
assert not (P/'tsan-attempt-01/run.stderr.txt').read_text()
for name in ['Controls.hpp','Controls.cpp']:
 assert sha(P/'plugin'/name)==read(P/'tsan-attempt-01/source_hashes.json')['plugin/'+name]
profiles={}
for kind in ['ordinary','asan_ubsan']:
 result=ROOT/(P/('last_engine_validation_'+kind+'.txt')).read_text().strip();d=read(result)
 assert d['passed'] and d['cases']==51 and d['saved_frame_observations']==3366912 and d['new_original_calls']==0
 for row in d['rows']:
  assert row['passed'] and row['exit_code']==0 and len(row['checks'])==5 and all(row['checks'].values())
  assert sha(ROOT/row['source_report'])==row['source_report_sha256']
 for row in d['sources']:assert sha(ROOT/row['path'])==row['sha256']
 profiles[kind]={'path':str(result.relative_to(ROOT)),'sha256':sha(result),'cases':51,'frames':3366912}
rows=[]
for rate in [44100,48000,96000]:
 names=['h15-bridge-v1','processor-v3','vst3-v4','au-v4'];paths=[P/'probe-output'/n/f'{rate}.f32' for n in names];data=[q.read_bytes() for q in paths]
 assert all(x==data[0] for x in data) and len(data[0])==65536*8
 samples=struct.unpack('<131072f',data[0]);assert all(math.isfinite(x) for x in samples) and any(x!=0 for x in samples)
 quiet=[P/'probe-output'/n/f'{rate}.deadband.f32' for n in ['processor-v3','vst3-v4','au-v4']]
 assert all(q.read_bytes()==bytes(16384*8) for q in quiet)
 rows.append({'host_rate':rate,'frames':65536,'four_paths_byte_exact':True,'all_audio_finite':True,'nonzero_float_samples':sum(x!=0 for x in samples),'peak':max(abs(x) for x in samples),'sources':[{'path':str(q.relative_to(ROOT)),'sha256':sha(q)} for q in paths+quiet]})
for n in ['actual-vst3-v4','actual-au-v4','processor-reference-v3','h15-bridge-reference-v1']:
 d=P/'runs'/n;r=read(d/'receipt.json');assert r['exit_code']==0 and sha(Path(r['command'][0]))==r['executable_sha256']
for n in ['au-v4','vst3-v4']:
 report=read(P/'probe-output'/n/'report.json');assert report['passed'] and len(report['results'])==3
 for row in report['results']:assert row['parameter_count']==24 and row['tail_seconds']=='infinity' and row['mode_deadband_state_recalled'] and row['modify_sibling_controller_updated']
art=P/'build/LFResearchPlugin_artefacts/Release';bundles={k:art/k/('LostFound Research v15'+('.component' if k=='AU' else '.vst3')) for k in ['AU','VST3']};identities={}
for kind,bundle in bundles.items():
 info=plistlib.loads((bundle/'Contents/Info.plist').read_bytes());assert info['CFBundleIdentifier']=='local.chickenchukka.lfresearchv15.plugin' and info['CFBundleShortVersionString']=='0.1.2'
 exe=bundle/'Contents/MacOS'/info['CFBundleExecutable'];cmd=['/usr/bin/codesign','--verify','--deep','--strict','--verbose=2',str(bundle)];r=subprocess.run(cmd,capture_output=True,text=True);assert r.returncode==0,r.stderr
 save(Q/(kind+'_signature.json'),{'command':cmd,'exit_code':r.returncode,'stdout':r.stdout,'stderr':r.stderr,'executable_sha256':sha(exe)})
 arch=subprocess.check_output(['/usr/bin/lipo','-archs',str(exe)],text=True).strip();assert arch=='arm64'
 identities[kind]={'bundle_id':info['CFBundleIdentifier'],'version':info['CFBundleShortVersionString'],'arm64':True,'executable_sha256':sha(exe),'text_section_sha256':text_section(exe)}
 if kind=='AU':
  ac=info['AudioComponents'][0];assert(ac['type'],ac['manufacturer'],ac['subtype'])==('aufx','ChCk','Lr15');identities[kind]['component']=ac
 else:
  module=(bundle/'Contents/Resources/moduleinfo.json').read_text();ids=re.findall(r'"CID"\s*:\s*"([A-F0-9]{32})"',module);assert ids[0]=='ABCDEF019182FAEB4368436B4C723135';identities[kind]['class_ids']=ids
before=P/'signing-preflight/linker_signed_before_bundle_seal.component/Contents/MacOS/LostFound Research v15';assert text_section(before)==identities['AU']['text_section_sha256']
save(Q/'AU_signature_repair_text_unchanged.json',{'passed':True,'initial_failed_signature_preserved':True,'before_executable_sha256':sha(before),'after_executable_sha256':identities['AU']['executable_sha256'],'text_section_sha256':text_section(before),'DSP_text_bytes_changed':False})
summary={'date':'2026-12-04','passed':True,'kind':'isolated_v15_plugin_offline_qualification_not_full_host_or_voice_acceptance','version':'0.1.2','core_revision':'shared_signal_v15','original126_input_copies_exact':True,'core_CPP':51,'core_HPP':58,'core_DSP_modified':False,'formats':identities,'parameters':24,'stereo_only':True,'reference_rate_coordinate':31250,'physical_sample_clock_identified':False,'native_tests':native,'ASan_UBSan_float_cast_overflow_tests':san,'TSan_Controls_only':tsan,'LeakSanitizer_executed':False,'native_wrapper51_profiles':profiles,'actual_format_synthetic_audible_frames_per_path':196608,'deadband_synthetic_silent_frames_per_path':49152,'four_path_rows':rows,'new_original_calls':0,'new_original_cold_histories':0,'registered_cold_histories_unchanged':124,'registered_frame_observations_per_profile_unchanged':12386304,'strict_all_fields_finite_contract_passed':False,'device_audio_MIDI_ports_opened':False,'installed_products_presets_settings_modified':False,'matrix159_changed':False,'whole_goal_complete':False,'limits':['Actual format comparison is one declared Grain/Pitch panel and synthetic input at three host rates, not all voices or arbitrary host automation.','CAS parameter writers retry and are not wait-free; sustained live deadlines and host lifecycle allocation remain open. Audio snapshot reads have three attempts.','Prepared processor-thread six allocation APIs plus reset were measured with positive controls; no AU/VST3 host lifecycle allocation claim.','AU local registration needed the approved local process run; no installed AU or global disk registration. JUCE AU hosting reset() is a base no-op, so parity fixtures release and prepare both formats.','Initial nonzero expectation at dual zero-amount deadband was wrong; failed runs retained, explicit silence and nonzero-amount phases now separate.','Generic parameter editor; full original presentation, real DAW UI/automation/session/tail lifecycle and exact-binary listening acceptance remain separate.','Independent new state format; old product program compatibility, external CC/physical legacy firmware/clock and H9000 native graph remain open.']}
save(Q/'validation_summary.json',summary)
readme='''# LostFound Research v15 AU / VST3 0.1.2

独立研究候选，Apple Silicon arm64，macOS 12 起，双声道。本包未安装。现有 Hide and Seek0.1.84、认可0.1.68、Research v13/v15 Standalone 与用户预设继续保留。

AU：aufx / ChCk / Lr15；VST3：Fx；独立身份 local.chickenchukka.lfresearchv15.plugin。24个参数保存模式、MODIFY迟滞选择及增益等控制，使用独立状态格式。当前为通用参数编辑器。宿主承担设备与文件播放管理；外部 MIDI/Clock 桥仍单独研究。

51CPP/58HPP 声音核心逐字节沿用 shared_signal_v15。实际 AU、VST3、Processor 与原 Engine/HostAdapter 在44.1/48/96kHz各65536帧合成有声测试中逐样本一致；双侧零效果量另各16384帧静音用例。原51条固定255-idle宿主桥历史用新静态归档复跑，普通与ASan+UBSan均通过，合计每配置3366912历史帧；它们不是51条实际插件格式或新的原机历史。

参数死区144模式组合、8064次单比特损坏拒绝、8路并发与TSan、7采样率转换、分块/重置、多实例、5采样率延迟旁路、FPCR/FPSR保存及处理线程六类分配观察通过。CAS写入可重试，未证明最坏完成时限。AU/VST3宿主生命周期与长期实时截止、全部声音/路由自动化、真实DAW保存/重开、界面及精确构建听音仍待验收。原机硬件匹配与全159项验收没有因此提升。

参考速率31250是当前模型坐标，未认定旧原机物理采样时钟。插件输入默认0dB、输出-12dB；原播放器输入默认+18dB的响度不能直接混比。插件旁路为按报告整数延迟输出单位增益干声，同时让核心继续处理。冻结可能无限持续，向宿主报告无限尾音。

Plug-Ins/保存候选，Source/保存本版源码，ThirdPartyLicenses/保留依赖许可原文，Validation/保存本轮回执与限制。构建需提供已有JUCE8.0.6及修补源路径；CMake禁止自动安装。Sources不含原BIN/WAV或原产品预设。验证报告中的原冷历史累计仍124/12386304帧；全字段有限性契约仍为false。
'''
(P/'README_0.1.2_qualification.md').write_text(readme)
O.mkdir(exist_ok=False)
for kind,bundle in bundles.items():shutil.copytree(bundle,O/'Plug-Ins'/kind/bundle.name)
for name in ['core','host','plugin','tests','scripts','assets']:shutil.copytree(P/name,O/'Source'/name)
for name in ['CMakeLists.txt','run_engine_validation.py','source_provenance.json','README_0.1.2_qualification.md']:shutil.copy2(P/name,O/'Source'/name)
shutil.copytree(P/'ThirdPartyLicenses',O/'ThirdPartyLicenses');(O/'README.md').write_text(readme)
shutil.copytree(Q,O/'Validation/qualification');shutil.copytree(P/'runs',O/'Validation/runs');shutil.copytree(P/'probe-output',O/'Validation/probe-output')
for name in ['tsan-attempt-01','signing-preflight']:
 dest=O/'Validation'/name;dest.mkdir(parents=True)
 for q in (P/name).iterdir():
  if q.is_file() and q.suffix in ['.json','.txt']:shutil.copy2(q,dest/q.name)
for label in sorted(P.glob('*build-attempt-*')):
 if not label.is_dir():continue
 dest=O/'Validation/build_receipts'/label.name;dest.mkdir(parents=True)
 for q in label.iterdir():
  if q.is_file():shutil.copy2(q,dest/q.name)
for kind,row in profiles.items():shutil.copy2(ROOT/row['path'],O/'Validation'/('native_wrapper51_'+kind+'.json'))
save(Q/'package_prepared.json',{'passed':True,'package':str(O.relative_to(ROOT)),'validation_summary_sha256':sha(Q/'validation_summary.json'),'archive_created':False,'copied_factory_tests_pending':True})
print(json.dumps({'passed':True,'package':str(O.relative_to(ROOT)),'four_path_rates':3,'new_original_histories':0,'whole_goal_complete':False}))
