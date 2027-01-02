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

## Capturas NAM e IR de caixa
- **Carregar captura (.nam)**: substitui o amp embutido. Use a interface de audio na taxa da captura (normalmente **48000 Hz**); o plugin avisa se estiver diferente.
- **Carregar caixa (IR)**: arquivo .wav/.aif de ate 2 s. Se a captura ja inclui caixa ("full rig"), desligue o bloco **CAB** na cadeia.
- O botao **X** volta para o amp ou a caixa embutidos.
- **GATE** corta o ruido (gire para a direita se chiar); **TEMPO ms** ajusta o delay.
- O projeto guarda o caminho dos arquivos: se mover o arquivo, carregue de novo.
- Para vender o produto, so inclua capturas e IRs seus ou com autorizacao por escrito.
- A primeira compilacao baixa tambem o NeuralAmpModelerCore e o Eigen. Precisa de CMake 3.24+.

## Captura e IRs ja embutidos
Coloque os arquivos `.nam` e `.wav` em `assets/local/` antes de compilar. Eles entram no
plugin e carregam sozinhos. A pasta nao vai para o GitHub (cada computador precisa da sua copia).
Com mais de um `.nam`, o primeiro e usado. Os IRs aparecem na lista de caixas.
Captura com caixa incluida (amp + cab) ja abre com o bloco CAB desligado.

## Tela do delay
Clique no bloco **DELAY** para abrir o pedal (o LED do bloco liga/desliga); **AMP/EQ** volta ao amp.
MIX, TONE, FEEDBACK e TIME; **TAP TEMPO** no footswitch direito; **SYNC** usa o andamento da DAW
(no app sozinho, o do tap) e o TIME passa a escolher a figura; **PING PONG** alterna os lados.

## Telas de drive e reverb
Clique em **COMP** (SUSTAIN, LEVEL, ATTACK, BLEND), **DRIVE** (DRIVE, LEVEL, TONE) ou **REVERB**
(MIX, DECAY, TONE, SHIMMER); o footswitch liga/desliga. O compressor fica antes do drive e vem desligado.
Para clean de worship: SUSTAIN 50, ATTACK 12, BLEND 80.

**Ordem da cadeia:** arraste um bloco para outra posição, ou abra o bloco e use as setas ao lado de LIGADO.
AMP e CAB andam juntos. A ordem é salva no preset. Drive e amp são mono:
o que estiver antes deles em estéreo (mod, delay, reverb) é somado em mono.

**MOD:** CHORUS, DETUNE, ROTARY (SPEED de lento a rápido) e TREMOLO podem ser **somados**. A luz de cada
um liga/desliga; o nome escolhe qual os knobs ajustam, e cada efeito guarda os próprios valores. O
footswitch da esquerda liga o pedal todo. Vem desligado. Com a chave **SYNC**, o RATE vira figura
(1/1 a 1/16); o footswitch da direita é o TAP.

**TAP global:** o botão TAP no topo (ou o cartão TAP embaixo) marca o andamento usado pelo delay e pelo MOD
com SYNC. Dentro da DAW vale o andamento dela.

No reverb, a chave escolhe **ROOM** (sala curta) ou **CLOUD** (ambiência longa e modulada, para worship).
SHIMMER soma uma oitava acima na cauda e só funciona no CLOUD. No CLOUD a cauda termina sozinha
ao desligar o pedal ou trocar de cena. A cena **AMBIENTE** já usa o CLOUD.
A chave **SWELL** corta o ataque: a cada nota nova, depois que a anterior caiu, o volume sai do zero e sobe, como um pedal de volume.
O knob **RISE** define o tempo de subida (0,1 a 3 s). Só funciona com o pedal de reverb ligado. Deixe um
instante entre as notas; em ligados (hammer-on) o volume não reinicia.

Sugestão de pad: MIX 55, DECAY 75, TONE 50, SHIMMER 35, com o delay em 1/8 pontuada.
O **GAIN** do amp agora e separado do drive: ajusta o volume que entra na captura.

## Presets, cenas e afinador
- **Presets:** toque no nome para escolher, criar ou excluir; setas navegam.
- **Cenas A-E:** ajuste o som e clique em **SALVAR** para gravar na cena atual. Trocar de cena ou preset sem salvar descarta os ajustes.
- **MUTE** corta a saida. **AFINADOR** (botão no rodapé) afina com a saida muda.
- **TAP** marca o tempo do delay.
- Presets ficam em `~/Library/Application Support/Kralinfo/Coroa Amp/Presets`.

## CAB MIX e latencia (merge main + nam-e-ir, 26/12/2026)
O knob **CAB MIX** (na tela da caixa, bloco CAB) mistura o som com/sem caixa; 100 = so caixa.
Uma unica convolucao de caixa fica ativa (IR embutido ou carregado); sem IR, vale a
caixa embutida por filtros. Para tocar com o minimo de atraso: buffer **64** (ou 32,
se nao estalar), sample rate **48000 Hz**, **Direct Monitor desligado** na Scarlett
Solo, fone com fio e apps pesados fechados.

## Controlador MIDI (M-Vave Chocolate)

