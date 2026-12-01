# Port do Budokai Tenkaichi 3 Recompiled para PS5: plano de viabilidade

Data: 2026-12-01
Escopo: avaliar se dá para levar o BT3-Recomp (recompilação estática de *Dragon Ball Z: Budokai Tenkaichi 3*) para o PS5 com jailbreak, reaproveitando a camada PS5 do BattleShip-Remix.

## Veredito

**Viável, com risco médio.**

- A camada de plataforma PS5 do BattleShip-Remix (toolchain, OpenGL, SDL2, empacotamento, shims de libc) aproveita quase inteira, porque é a mesma pilha que o BT3-Recomp usa no desktop: SDL2 + OpenGL 3.3.
- O PS5 é x86-64, então o código gerado e os kernels SSE do BT3-Recomp compilam como no PC.
- Os riscos estão em dois lugares: o BT3-Recomp ainda é alpha e está trocando o renderer agora, e o replay do GS faz dezenas de milhares de chamadas GL por segundo sobre um driver OpenGL experimental (Mesa) no PS5.
- O passo que decide o resto é um spike de uma semana: compilar o runtime com o toolchain do PS5 e listar o que quebra.

## Uma correção sobre a base do Smash Remix

O BattleShip-Remix **não usa o N64Recomp**. Ele é a decomp do SSB64 (`ssb-decomp-re`) rodando sobre libultraship (render, áudio, input) e Torch (extração de assets). Os fixes de PS5 seguem o mesmo caminho do PS5_Ghostship, que também é libultraship (o próprio `docs/remix/build_and_roms.md` cita o PS5_Ghostship como referência para os shims de caminho).

Isso é bom para o BT3: o que se reaproveita é a camada de plataforma, que não depende de a origem ser N64 ou PS2.

## 1. O que existe hoje do Tenkaichi 3

### BT3-Recomp (z3xox)

| Item | Valor |
|---|---|
| Repositório | github.com/z3xox/BT3-Recomp |
| Base | Fork do PS2Recomp (ran-j) |
| Licença | GPL-3.0 |
| Versão do jogo | Só USA, SLUS-21678 (os mapas de função são do executável USA) |
| Início | Julho de 2026 |
| Último commit lido | `e22a34b`, 2026-10-01 |
| Plataformas oficiais | Windows, Linux, macOS (experimental) |
| Maturidade | Alpha, jogável |

**Estado declarado no README:**

- Boota pelos logos e pela tela de título, menus funcionam, lutas renderizam no caminho de GPU perto dos 30 fps do motor.
- Problemas conhecidos: triângulos texturizados soltos nas arenas (render-to-texture), diferenças no blending de sombras, glitches em texturas de cenário, flip ocasional de pose no carregamento de ki, FMVs puladas.

### Como funciona por dentro

- **Recompilação:** o código MIPS do executável e do overlay `DBZP.BIN` vira ~7.800 arquivos C++ **no build**, a partir da ISO do usuário. O binário final carrega esse código traduzido; os releases de PC deles seguem esse modelo.
- **Sem JIT:** funções sem versão recompilada caem num interpretador (`ps2_interp.cpp`). O VU1 roda em kernels SSE pré-gerados (`vu1_jit_gen.inc` via `gen_vu1.py`, apesar do nome é AOT), com interpretador de fallback. Não encontrei uso de memória executável nem de subprocesso no runtime.
- **Fibers:** `ps2_fiber.cpp` usa `ucontext` (`makecontext`/`swapcontext`) em Linux/macOS e Fibers no Windows.
- **IOP e áudio:** HLE dos módulos IOP (libsd, sdrdrv, modhsyn recompilados), saída de áudio por SDL2.
- **Renderer padrão:** emulação do GS com replay em OpenGL 3.3 por um raylib vendorizado (`third_party/bt3gl`), configurado com `PLATFORM_DESKTOP_SDL` e `GRAPHICS_API_OPENGL_33`. Janela, contexto GL e input vêm do SDL2.
- **Outros renderers:** paraLLEl-GS (Vulkan compute) vem desligado por padrão (`PS2X_DISABLE_PGS=ON`); há um renderer nativo em Vulkan em construção ("engine seam", `seamvk`), e um caminho D3D11 no Windows.
- **Front-end:** ImGui sobre SDL2, com instalador que extrai os arquivos da ISO via libarchive.
- **Extras:** texture packs, widescreen, mods, RetroAchievements (rcheevos), netplay, FFmpeg para override de FMV.

