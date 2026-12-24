from pathlib import Path
import subprocess,sys
j=Path(sys.argv[1]).resolve();here=Path(__file__).resolve().parent
rels=['modules/juce_audio_plugin_client/juce_audio_plugin_client_AU_1.mm','modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp','modules/juce_audio_processors/format_types/juce_VST3Common.h','extras/Build/CMake/JUCEUtils.cmake']
# Use a private JUCE 8.0.6 copy. Normalize upstream CRLF before applying unified patches.
assert (j/'CMakeLists.txt').is_file()
for rel in rels:
 p=j/rel;p.write_text(p.read_text())
for name in ['JUCE_8.0.6_filename_quoting.patch','AU_CFString_ownership.patch','Unsupported_SysEx_realtime.patch']:
 subprocess.run(['/usr/bin/git','apply',str(here/name)],cwd=j,check=True)
print('Private JUCE patches applied')