1. Conecte por USB (ou Bluetooth: app Configuração de Áudio MIDI → Estúdio MIDI → Bluetooth).
2. No app Coroa Amp: **Options → Audio/MIDI Settings** → marque o controlador em **MIDI Inputs**.
3. Clique com o **botão direito** no footswitch, knob, bloco da cadeia, cena, TAP ou MUTE → **MIDI Learn**.
4. Pise no botão do controlador. Pronto.

- Funciona com Program Change, CC e nota. Cada pisada alterna liga/desliga, inclusive com botões que
  mandam só 0, ou que alternam 127 e 0.
- Se não responder como esperado, botão direito → **Como o botão responde**.
- Knobs aceitam pedal de expressão (CC).
- O mapeamento fica salvo no computador e vale para todos os presets.
- Botão **MIDI** no topo: **Salvar em arquivo** (backup, outro computador, um mapa por controlador),
  **Abrir de um arquivo**, ver o que está mapeado, remover um item ou limpar tudo.
- No Logic, o AU agora aparece como efeito controlado por MIDI (*MIDI-controlled Effects*).

**IRs:** a lista do gabinete mostra os embutidos, os arquivos em `assets/local` e os da pasta aberta por
**Abrir a pasta de IRs**.

## Delay

- **Digital:** repetições fiéis, iguais ao que você tocou, caindo só pelo **FEEDBACK**.
- **Analógico:** cada volta fica um pouco mais escura e morna, sumindo aos poucos.
- **Reverse:** repete o trecho de trás para frente; o **TIME** é o tamanho do trecho (até 1,2 s).
- **Multi Head:** cada lado repete numa figura (**L** e **R**, de 1/16 a 1/2). A batida é o knob
  **BEAT** (ou o TAP); com **SYNC** ligado, vale o BPM (TAP ou DAW). Use fone ou saída estéreo para
  ouvir a diferença entre os lados. **PING** cruza as repetições de um lado para o outro.
- **MOD:** chave que balança o tempo, em qualquer um dos três, com o knob **DEPTH**.
- Cada cena guarda esses ajustes, e todos aceitam MIDI Learn.
- Cada tipo de delay guarda os próprios knobs e chaves: ao voltar para ele, está como você deixou.
  O **TIME** é comum a todos, porque é o tempo da música (TAP).

## Trocar de preset ou cena

A cauda do delay e do reverb anterior continua soando até terminar, com os ajustes que tinha, e o som
novo começa limpo.

Depois de mapeado, só um pontinho no botão **MIDI** pisca a cada pisada.

## Reverb

- **ROOM** (sala), **HALL** (grande e escuro, até 22 s), **PLATE** (brilhante e denso, até 12 s) e
  **CLOUD** (ambiência com shimmer, até 24 s). O **DECAY** define o tamanho da cauda.
- **PRE-DELAY** (0 a 200 ms) separa a nota do começo do reverb.
- **FRENTE** abaixa o reverb enquanto você toca; nas pausas a cauda cresce.
- Cada tipo guarda os próprios knobs.

## Delay multi head

As duas cabeças leem a mesma fita: cada uma toca a sua nota de um lado (L e R), e o desenho
das duas se repete no tempo da figura mais longa. Com **PING**, o desenho troca de lado a cada volta.

## Drive

- **BOOST:** só ganho (até +20 dB), para empurrar o amp ou subir o solo.
- **DRIVE:** o drive de antes, sem mudança.
- **DIST:** bem mais ganho, corte duro e graves apertados.
- **FUZZ:** ganho extremo, assimétrico, com os graves abertos.

Cada tipo guarda os próprios knobs.

Com **3X** entra uma terceira cabeça no centro (linha **C**): o triplo estéreo, com uma nota
na esquerda, uma no meio e uma na direita.

## Windows
1. Instale o driver ASIO da sua interface (Ampero Stomp: pagina de downloads da Hotone).
2. Abra `Coroa Amp.exe`, clique em **Options > Audio/MIDI Settings**.
3. Em **Audio device type** escolha **ASIO** e selecione o driver da interface.
4. Desmarque **Mute audio input**.

## Modo Live (pedalboard)
- Botao **LIVE** no topo abre; a chave **LIVE MODE / STUDIO** volta.
- **Clique** no corpo de um pedal, no cabecote ou no gabinete: ele vem para a
  frente com todos os controles (clique fora para sair).
- **Arraste** um pedal para mudar a ordem. A plaquinha **AMP** mostra onde o amp
  entra: pedais a esquerda dela vao antes dele.
- **Remover:** arraste o pedal para cima ou para baixo, ou botao direito >
  Excluir pedal da cadeia. **+ PEDAL** coloca de volta. Vale por preset (clique SALVAR no MENU).
- Footswitch/LED liga e desliga; os knobs pequenos tambem ajustam direto.
- **GATE** (botao) liga/desliga o noise gate; e salvo em cada preset.
- **Cenas no board:** o desenho do controlador de pe vem ligado (chaves 1-4 =
  CLEAN, CRUNCH, SOLO, AMBIENTE; 1+2 = DRIVE; 3+4 = afinador). O botao **BOTOES**
  troca por botoes A-E. Para o pedal fisico comandar, botao direito em cada chave >
  MIDI Learn e pise nela.