### Requisitos e gargalo (docs do próprio projeto)

- **CPU-bound.** Mínimo prático 4 núcleos / 8 threads. Em 2c/4t roda a 15 a 18 fps com stutter, e o modo "2-core" foi descartado (`docs/LOWCORE-2C-TESTS.md`).
- Threads principais medidas numa luta: GameThread (EE) ~30% de um núcleo, GsThread ~25%, KickWorker (VU1) ~20% (`docs/NATIVE-RENDER-SEAM.md`).
- No Windows, o replay GL do GS fazia ~46 a 56 mil chamadas GL por segundo numa luta (`docs/BOTTLENECK-INVESTIGATION.md`). O gargalo encontrado lá foi um microprograma de VU1 que caía no interpretador, não o render.
- RAM: 8 GB no mínimo (com iGPU), 16 GB recomendado com texture pack.

## 2. A camada PS5 do BattleShip-Remix

| Peça | O que é |
|---|---|
| SDK | ps5-payload-sdk v0.42 |
| Compilador | LLVM/Clang 18.1.8, wrappers `scripts/ps5/ps5-clang{,++}` |
| Gráficos | ps5-opengl (mihawk-99): Mesa/Gallium, OpenGL 4.6 Core, EGL, passa a CTS do GL 4.6 num PS5 |
| SDL | SDL2 do ps5-payload-dev, com bridge do ps5-opengl |
| Empacotamento | `ps5-native-app-boilerplate` (seu fork), title `PPSA99264`, `eboot.bin` + `sce_sys/` |
| Toolchain CMake | `cmake/toolchains/PS5.cmake`, `CMAKE_SYSTEM_NAME PS5`, link relocável com `ld.lld -r` |
| Libs do sistema | ScePad, SceUserService, SceSystemService, SceAudioOut, SceVideoOut, SceHttp, SceSsl, SceNet |
| Deploy e logs | `scripts/ps5/deploy.sh` (FTP + rescan), `fetch-log.sh` |
| CI | job `build-ps5` em `release-remix.yml` |

### Shims e lições já resolvidas

| Restrição no PS5 | Solução no BattleShip-Remix |
|---|---|
| `opendir` em `/app0` falha | Busca por nome, filelists geradas no build, `open` + `getdents` (`ps5_dir_list.cpp`) |
| `lstat`, `getcwd`, `realpath` dão EPERM | `ps5_path_shims.c`, com `--wrap` no link |
| `std::locale` nomeado dá SIGBUS | `std::locale::classic()` no yaml-cpp |
| Pilha padrão de thread pequena demais | `ps5_thread_stack.c`, `--wrap=pthread_create` com mínimo de 2 MB |
| Heap padrão do ps5-opengl é 128 MB | `ps5_heap_size.c`, 1,5 GB tirados da memória direta |
| Escrita em disco custa dezenas de ms | Logs em buffer, nível de log mais alto |
| Botão Create abre o menu do sistema | L3+R3 ou touchpad abre o menu do port |
| Sem JIT | `DISABLE_SCRIPTING` forçado |
| Corrotinas | `port/coroutine_x86_64.S`, implementação própria em asm |

## 3. Comparação: o que aproveita e o que falta

### A favor (mais fácil que parece)

