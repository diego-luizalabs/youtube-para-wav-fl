# YouTube para WAV (plugin para FL Studio no Mac)

Você cola um link do YouTube, clica em **Converter**, e o plugin baixa o áudio, gera um WAV
e mostra uma área para você **arrastar o arquivo direto para o projeto** (Playlist ou Channel Rack).

- Formatos: **VST3** e **AU**, mais um app separado (Standalone) para testar sem o FL.
- Os WAVs ficam em `~/Music/YouTube para FL`. **Não apague essa pasta:** o projeto do FL aponta para esses arquivos.
- Por baixo ele usa o `yt-dlp` (pega o áudio) e o `ffmpeg` (gera o WAV), instalados pelo Homebrew.

## 1. Instalar o que falta (uma vez só)

No Terminal do Mac:

```bash
xcode-select --install            # compiladores da Apple (se ainda não tiver)
brew install cmake yt-dlp ffmpeg deno
```

O `deno` é usado pelo yt-dlp para conseguir ler o YouTube.

## 2. Compilar

Na pasta do projeto:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 8
```

A primeira vez demora alguns minutos, porque baixa o JUCE (biblioteca para fazer plugins).
No fim, o plugin é copiado sozinho para:

- `~/Library/Audio/Plug-Ins/VST3/YouTube para WAV.vst3`
- `~/Library/Audio/Plug-Ins/Components/YouTube para WAV.component`

## 3. Usar no FL Studio

1. Abra o FL Studio, vá em **Options → Manage plugins** e clique em **Find more plugins**.
2. O plugin é um **efeito**: abra o Mixer, escolha um canal (pode ser o Master), clique num slot vazio e escolha **YouTube para WAV**.
3. Cole o link (Cmd+V ou botão **Colar**) e clique em **Converter**.
4. Quando aparecer "Pronto!", arraste a área laranja para a Playlist ou o Channel Rack.

O áudio que passa pelo canal não é alterado.

## Se der erro

| Mensagem | O que fazer |
|---|---|
| Falta o yt-dlp ou o ffmpeg | `brew install yt-dlp ffmpeg deno` |
| Erro vindo do YouTube ("Sign in", "Requested format", etc.) | `brew upgrade yt-dlp` (o YouTube muda direto) |
| O FL não acha o plugin | Rode de novo **Find more plugins**; confira as pastas do passo 2 |
| Testar sem o FL | Abra `build/YouTubeParaWav_artefacts/Release/Standalone/YouTube para WAV.app` |

## Atualizar o plugin depois de mudar o código

```bash
cmake --build build --config Release -j 8
```

Depois feche e abra o FL.

## Observações

- Só aceita links `youtube.com`, `youtu.be` e `music.youtube.com`, um vídeo por vez (playlist não).
- Baixar do YouTube vai contra os termos do site. Use para samples livres, conteúdo seu ou Creative Commons.
  Música com direitos autorais num projeto publicado pode gerar strike.
- O JUCE é gratuito para uso pessoal (licença AGPLv3); para vender o plugin, precisaria da licença paga.
