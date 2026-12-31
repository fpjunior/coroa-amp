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
drain = """                    // Coroa Amp: so descarta o que ficou PARADO na fila. A interface pode entregar
                    // o som em rajadas; o que conta e o minimo visto durante 1 segundo.
                    if (auto queued = nativeInputStream->getAvailableFrames())
                    {
                        queuedMin = jmin (queuedMin, (int) queued.value());
                        queuedFrames += numFrames;
                        if (queuedFrames >= sampleRate)
                        {
                            for (auto excess = queuedMin > numFrames * 2 ? queuedMin - numFrames : 0; excess > 0;)
                            {
                                auto dropped = nativeInputStream->read (inputStreamNativeBuffer.data(), jmin (excess, numFrames), 0);
                                if (! dropped || dropped.value() <= 0)
                                    break;
                                excess -= dropped.value();
                            }
                            queuedMin = std::numeric_limits<int>::max();
                            queuedFrames = 0;
                        }
                    }

"""
member = "        std::vector<SampleType> inputStreamNativeBuffer;\n"
if source.count(member) != 1:
    sys.exit("patch_juce: o JUCE mudou, variavel da entrada nao encontrada")
source = source.replace(member, member + "        int queuedMin = std::numeric_limits<int>::max(), queuedFrames = 0;\n")
path.write_text(source.replace(line, drain + line))
print("patch_juce: ok")