- **Mesma arquitetura do PC.** PS5 é x86-64 Zen 2, little-endian, ponteiros de 64 bits, com SSE4.1 e AVX2. Os ~7.800 arquivos gerados, as macros do runtime e os kernels SSE do VU1 compilam como no PC. Num port para ARM isso seria o maior trabalho.
- **Mesma pilha gráfica.** O BT3 desktop já é SDL2 + OpenGL 3.3 via raylib `PLATFORM_DESKTOP_SDL`. O ps5-opengl roda código GL 3.3 sem mudança (os exemplos de ImGui e Sokol usam backends GL 3.3 upstream).
- **Sem JIT nem subprocesso.** O runtime já é AOT com interpretador de fallback, o que casa com as restrições do title nativo.
- **Front-end ImGui sobre SDL2.** O ps5-opengl tem exemplo de ImGui sem modificação.

### Contra (o que é diferente do Smash)

- **O build precisa da ISO.** A geração de código lê o executável do jogo, então o build (local ou CI) precisa da ISO, e o `eboot.bin` sai com o código traduzido dentro. No Smash, o código era a decomp limpa e só os assets vinham da ROM do usuário, extraídos no console pelo Torch. Aqui não existe um "pacote sem jogo".
- **Upstream em alpha e em movimento.** Remoção do raylib do caminho de vídeo, renderer nativo em Vulkan e D3D11 estão em andamento.
- **Carga de CPU maior.** O Smash roda código nativo da decomp; o BT3 ainda emula GS, VIF e VU1 em parte, e precisa de 4c/8t.
- **Volume de chamadas GL.** O replay do GS é muito mais "falante" que o Fast3D do libultraship.

### O que construir

| Item | Trabalho |
|---|---|
| Plataforma PS5 no CMake do BT3 | Toolchain do BattleShip, `CMAKE_SYSTEM_NAME PS5`, staging do title |
| Fibers | Trocar `ucontext` pela corrotina em asm do BattleShip, ou confirmar se a libc do SDK tem `ucontext` funcional |
| Desligar o que não cabe | paraLLEl-GS, `seamvk`, D3D11, evdev, achievements, FFmpeg e, no começo, netplay |
| Caminhos e diretórios | Reaplicar os shims (`opendir`, `lstat`, `realpath`) ao `resolvePs2HostPath` e aos resolvers de AFS/IRX; o runtime usa `std::filesystem`/`opendir` em centenas de pontos |
| Threads | Wrap de `pthread_create` com pilha mínima; revisar pools (raster, decode, texture pack) |
| Input | DualSense via SDL2 do PS5 (ScePad); mapear no `pad_config` |
| Áudio | Saída SDL2 sobre SceAudioOut |
| Instalação | Opção A: data/ já extraída no PC e copiada por FTP. Opção B: instalador do front-end rodando no console com libarchive. Começar pela A |
| Dados graváveis | Saves (memory card), `settings.toml` e logs na pasta do title, com escrita em buffer |
| Empacotamento e CI | Novo title ID, `param.json`, arte, job de build com a ISO fornecida localmente |

## 4. Plano por fases

Estimativas minhas, em ritmo de projeto pessoal. Elas são inferência, não medição.

### Fase 0: preparação (1 a 2 dias)

- Clonar o BT3-Recomp e fixar um commit.
- Gerar o código no Linux com a ISO USA (`games/bt3/setup.py`) e confirmar que o build de PC roda no seu desktop.
- **Saída:** árvore `games/bt3/work/` gerada, build Linux jogável.

### Fase 1: spike de compilação (~1 semana)

- Configurar o `ps2xRuntime` com o toolchain do PS5 (sem o código do jogo primeiro, depois com ele).
- Listar o que falta na libc do SDK: `ucontext`, `mmap` com guard page, `std::filesystem`, sockets, `/proc/self/exe`, timers.
- **Saída:** lista dos símbolos e APIs que quebram, com uma estimativa refeita a partir dela. **Esta fase decide se o resto continua.**

### Fase 2: boot (2 a 4 semanas)

