# Coroa Amp

Plugin de guitarra do **Júnior Coroa** — timbres e presets pensados para culto e palco.
Feito por guitarrista de igreja, para guitarrista de igreja.

## Estado
Protótipo inicial (23/12/2026): plugin VST3/AU/Standalone em JUCE (C++) com gate, compressor, drive, capturas NAM, IR de caixa, EQ, delay e reverb.
Próximos passos no `docs/ROTEIRO.md`.

## Como compilar (Mac)
Pré-requisitos: Xcode (ou Command Line Tools) e CMake 3.24+.
Passo a passo completo, incluindo ligar a guitarra, em `docs/COMO-TESTAR.md`.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
```

O JUCE 8.0.6 é baixado automaticamente na primeira compilação
(ou aponte um clone seu com `-DJUCE_DIR=~/JUCE`).

## Estrutura
- `Source/PluginProcessor.*` — motor de áudio (DSP)
- `Source/PluginEditor.*` — interface
- `docs/ROTEIRO.md` — plano do produto: captura de timbres, presets gospel, licença e venda
