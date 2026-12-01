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
- [CHECKLIST.md](CHECKLIST.md): passos das fases 0 e 1.
- [fase1-resultado.md](fase1-resultado.md): o que o spike sem a ISO encontrou e corrigiu.

## O que já está no repositório

| Caminho | O que é | Origem |
|---|---|---|
| `cmake/toolchains/PS5.cmake` | Toolchain CMake (`CMAKE_SYSTEM_NAME PS5`, clang 18 do SDK, link relocável) | BattleShip-Remix, sem mudança de lógica |
| `cmake/platforms/Platform/PS5.cmake` | Regras da plataforma: executável vira um `.o` relocável | BattleShip-Remix, igual |
| `cmake/ps5/PS5Options.cmake` | Desliga no PS5: recompiler e analyzer (ferramentas de host), sccache, paraLLEl-GS, seamvk, FFmpeg, instalador libarchive, probes | Novo |
| `cmake/ps5/PS5Runtime.cmake` | Compila os shims PS5 no `ps2_runtime`, lista os `--wrap` e o title ID provisório | Novo |
| `scripts/ps5/setup-toolchain.sh`, `packages.lock` | Baixa SDK v0.42, LLVM 18.1.8 e os repositórios fixados em `.toolchain/ps5` | BattleShip-Remix, igual |
| `scripts/ps5/build-gl-sdk.sh` | Compila o ps5-opengl (Mesa) e o SDL2 do PS5 | BattleShip-Remix, igual |
| `scripts/ps5/ps5-clang`, `ps5-clang++` | Wrappers do compilador | BattleShip-Remix, só comentários |
| `scripts/ps5/native-app-stage.sh` | Transforma o `.o` em pasta de title (`eboot.bin`, `sce_sys`) | BattleShip-Remix, só comentários |
| `scripts/ps5/deploy.sh`, `fetch-log.sh` | Envio por FTP + rescan do ShadowMountPlus, leitura de logs | BattleShip-Remix, igual |
| `scripts/ps5/configure.sh` | Configura a árvore para o PS5 (spike da fase 1) | Novo |
| `ps2xRuntime/src/platform/ps5/` | Shims: caminhos (`lstat`/`getcwd`/`realpath`), listagem sem `opendir`, pilha mínima de thread, heap do ps5-opengl, libc faltante, trace de boot, troca de contexto x86-64 em asm | BattleShip-Remix (MIT), adaptados |

Opção nova no desktop: `PS2X_ENABLE_FFMPEG` (padrão `ON`, nada muda no build de PC). Com `OFF`, o alvo
`ffmpeg` fica vazio e define `PS2X_NO_FFMPEG`, que os três arquivos que usam FFmpeg respeitam.

## Estado

A fase 1 sem a ISO está em [fase1-resultado.md](fase1-resultado.md): o `ps2_runtime` compila para o
PS5, com fibers em asm, listagem de pastas sem `opendir`, FFmpeg, netplay e mods desligados.

Para testar as fibers asm no PC: `scripts/ps5/test-fiber-asm.sh` (host x86-64).

Ainda falta:

- **Código do jogo:** gerar `games/bt3/work/` com a ISO e compilar o `ps2EntryRunner` para o PS5.
- **ps5-opengl de verdade:** `scripts/ps5/build-gl-sdk.sh` na sua máquina.
- **Alvo de staging do title** (`eboot.bin`): depende de o runner linkar. Os scripts e o title ID
  provisório (`PPSA99265`) já estão no lugar.
- **Shims só do Smash:** HTTP/updater, extração de assets pelo Torch, botão de menu, notificações e
  trace de crash do BattleShip não vieram, porque dependem do código do Remix.
- **CI:** sem job de build PS5; o build precisa da ISO, então fica local.

## Conteúdo do jogo

A ISO, o `SLUS_216.78`, o `DBZP.BIN`, a `data/` extraída e o código gerado (`games/bt3/work/`)
estão no `.gitignore` e nunca entram no repositório. O mesmo vale para `.toolchain/`, `build-ps5/`
e `dist/`.

## Pré-requisitos do toolchain

Host Linux x86-64 com `git`, `curl`, `unzip`, `xz`, `make`, `cmake` (3.20+), `ninja` e
[`uv`](https://docs.astral.sh/uv/) (o `setup-toolchain.sh` lê o `packages.lock` e cria o venv com ele).
Nada é instalado no sistema: tudo vai para `.toolchain/ps5`.
