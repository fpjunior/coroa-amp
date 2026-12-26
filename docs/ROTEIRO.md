# Roteiro — Coroa Amp

## Visão
Plugin de guitarra (VST3/AU) com os timbres do Júnior Coroa: presets prontos para culto
(clean com ambiência, drive leve para louvor, lead para solo) e captura dos equipamentos dele.

## Fases
1. **Protótipo** — JUCE, ganho entrada/saída, interface simples. Compila e abre no Reaper/Logic.
2. **Cadeia de efeitos** — drive (waveshaper), EQ de 3 bandas, delay e reverb básicos.
3. **Captura de timbre** — estudar Neural Amp Modeler (aberto) para capturar a pedaleira/amps do Fernando; IR de caixa.
4. **Presets gospel** — banco de presets por momento do culto (abertura, adoração, ministração, solo).
5. **Produto** — visual final, ativação por chave, página de vendas Kralinfo, preço de lançamento.
6. **Lançamento** — comunidade gospel, Instagram @fernandopedrojr, vídeo demo tocando ao vivo.

## Referências de mercado
- Kiln (Bruno Cordeiro): vitalício R$ 299,99 — prova de mercado pagante no Brasil.
- Neural Amp Modeler: tecnologia aberta de captura.
- JUCE 8: framework C++ para VST3/AU/Standalone.

## Interface v2 (25/12/2026)
Janela 1180x720 redimensionavel: cadeia de sinal clicavel no topo
(IN -> DRIVE -> AMP/EQ -> DELAY -> REVERB -> OUT, pedais ligam/desligam),
amplificador desenhado em vetor no centro (GAIN/BASS/MID/TREBLE/PRESENCE/MASTER),
cenas A-E embaixo (CLEAN/CRUNCH/DRIVE/AMBIENTE/SOLO), medidores IN/OUT no topo.
Identidade propria verde escuro/dourado; nao copiar arte de plugins comerciais.

## Proximas fases da interface
- Arrastar para reordenar os blocos da cadeia de sinal.
- Afinador embutido (com mute).
- ~~IR de caixa como bloco CAB~~ FEITO (25/12/2026): convolucao de latencia zero, IR sintetico padrao gerado em codigo (placeholder), carregar .wav proprio pela interface, CAB MIX. Proximo: IR real capturado da caixa/pedaleira do Fernando ou licenciado.
- Captura neural NAM dos timbres do Fernando como bloco AMP alternativo.
- Presets salvos pelo usuario e tap tempo do delay.
