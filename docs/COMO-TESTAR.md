# Como testar o Coroa Amp no Mac

1. Instale o Xcode (App Store) e o CMake (`brew install cmake`).
2. Clone o JUCE ao lado: `git clone https://github.com/juce-framework/JUCE.git ~/JUCE`
3. Clone este repo e compile:
   ```bash
   git clone https://github.com/fpjunior/coroa-amp.git
   cd coroa-amp
   cmake -B build -DJUCE_DIR=~/JUCE
   cmake --build build --config Release
   ```
4. Abra o app **Coroa Amp** gerado em `build/CoroaAmp_artefacts/Release/Standalone/`,
   ligue a guitarra na interface e toque. O VST3/AU é copiado automaticamente para as pastas do sistema e aparece no Reaper/Logic.

## Presets para experimentar (valores dos knobs)
- **Clean de adoração**: Input 0, Drive 5, Bass +2, Mid 0, Treble +3, Delay 25, Reverb 35, Output 0
- **Drive de louvor**: Input +3, Drive 35, Bass +1, Mid +3, Treble +2, Delay 15, Reverb 20, Output -2
- **Lead de solo**: Input +6, Drive 65, Bass 0, Mid +5, Treble +3, Delay 35, Reverb 25, Output -4
