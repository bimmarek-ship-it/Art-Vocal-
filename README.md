# Art Vocal (VST3 + Standalone, Windows)

Plugin que pega uma voz principal e gera varias camadas de backing vocal (coro).

## Como funciona
1. Arraste a voz (wav/aif/flac/ogg/mp3, ate 60 s) para a janela ou use **Load vocal...**
2. O plugin gera 9 camadas: Main, Unison L, Unison R, Octave Up, Octave Down, Third Up, Third Down, Fifth Up, Fifth Down
   As terças e quintas **seguem a melodia dentro da tonalidade**: o plugin detecta a nota cantada (YIN) e a tonalidade
   (Auto) ou usa a que voce escolher em **Key / Scale**. Trocar a tonalidade re-renderiza as camadas.
3. **Play all** toca tudo; cada camada tem **Play** (solo) e **M** (mute)
4. **Gain** controla o volume de reproducao; **Lo-Cut / Brightness / Reverb** sao gravados nos stems
5. **Drag Stems** arrasta os WAVs (24-bit) direto para as trilhas da DAW

## Compilar no Windows
Requisitos: Visual Studio 2022 (carga de trabalho "Desenvolvimento para desktop com C++"), CMake 3.22+ e Git.

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

O plugin sai em `build\ArtVocal_artefacts\Release\VST3\Art Vocal.vst3` e o programa standalone em
`build\ArtVocal_artefacts\Release\Standalone\Art Vocal.exe` (abre a interface sem precisar de DAW; escolha a saida de audio em Options).
Copie a pasta/arquivo para `C:\Program Files\Common Files\VST3\` (precisa de administrador) e reescaneie os plugins na DAW.

A primeira configuracao baixa o JUCE (precisa de internet).

## Estrutura
- `Source/Dsp.h`            DSP puro: pitch shift (WSOLA), correcao de formantes (LPC), deteccao de nota (YIN) e tonalidade, harmonias
- `Source/ChoirEngine.*`    monta cada camada: detune, atraso, pan, ganho
- `Source/PostFX.h`         Lo-Cut, Brightness (high shelf), Reverb
- `Source/PluginProcessor.*` parametros, reproducao, renderizacao em thread de fundo, exportacao
- `Source/PluginEditor.*`   interface

## Limitacoes conhecidas
- A correcao de formantes (LPC) reduz o efeito "esquilo/gigante", mas nao e perfeita: em transposicoes grandes ainda pode soar um pouco artificial. A chave **Preserve formants** liga/desliga (desligar acelera a geracao).
- A deteccao de nota funciona para voz solo (monofonica); vozes muito ruidosas ou com reverb pesado podem errar a harmonia. Se a tonalidade Auto errar, escolha Key/Scale manualmente.
- Oitavas e unissonos continuam fixos (nao dependem da tonalidade).
- JUCE e licenciado em AGPLv3 ou licenca comercial: para distribuir o plugin, confira a licenca.

## Compilar online (GitHub Actions)
O arquivo `.github/workflows/build.yml` compila no Windows na nuvem. Suba o projeto para um repositorio no GitHub;
em **Actions** o build roda sozinho a cada push (ou use "Run workflow"). Ao terminar, baixe o artefato
**ArtVocal-VST3-Windows** (zip com `Art Vocal.vst3`).

## Compilar online (AppVeyor)
O arquivo `appveyor.yml` faz o mesmo no AppVeyor (imagem Visual Studio 2022). Conecte o repositorio do GitHub em
appveyor.com, rode um build e baixe o artefato **ArtVocal-VST3-Windows** na aba Artifacts.
Obs.: o plano gratis do AppVeyor cobre repositorios publicos; privados exigem plano pago/teste.

## Instalador
O script do instalador esta em `installer/ArtVocal.iss` (Inno Setup), mas esta DESATIVADO no build por enquanto. Para gerar, rode o ISCC nele depois do build; ele produz `ArtVocal-Setup.exe`. Ele copia o plugin para
`C:\Program Files\Common Files\VST3\Art Vocal.vst3` (pede administrador). Baixe o artefato **ArtVocal-Installer**.
O runtime do Visual C++ vai embutido no plugin, entao nao precisa instalar o VC++ Redistributable.

## ASIO / ASIO4ALL (somente Standalone)
- **No VST3 nao precisa fazer nada**: quem escolhe o driver de audio e a DAW (ASIO4ALL, placa, etc.).
- No **Standalone**, o ASIO precisa do ASIO SDK da Steinberg, que tem licenca propria e **nao pode ser colocado neste
  repositorio**. Baixe em steinberg.net/asiosdk (confira os termos) e compile apontando a pasta:
  `cmake -B build -G "Visual Studio 17 2022" -A x64 -DARTVOCAL_ASIO_SDK_DIR="C:/caminho/asiosdk"`
  (a pasta que contem `common/iasiodrv.h`).
- No GitHub Actions: cadastre o secret `ASIO_SDK_URL` (link privado para o seu zip do SDK) e o build habilita o ASIO sozinho.
- Com ASIO habilitado e o ASIO4ALL instalado, abra o standalone, clique em **Options -> Audio/MIDI Settings** e
  escolha o tipo de dispositivo **ASIO** e o driver **ASIO4ALL v2**.
- Sem o SDK, o standalone usa Windows Audio (WASAPI) / DirectSound normalmente.
