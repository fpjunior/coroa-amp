# Coroa Amp

Plugin de guitarra do **Júnior Coroa** — timbres e presets pensados para culto e palco.
Feito por guitarrista de igreja, para guitarrista de igreja.

## Estado
Protótipo inicial (23/12/2026): plugin VST3/AU/Standalone em JUCE (C++) com ganho de entrada/saída.
Próximos passos no `docs/ROTEIRO.md`.

## Como compilar (Mac)
Pré-requisitos: Xcode, CMake 3.22+ e JUCE 8 (clonado ao lado ou via `JUCE_DIR`).

```bash
cmake -B build -DJUCE_DIR=~/JUCE
cmake --build build --config Release
```

O JUCE também pode ser baixado automaticamente se você descomentar o FetchContent no `CMakeLists.txt`.

## Estrutura
- `Source/PluginProcessor.*` — motor de áudio (DSP)
- `Source/PluginEditor.*` — interface
- `docs/ROTEIRO.md` — plano do produto: captura de timbres, presets gospel, licença e venda
