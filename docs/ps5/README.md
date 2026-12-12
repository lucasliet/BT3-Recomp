# BT3-Recomp no PS5

Port do *Dragon Ball Z: Budokai Tenkaichi 3 Recompiled* para PS5 com jailbreak, como title nativo
(`eboot.bin`), reaproveitando a camada PS5 do [BattleShip-Remix](https://github.com/lucasliet/BattleShip-remix).

Este repositório partiu do [z3xox/BT3-Recomp](https://github.com/z3xox/BT3-Recomp) no commit `e22a34b`
(2026-10-01). Ele é só o ponto de partida: não há plano de manter sincronia com o upstream nem de
mandar PRs para lá.

## Documentos

- [plano-viabilidade.md](plano-viabilidade.md): análise de viabilidade, o que aproveita do BattleShip,
  o que falta construir, fases e riscos. Escrito antes da decisão acima, então a mitigação
  "propor o target PS5 upstream" da tabela de riscos não vale mais: as mudanças continuam
  isoladas em arquivos `ps5_*`, mas ficam aqui.
- [plano-console.md](plano-console.md): **comece por aqui.** Estado atual, como montar e instalar o
  title, o roteiro do primeiro boot no console, próximos passos e estimativa refeita.
- [CHECKLIST.md](CHECKLIST.md): passos das fases 0 e 1 (fechadas).
- [fase1-resultado.md](fase1-resultado.md): o que o spike sem a ISO encontrou e corrigiu.

## O que já está no repositório

| Caminho | O que é | Origem |
|---|---|---|
| `cmake/toolchains/PS5.cmake` | Toolchain CMake (`CMAKE_SYSTEM_NAME PS5`, clang 18 do SDK, link relocável) | BattleShip-Remix, sem mudança de lógica |
| `cmake/platforms/Platform/PS5.cmake` | Regras da plataforma: executável vira um `.o` relocável | BattleShip-Remix, igual |
| `cmake/ps5/PS5Options.cmake` | Desliga no PS5: recompiler e analyzer (ferramentas de host), sccache, paraLLEl-GS, seamvk, FFmpeg, instalador libarchive, probes | Novo |
| `cmake/ps5/PS5Runtime.cmake` | Compila os shims PS5, lista os `--wrap`, o title ID provisório e o alvo `ps2x_ps5_title` | Novo |
| `scripts/ps5/setup-toolchain.sh`, `packages.lock` | Baixa SDK v0.42, LLVM 18.1.8 e os repositórios fixados em `.toolchain/ps5` | BattleShip-Remix, igual |
| `scripts/ps5/build-gl-sdk.sh` | Compila o ps5-opengl (Mesa) e o SDL2 do PS5 | BattleShip-Remix, igual |
| `scripts/ps5/build-mpeg2-sdk.sh` | Compila o FFmpeg mínimo para a abertura MPEG-2 no PS5 | Novo |
| `scripts/ps5/ps5-clang`, `ps5-clang++` | Wrappers do compilador; acham `.toolchain/ps5` sozinhos | BattleShip-Remix, adaptados |
| `scripts/ps5/native-app-stage.sh` | Transforma o `.o` em pasta de title (`eboot.bin`, `sce_sys`); gera os stubs de init de `thread_local` e preserva a `data/` | BattleShip-Remix, adaptado |
| `scripts/ps5/stage-game-data.sh` | Põe o `SLUS_216.78` e a ISO do usuário na pasta do title montado | Novo |
| `scripts/ps5/title/` | `param.json` do title e o gerador do `icon0.png` | Novo |
| `scripts/ps5/deploy.sh`, `fetch-log.sh` | Envio por FTP + rescan do ShadowMountPlus, leitura de logs | BattleShip-Remix, igual |
| `scripts/ps5/configure.sh` | Configura a árvore para o PS5 | Novo |
| `ps2xRuntime/src/platform/ps5/` | Shims: caminhos (`lstat`/`getcwd`/`realpath`), listagem sem `opendir`, pilha mínima de thread, heap do ps5-opengl, libc faltante, trace de boot, troca de contexto x86-64 em asm, ambiente de boot (`ps5_boot_env.c`) e log em arquivo (`ps5_log.c`) | BattleShip-Remix (MIT), adaptados; os dois últimos são novos |

Opção nova no desktop: `PS2X_ENABLE_FFMPEG` (padrão `ON`, nada muda no build de PC). Com `OFF`, o alvo
`ffmpeg` fica vazio e define `PS2X_NO_FFMPEG`, que os três arquivos que usam FFmpeg respeitam.

## Estado

O title nativo abre menus e lutas, com áudio e DualSense. O alvo `ps2x_ps5_title`
monta `dist/ps5/PPSA91678`, com o executável, os metadados e o ícone de 512×512.
A luta mais recente medida no console ficou em aproximadamente 46–54 fps; esse desempenho foi
aceito para a versão atual. A investigação do carregamento intermitente está em
[plano-console.md](plano-console.md).

## Instalação no console

Use um PS5 com jailbreak, FTP e ShadowMountPlus, além de um PC Linux x86-64 com as dependências
do [toolchain](#pré-requisitos-do-toolchain) e as dependências de build de PC em
[`games/bt3/README.md`](../../games/bt3/README.md). É necessária sua própria ISO americana
**SLUS-21678**. Ela pode estar em qualquer caminho acessível no PC: informe esse caminho nos
comandos abaixo. O repositório e as releases não incluem dados do jogo.

Na raiz do repositório, gere o código do jogo e prepare os SDKs:

```sh
uv run --no-project python games/bt3/setup.py /caminho/bt3-usa.iso --gen-only
scripts/ps5/setup-toolchain.sh
scripts/ps5/build-gl-sdk.sh
bash scripts/ps5/build-mpeg2-sdk.sh
```

Deixe o BT3 fechado completamente no console e confirme que o FTP e o ShadowMountPlus estão ativos.
Compile o title, prepare os dados e envie:

```sh
scripts/ps5/configure.sh
cmake --build build-ps5 --target ps2x_ps5_title -j 16
scripts/ps5/stage-game-data.sh /caminho/bt3-usa.iso
scripts/ps5/deploy.sh <ip-do-ps5> dist/ps5/PPSA91678
```

O envio termina com um pedido de rescan ao ShadowMountPlus. Aguarde o rescan e abra
**BT3 Recomp** na seção de jogos. Se o console recusar a abertura
logo após uma atualização, confirme o rescan antes de reinstalar: um `eboot.bin` presente
via FTP não comprova que o launcher já releu o title.

O title fica em `/data/homebrew/PPSA91678/`, com a ISO em `data/game.iso`, o ELF em
`data/SLUS_216.78` e o overlay em `data/BIN/DBZP.BIN`. O executável e esses arquivos contêm
conteúdo do seu disco: não os publique nem compartilhe.

Para atualizar só o executável de uma instalação existente, use
`scripts/ps5/deploy.sh --eboot-only <ip-do-ps5> dist/ps5/PPSA91678`. O script envia o
arquivo temporário antes da troca e solicita o mesmo rescan, sem reenviar a ISO.

No PS5 o title boota o jogo direto (sem o front-end), numa janela fixa de 1920x1080, e grava
`boot.txt` e `logs/bt3.log` na própria pasta. A abertura usa o decodificador MPEG-2 do SDK preparado acima.
O memory card fica em `savedata/` na pasta do title; preserve essa pasta ao reinstalar. Salvar,
fechar o jogo e carregar depois foi confirmado no console. O touchpad funciona como Select;
touchpad + Options abre e fecha o painel de configuração. Use o direcional para navegar,
X para selecionar e círculo para sair da edição. Se o jogo ficar pausado, escolha **Continue Battle**.

Para reproduzir a configuração testada, use estas linhas em
`/data/homebrew/PPSA91678/ps2x_env.txt` e reinicie o jogo. A primeira altera o comportamento
do áudio. As demais desativam diagnósticos que o runtime pode habilitar por padrão.
Deixe `PS2X_MCLOG` vazio: até o valor `0` ativa esse log.

```text
PS2X_BT3_SNDACK=0
PS2X_PROFILE=0
PS2X_MCLOG=
PS2X_SCHED_DEBUG=0
PS2X_FRAMEPROF=0
PS2X_GIFLOCKSTAT=0
```

Há relatos de travamentos intermitentes no boot ou no carregamento e de uma sessão sem música;
as causas ainda estão em investigação. Se acontecer, preserve `logs/bt3.log` antes de iniciar
outra sessão; use `scripts/ps5/fetch-log.sh <ip-do-ps5> /data/homebrew/PPSA91678/logs/bt3.log`
para buscá-lo.

Para testar no PC o que o console usa:

- `scripts/ps5/test-fiber-asm.sh`: as fibers em asm, isoladas.
- Uma árvore Linux com `-DPS2X_ENABLE_FFMPEG=OFF -DPS2X_FIBER_FORCE_ASM=ON
  -DPS2X_ENABLE_FRONTEND_ARCHIVE=OFF -DPS2X_DISABLE_SEAMVK=ON` roda o jogo na configuração do PS5.
  Com `SDL_VIDEODRIVER=offscreen` ela roda sem abrir janela.

Não vieram do BattleShip os shims que dependem do código do Remix (HTTP/updater, extração de assets
pelo Torch, botão de menu, notificações). O title não tem job de CI: o build precisa da ISO, então fica local.
O workflow de release (`.github/workflows/release.yml`) só compila o `ps2_runtime` para o PS5, com o
toolchain em cache como no BattleShip-Remix, para que uma tag que quebra o build do console não vire release.

## Conteúdo do jogo

A ISO, o `SLUS_216.78`, o `DBZP.BIN`, a `data/` extraída e o código gerado (`games/bt3/work/`)
estão no `.gitignore` e nunca entram no repositório. O mesmo vale para `.toolchain/`, `build-ps5/`
e `dist/`.

## Pré-requisitos do toolchain

Host Linux x86-64 com `git`, `curl`, `unzip`, `xz`, `make`, `cmake` (3.20+), `ninja` e
[`uv`](https://docs.astral.sh/uv/) (o `setup-toolchain.sh` lê o `packages.lock` e cria o venv com ele).
Nada é instalado no sistema: tudo vai para `.toolchain/ps5`.
