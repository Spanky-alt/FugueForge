"""Makes the release archive of one platform: package.py win64|win32|macos <build folder> <JUCE folder> <output folder>"""
import pathlib, re, shutil, struct, subprocess, sys

platform, build, juce, out = sys.argv[1], *map(pathlib.Path, sys.argv[2:5])
root = pathlib.Path(__file__).resolve().parent.parent
version = re.search(r'project\(FugueForge VERSION ([\d.]+)', (root / 'CMakeLists.txt').read_text(encoding='utf-8')).group(1)
name = f'FugueForge-{version}-{platform}'
stage = out / name
art = build / 'plugin/FugueForge_artefacts/Release'
mac = platform == 'macos'
stage.mkdir(parents=True)           # fails if it exists: never mix two builds

if mac:
    for source in ('VST3/FugueForge.vst3', 'AU/FugueForge.component', 'Standalone/FugueForge.app'):
        target = stage / pathlib.Path(source).name
        subprocess.run(['ditto', art / source, target], check=True)
        # No Apple developer certificate: an ad-hoc signature, without which Apple Silicon refuses to run the code at all.
        subprocess.run(['codesign', '--force', '--deep', '--sign', '-', target], check=True)
        subprocess.run(['codesign', '--verify', '--deep', '--strict', target], check=True)
        archs = subprocess.run(['lipo', '-archs', target / 'Contents/MacOS/FugueForge'], check=True, capture_output=True, text=True).stdout.split()
        assert sorted(archs) == ['arm64', 'x86_64'], archs
else:
    shutil.copytree(art / 'VST3/FugueForge.vst3', stage / 'FugueForge.vst3')
    shutil.copy2(art / 'Standalone/FugueForge.exe', stage)
    folder, machine = ('x86_64-win', 0x8664) if platform == 'win64' else ('x86-win', 0x14C)
    for binary in (stage / f'FugueForge.vst3/Contents/{folder}/FugueForge.vst3', stage / 'FugueForge.exe'):
        data = binary.read_bytes()
        assert struct.unpack_from('<H', data, struct.unpack_from('<I', data, 0x3C)[0] + 4)[0] == machine, f'{binary}: wrong processor'

shutil.copy2(root / 'LICENSE', stage)
text = (root / f'packaging/README-{"macos" if mac else "windows"}.txt').read_text(encoding='utf-8')
bits = {'win64': '64-bit', 'win32': '32-bit', 'macos': ''}[platform]
text = text.replace('@VERSION@', version).replace('@BITS@', bits)
licences = [('VST3 SDK (Steinberg)', 'juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt'),
            ('HarfBuzz', 'juce_graphics/fonts/harfbuzz/COPYING'), ('SheenBidi', 'juce_graphics/unicode/sheenbidi/LICENSE'),
            ('libpng', 'juce_graphics/image_formats/pnglib/LICENSE'),
            ('Independent JPEG Group library (this software is based in part on the work of the Independent JPEG Group)', 'juce_graphics/image_formats/jpglib/README'),
            ('zlib', 'juce_core/zip/zlib/README'), ('FLAC', 'juce_audio_formats/codecs/flac/Flac Licence.txt'),
            ('Ogg Vorbis', 'juce_audio_formats/codecs/oggvorbis/Ogg Vorbis Licence.txt')]
if mac: licences.append(('AudioUnitSDK (Apple)', 'juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt'))
third = ('FugueForge is built with the JUCE framework 8.0.15 (https://github.com/juce-framework/JUCE),\n'
         'used under the GNU AGPL version 3, see LICENSE. JUCE contains the components listed below.\n')
for title, path in licences:
    third += f'\n{"=" * 78}\n{title}\n{"=" * 78}\n\n{(juce / "modules" / path).read_text(encoding="utf-8", errors="replace").strip()}\n'
for file, content in (('README.txt', text), ('THIRD-PARTY-LICENSES.txt', third)):
    (stage / file).write_bytes(content.encode('utf-8') if mac else content.replace('\n', '\r\n').encode('utf-8-sig'))

if mac: subprocess.run(['ditto', '-c', '-k', '--keepParent', stage, out / f'{name}.zip'], check=True)      # keeps permissions and signatures
else: shutil.make_archive(str(stage), 'zip', out, name)
print(out / f'{name}.zip')
