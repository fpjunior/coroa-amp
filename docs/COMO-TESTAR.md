# Como testar o Coroa Amp no Mac

## 1. Pré-requisitos (uma vez só)
- Xcode pela App Store (ou só as Command Line Tools: `xcode-select --install`)
- CMake: `brew install cmake`

## 2. Baixar e compilar
O repo é privado: se o `git clone` pedir senha, rode `gh auth login` antes
(ou baixe o ZIP pelo botão **Code** no GitHub e descompacte).

```bash
git clone https://github.com/fpjunior/coroa-amp.git
cd coroa-amp
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
```

Não precisa clonar o JUCE na mão: a primeira compilação baixa o JUCE 8.0.6
sozinha (demora um pouco; as próximas são rápidas). O VST3/AU é copiado
automaticamente pras pastas do sistema e aparece no Reaper/Logic.

## 3. Abrir e ligar a guitarra
Abra o app **Coroa Amp** em `build/CoroaAmp_artefacts/Release/Standalone/`.
Na primeira vez ele pode abrir sem som: é a configuração de áudio.

1. Menu **Options → Audio/MIDI Settings**
2. **Output** e **Input**: escolha sua interface de áudio
3. **Active input channels**: deixe ligado o canal onde a guitarra está plugada
4. **Buffer size**: 128 ou 256 (menor = menos atraso, mas pode estalar)
5. Comece com o **Output** do plugin baixo e suba aos poucos.
   Use fone ou caixa longe da guitarra pra não dar microfonia.

Se sair som só de um lado, confira o canal de entrada ativo no passo 3.

## Presets para experimentar (valores dos knobs)
- **Clean de adoração**: Input 0, Drive 5, Bass +2, Mid 0, Treble +3, Delay 25, Reverb 35, Output 0
- **Drive de louvor**: Input +3, Drive 35, Bass +1, Mid +3, Treble +2, Delay 15, Reverb 20, Output -2
- **Lead de solo**: Input +6, Drive 65, Bass 0, Mid +5, Treble +3, Delay 35, Reverb 25, Output -4

## Se travar
Me manda o erro exatamente como apareceu (print ou texto do terminal)
que a gente resolve junto.

## Interface v2
- **Cadeia de sinal** (topo): clique em DRIVE, DELAY ou REVERB para ligar/desligar o pedal (LED apaga quando desligado).
- **Amplificador** (centro): GAIN, BASS, MID, TREBLE, PRESENCE e MASTER nos knobs do painel; arraste na vertical. DELAY e REVERB ficam nos knobs das laterais; INPUT no canto superior direito.
- **Cenas A-E** (embaixo): CLEAN, CRUNCH, DRIVE, AMBIENTE e SOLO aplicam o timbre completo com um clique.
- Medidores IN/OUT no topo: se o IN nao mexer, o sinal nao esta chegando ao plugin.

## Bloco CAB (IR de caixa) e latencia

Sem caixa, guitarra direta soa "abelha em lata" (fizz). O bloco **CAB** na
cadeia de sinal e a caixa: clique nele para ligar/desligar e compare. O
**CAB MIX** (lateral esquerda) mistura o som com/sem caixa; 100 = so caixa.

O IR padrao e **sintetico** (gerado em codigo, curva tipica de caixa de
guitarra) — placeholder honesto, nao e captura de caixa real. Para usar um
IR de verdade: botao **Carregar IR (.wav)** embaixo do amplificador e
escolha um arquivo .wav mono ou estereo (o nome aparece ao lado; o caminho
fica salvo na sessao). **IR sintetico** volta ao padrao. Depois da para
capturar o IR da sua propria caixa/pedaleira e carregar do mesmo jeito.

### Latencia (atraso ao tocar)

O plugin em si nao adiciona latencia (a convolucao do CAB e de latencia
zero); o atraso vem do buffer e da interface. Para tocar com o minimo:

1. **Options → Audio/MIDI Settings**: buffer **64** (ou **32**, se nao
   estalar) e sample rate **48000 Hz**.
2. Na Scarlett Solo, **Direct Monitor desligado** — ligado, voce ouve a
   guitarra seca junto com a processada (parece eco/atraso).
3. Fone **com fio** na interface (Bluetooth adiciona muito atraso).
4. Feche apps pesados durante o teste.
