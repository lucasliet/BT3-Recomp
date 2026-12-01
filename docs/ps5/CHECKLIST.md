# Checklist: fases 0 e 1

Os itens marcados foram feitos sem a ISO; detalhes em [fase1-resultado.md](fase1-resultado.md).

Ordem sugerida. A fase 1 decide se o resto continua (veja o [plano](plano-viabilidade.md)).

## Fase 0: preparação

Saída esperada: `games/bt3/work/` gerada e o build de Linux jogável no seu PC.

- [ ] Clonar este repositório num host Linux x86-64 (o commit base do upstream é `e22a34b`).
- [ ] Instalar as dependências de build de PC listadas em `games/bt3/README.md` (cmake, compilador C++20, python3, rsync, bsdtar ou 7z, pkg-config, FFmpeg dev, X11/OpenGL dev).
- [ ] Rodar `./scripts/build-linux.sh /caminho/para/bt3-usa.iso --jobs 8` com a sua ISO USA (SLUS-21678).
- [ ] Confirmar que `games/bt3/work/` foi gerada (~7.800 fontes) e que nada dela aparece no `git status`.
- [ ] Abrir o jogo no PC e jogar uma luta, para ter a referência de comportamento antes do PS5.
- [ ] Anotar o tempo do build completo e o tamanho da `data/` instalada (servem para planejar o FTP da opção A).

## Fase 1: spike de compilação

Saída esperada: a lista do que quebra no toolchain do PS5, com a estimativa refeita.

### Toolchain

- [x] `scripts/ps5/setup-toolchain.sh` (baixa SDK v0.42, LLVM 18.1.8 e os repositórios fixados).
- [ ] `source .toolchain/ps5/env.sh && scripts/ps5/build-gl-sdk.sh` (compila o ps5-opengl e o SDL2; demora).
- [ ] Se já existe um `.toolchain/ps5` pronto no clone do BattleShip-Remix, testar copiar a pasta em vez de compilar de novo.

### Runtime sem o código do jogo

- [x] `scripts/ps5/configure.sh` e anotar cada erro de configure (esperados: `find_package(OpenGL)` do bt3gl, FetchContent do SDL2 e do imgui, achar o SDL2 do ps5-opengl em vez do baixado).
- [x] Ligar o bt3gl ao GL/EGL do ps5-opengl (`PS5_OPENGL_PREFIX/include`) e ao SDL2 de `.toolchain/ps5/ps5-sdl2-sdk`.
- [x] `cmake --build build-ps5 --target ps2_runtime -- -k 0 2>&1 | tee build-ps5/spike.log` para coletar todos os erros de uma vez.
- [x] Guardar os arquivos que usam FFmpeg atrás de `PS2X_NO_FFMPEG`: `src/lib/ps2_fmv_override.cpp`, `src/lib/Kernel/Stubs/MPEG.cpp`, `src/frontend/fe_hash.cpp`.
- [x] Decidir netplay: compilar contra os sockets do SDK ou desligar por enquanto.

### Inventário da libc do SDK

- [x] `ucontext` (`getcontext`/`makecontext`/`swapcontext`): existe e funciona? Se não, a fase 2 usa `src/platform/ps5/ps5_coroutine_x86_64.S` em `ps2_fiber.cpp`.
- [x] `mmap` com guard page (pilhas das fibers).
- [x] `std::filesystem` e `opendir`: listar os pontos que precisam do `ps5_dir_list` ou dos shims de caminho (`resolvePs2HostPath`, resolvers de AFS/IRX).
- [x] `/proc/self/exe` e descoberta da pasta do executável (no PS5 é `/app0`).
- [ ] Timers e sleeps (`clock_nanosleep`, `TIMER_ABSTIME`).
- [ ] Threads: confirmar que os `--wrap` de `pthread_create`, `lstat`, `getcwd` e `realpath` cobrem o runtime.
- [x] Símbolos que faltarem no link: registrar em `ps5_libc_shims.c` só o que o runtime realmente pede.

### Runtime com o código do jogo

- [ ] Repetir o build incluindo o runner gerado (`ps2EntryRunner`) e anotar o que muda.
- [ ] Medir tamanho do objeto relocável e tempo de build do PS5.

### Fechamento

- [x] Escrever `docs/ps5/fase1-resultado.md`: o que quebrou, o que tem shim pronto, o que é trabalho novo.
- [ ] Refazer a estimativa das fases 2 a 5 com base nessa lista e decidir se segue.
