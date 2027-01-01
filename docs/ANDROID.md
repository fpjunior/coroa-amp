# Coroa Amp no Android

App para tablet (Android 7.0 ou mais novo, 32 ou 64 bits). É só o app, sem VST.

## Baixar e instalar

1. No GitHub, abra **Actions → Compilar (Android)** e escolha a execução mais recente do branch.
2. Em **Artifacts**, baixe **CoroaAmp-android** (precisa estar logado) e abra o `.zip`.
3. Passe o `CoroaAmp.apk` para o tablet e toque nele. Autorize "instalar apps desta fonte".
4. Ao abrir, permita o **microfone** (é a entrada de áudio, também usada pela interface USB).

## Primeiro uso

- Ligue a guitarra por uma **interface de áudio USB** (cabo OTG) e use fone ou a saída da interface.
- O app abre **mudo**. Toque em **LIGAR SOM** depois de conectar o fone: com o microfone e o
  alto-falante do próprio tablet dá microfonia.
- **Sua captura e seus IRs não vão no APK.** Copie o `.nam` e os `.wav` para o tablet e use
  **Carregar captura** e o botão de IR do gabinete. O app guarda uma cópia.

## Barra de cima

- **VOLUME** (canto de baixo): 0 dB, no meio, é o nível padrão; vai até +12 dB.
- **AUDIO:** mostra o atraso informado pelo Android, o uso do processador pelo som (CPU) e as falhas
  dos últimos 5 segundos; abre dispositivo, taxa e tamanho do bloco. Bloco menor = menos atraso; se estalar, aumente.
- **MIDI BLUETOOTH:** parear o controlador. Controladores USB entram sozinhos.
- **MAPEAR MIDI:** toque nele e depois no controle que quer ligar ao pedal.
- **TESTE LIMPO:** passa a guitarra direto, sem amp nem efeitos. Serve para descobrir se um estalo vem
  do processamento ou do áudio do aparelho.
- **MODO ECONOMICO:** drive com metade do processamento. Ligue se o som estiver falhando.

## Limites

- Há compatibilidade com interfaces USB que o próprio Android reconhece (padrão "class compliant").
  Nem toda interface funciona, e o atraso varia de um tablet para outro.
- A captura NAM é a parte mais pesada. Se falhar, teste uma captura "lite"/"nano" ou um dos
  amps do próprio plugin (Top Boost, Clean Boutique, Brit Chime).
- O APK é assinado com uma chave guardada no cache do GitHub. Se o cache expirar (7 dias sem
  uso), a próxima versão só instala depois de desinstalar a anterior, o que apaga presets e
  arquivos importados.

## Latência

- **Não use fone nem caixa Bluetooth:** somam de 100 a 300 ms. Use fio, de preferência na interface.
- No botão **AUDIO**, escolha o menor bloco que não estale.
- Feche os outros apps e desligue a economia de bateria.
- Alguns tablets não conseguem atraso baixo, com qualquer app.

## Presets dentro do app

No Mac, dentro da pasta do projeto:

```
git pull
cp ~/Library/Application\ Support/Kralinfo/Coroa\ Amp/Presets/*.coroa assets/presets/
git add assets/presets
git commit -m "meus presets"
git push
```

O GitHub gera um APK novo já com eles. Também dá para trazer um `.coroa` pelo menu de presets,
em **Importar preset...**.

Os presets guardam só os ajustes. A captura e os IRs que eles usam precisam ser importados no
tablet; o app acha cada um pelo nome do arquivo (importe e abra o preset de novo).

## Falhas (estalos)

Se **falhas** aparecer com frequência no botão AUDIO:

1. Aumente o bloco (384, 480...).
2. Se **CPU** estiver acima de 70%, a captura é pesada demais para o tablet: teste uma captura
   "lite"/"feather"/"nano" ou um dos amps do plugin (Top Boost, Clean Boutique, Brit Chime).

## Processador no limite (estalos com preset)
- **MODO ECONOMICO** (ligado por padrao no tablet) usa a versao leve das capturas
  que trazem dois tamanhos (as "A2" da Tone3000). Compare o timbre desligando.
- Pedal desligado quase nao gasta processador; nao precisa tirar da cadeia.