- Fibers sem `ucontext`, shims de caminho, wrap de threads, heap.
- Title empacotado com a data/ copiada por FTP.
- Logs e trace de boot como no BattleShip (`boot.txt`, backtrace de crash).
- **Saída:** title abre e passa pelos logos.

### Fase 3: jogo de pé (2 a 4 semanas)

- raylib no SDL2/EGL do ps5-opengl, front-end ImGui.
- DualSense, áudio, saves.
- **Saída:** menu, seleção de personagem e uma luta completa a 30 fps.

### Fase 4: desempenho e estabilidade (2 a 6 semanas)

- Medir com os profilers do próprio runtime (`PS2X_FRAMEPROF`, `PS2X_EEPROF`).
- Ver quantos núcleos o title enxerga e ajustar pools.
- Medir o custo das chamadas GL do replay sobre o Mesa do PS5 e procurar caminhos que caem para CPU.
- Garantir que todos os microprogramas de VU1 usados estão no AOT, não no interpretador.
- Reduzir escritas em disco durante a luta.
- **Saída:** lutas estáveis a 30 fps; 60 fps e render scale acima de 1x como meta extra.

### Fase 5: release (1 a 2 semanas)

- Job de CI, pacote do title, updater no estilo do Remix.
- Documentação de instalação: o usuário fornece a ISO USA e faz o build, ou a data/ é instalada a partir da ISO.
- **Saída:** primeiro release.

### Depois (opcional)

- Renderer Vulkan deles (`seamvk` ou paraLLEl-GS) sobre o driver Vulkan nativo que o PS5SX2 usa, quando o upstream estabilizar.
- Instalador no console (opção B).
- Netplay pela rede do PS5.

**Total estimado:** de 2 a 4 meses de trabalho de hobby, se a fase 1 não revelar nada grave.

## 5. Riscos

| Risco | Impacto | Mitigação |
|---|---|---|
| Upstream em alpha, renderer mudando | Alto | Fixar commit (`e22a34b`); o fork é só ponto de partida, sem sincronia com o upstream; isolar as mudanças em arquivos `ps5_*` e atrás de `__PS5__` |
| ps5-opengl experimental, com fallbacks para CPU | Alto | Medir cedo na fase 3; render a 1080p e scale 1x; depois avaliar Vulkan |
| Núcleos disponíveis para homebrew (inferência, não confirmado) | Médio | Medir na fase 4; o projeto já precisa de 4c/8t |
| `ucontext` e outras APIs ausentes na libc do SDK | Médio | Corrotina asm do BattleShip; shims por `--wrap` |
| Build exige a ISO e o binário embute código traduzido | Médio | Mesma postura dos releases de PC deles; documentar claramente |
| Só a versão USA | Baixo | Limitação do upstream |
| Memória: texture pack Full pede bem mais que 1,5 GB | Médio | Começar sem texture pack; ajustar `ps5_opengl_heap_size` |
| Escrita em disco lenta | Baixo | Lição já aprendida no BattleShip |
| Alternativa já existente: PS5SX2 (port do PCSX2) | Médio (valor) | O port nativo dispensa BIOS e payloads extras e traz mods, widescreen e texture pack embutidos |

## 6. Próximo passo sugerido

Fazer a fase 0 e a fase 1. Com a lista de quebras da libc em mãos, dá para refazer a estimativa com segurança e decidir se o resto vale.

## Fontes

- BT3-Recomp, README e `docs/` (commit `e22a34b`): https://github.com/z3xox/BT3-Recomp
- BattleShip-Remix, `README.md`, `docs/remix/build_and_roms.md`, `scripts/ps5/`, `port/ps5/`, `cmake/toolchains/PS5.cmake`: https://github.com/lucasliet/BattleShip-remix
- ps5-opengl, README: https://github.com/mihawk-99/ps5-opengl
- PS5SX2 (PCGH, 2026-09-29): https://www.pcgameshardware.de/Playstation-5-Konsolen-265878/News/PS2-Emulator-PS5SX2-Jailbreak-PCSX2-1555250/
