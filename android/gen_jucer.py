#!/usr/bin/env python3
"""Gera o projeto do Projucer (.jucer) do app Android a partir das fontes.

Uso: gen_jucer.py <pasta do JUCE> <pasta do NeuralAmpModelerCore> <chave.keystore>
"""
import pathlib, sys
from xml.sax.saxutils import quoteattr

juce, nam, keystore = (pathlib.Path(p).resolve() for p in sys.argv[1:4])
root = pathlib.Path(__file__).resolve().parent.parent
out = root / "android" / "_gen"
out.mkdir(parents=True, exist_ok=True)

files, ids = [], iter(range(1, 100000))
def add(path, compile=False, resource=False):
    rel = pathlib.Path("../..") / path.relative_to(root) if path.is_relative_to(root) else path
    files.append(f'<FILE id="f{next(ids):05d}" name={quoteattr(path.name)} compile="{int(compile)}" '
                 f'resource="{int(resource)}" file={quoteattr(str(rel))}/>')

for f in sorted((root / "Source").glob("*")):
    add(f, compile=f.suffix == ".cpp")
add(root / "android" / "AndroidMain.cpp", compile=True)
add(root / "android" / "AndroidShell.h")
for f in sorted((nam / "NAM").rglob("*.cpp")):
    add(f, compile=True)
# as mesmas imagens do CMakeLists.txt
for name in ("amp.png cab.png knob.png chave.png knob_pedal.png pedal_delay.png logo.png pedal_comp.png "
             "pedal_drive.png pedal_mod.png pedal_reverb.png fundo.jpg").split():
    add(root / "assets" / "img" / name, resource=True)
for f in sorted((root / "assets" / "img" / "live").glob("*.png")):
    add(f, resource=True)
add(root / "assets" / "img" / "icone.png")
icon = files[-1].split('"')[1]
# presets que vao dentro do app
for f in sorted((root / "assets" / "presets").glob("*.coroa")):
    add(f, resource=True)

modules = ["juce_audio_basics", "juce_audio_devices", "juce_audio_formats", "juce_audio_processors",
           "juce_audio_utils", "juce_core", "juce_data_structures", "juce_dsp", "juce_events",
           "juce_graphics", "juce_gui_basics", "juce_gui_extra"]
headers = [root / "android" / "include", root / "Source", nam, nam / "Dependencies" / "eigen",
           nam / "Dependencies" / "nlohmann"]
header_path = "&#10;".join(str(h) for h in headers)
config = (f'headerPath="{header_path}" optimisation="3" linkTimeOptimisation="1" '
          'androidArchitectures="arm64-v8a armeabi-v7a"')
paths = "".join(f'<MODULEPATH id="{m}" path="{juce / "modules"}"/>' for m in modules)

(out / "CoroaAmp.jucer").write_text(f"""<?xml version="1.0" encoding="UTF-8"?>
<JUCERPROJECT id="CoAmAn" name="Coroa Amp" projectType="guiapp" version="0.1.0" companyName="Kralinfo"
              bundleIdentifier="br.com.kralinfo.coroaamp" useAppConfig="0" addUsingNamespaceToJuceHeader="0"
              cppLanguageStandard="20" binaryDataNamespace="ArtData" jucerFormatVersion="1"
              defines="COROA_WITH_NAM=1&#10;NAM_SAMPLE_FLOAT=1&#10;NAM_ENABLE_A2_FAST=1&#10;JUCE_WEB_BROWSER=0&#10;JUCE_USE_CURL=0">
  <MAINGROUP id="main" name="Coroa Amp">{"".join(files)}</MAINGROUP>
  <MODULES>{"".join(f'<MODULE id="{m}" showAllCode="1"/>' for m in modules)}</MODULES>
  <JUCEOPTIONS JUCE_STRICT_REFCOUNTEDPOINTER="1" JUCE_USE_ANDROID_OBOE="1"/>
  <EXPORTFORMATS>
    <ANDROIDSTUDIO targetFolder="Builds/Android" androidMinimumSDK="24" androidTargetSDK="34"
                   microphonePermissionNeeded="1" androidBluetoothNeeded="1" androidBluetoothScanNeeded="1"
                   androidBluetoothConnectNeeded="1" androidScreenOrientation="userLandscape"
                   bigIcon="{icon}" smallIcon="{icon}" extraLinkerFlags="-Wl,-z,max-page-size=16384"
                   androidKeyStore="{keystore}" androidKeyStorePass="android" androidKeyAlias="coroa"
                   androidKeyAliasPass="android">
      <CONFIGURATIONS>
        <CONFIGURATION name="Release" isDebug="0" targetName="CoroaAmp" {config}/>
      </CONFIGURATIONS>
      <MODULEPATHS>{paths}</MODULEPATHS>
    </ANDROIDSTUDIO>
  </EXPORTFORMATS>
</JUCERPROJECT>
""")
print(out / "CoroaAmp.jucer")
