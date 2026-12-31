#!/usr/bin/env python3
"""Corrige o atraso da entrada no JUCE 8.0.6 (Oboe) antes de compilar o APK.

O JUCE le da entrada so um bloco por vez e nunca esvazia a fila. O que se acumula
la (por exemplo, entre abrir a entrada e a saida) vira atraso fixo.
Uso: patch_juce.py <pasta do JUCE>
"""
import pathlib, sys

path = pathlib.Path(sys.argv[1]) / "modules/juce_audio_devices/native/juce_Oboe_android.cpp"
source = path.read_text()
line = "                    auto result = nativeInputStream->read (inputStreamNativeBuffer.data(), numFrames, 0);\n"
if source.count(line) != 1:
    sys.exit("patch_juce: o JUCE mudou, linha da leitura nao encontrada")
drain = """                    // Coroa Amp: descarta o que ficou acumulado na entrada
                    if (auto queued = nativeInputStream->getAvailableFrames(); queued && queued.value() > numFrames * 2)
                    {
                        for (auto excess = queued.value() - numFrames; excess > 0;)
                        {
                            auto dropped = nativeInputStream->read (inputStreamNativeBuffer.data(), jmin (excess, numFrames), 0);
                            if (! dropped || dropped.value() <= 0)
                                break;
                            excess -= dropped.value();
                        }
                    }

"""
path.write_text(source.replace(line, drain + line))
print("patch_juce: ok")
