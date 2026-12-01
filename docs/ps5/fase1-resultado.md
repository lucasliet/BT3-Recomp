# Fase 1: resultado do spike sem a ISO

Feito em 2026-12-01 num host Linux x86-64, só com o runtime (`ps2_runtime` e as libs dele). Nada que
dependa do código gerado do jogo (`games/bt3/work/`, `ps2EntryRunner`) foi compilado, porque a ISO
não estava disponível.

## Resultado

`cmake --build build-ps5 --target ps2_runtime` compila e gera `libps2_runtime.a` sem erros com o
toolchain do PS5 (SDK v0.42, clang 18). A lista de quebras foi pequena: 7 arquivos no compile e
1 símbolo de libc no link.

Ressalva importante: este host não conseguiu baixar o Mesa nem o zlib oficial (bloqueio de rede do
ambiente), então o build usou substitutos que não vão para o repositório. O SDL2 foi o port do PS5
compilado com o `prospero-cmake`, e o GL foi só headers. O `scripts/ps5/build-gl-sdk.sh` precisa rodar
na sua máquina para gerar o ps5-opengl de verdade.

## O que quebrou e como ficou

| Onde | Quebra | Correção |
|---|---|---|
| `CMakeLists.txt` (bt3gl, probe GL, ps2_runtime) | `find_package(OpenGL)` não existe no PS5 | Alvo `ps2x_ps5_gl` com os headers do ps5-opengl |
| `CMakeLists.txt` (SDL2) | FetchContent baixava o SDL2 de desktop | `find_package(SDL2 CONFIG)` do port do PS5 |
| `cmake/toolchains/PS5.cmake` | `.S` compilava sem o launcher do SDK | `CMAKE_ASM_COMPILER_LAUNCHER` |
| `ps2_fiber.cpp` | `ucontext` do SDK é FreeBSD (sem `fpregs`); `swapcontext` é syscall e salva a sigmask | Backend `PS2X_FIBER_ASM` sobre `ps5_coroutine_x86_64.S`, com snapshot/restore de rollback |
| `ps2_seamvk.h` / `ps2_seammesh.cpp` | Tipos do pacote de draw só existiam com o Granite | Tipos movidos para fora do `#if PS2X_HAVE_SEAMVK` |
| `MPEG.cpp`, `ps2_fmv_override.cpp`, `fe_hash.cpp` | FFmpeg ausente | `PS2X_NO_FFMPEG`: decoder vazio (cai no caminho sem frame), override 4K desligado, SHA-256 portátil |
| `ps2_memory.cpp` | `pthread_setname_np` | Pulado no PS5 |
| `ps2_runtime.cpp` | `MAP_NORESERVE` | Definido como 0 quando falta |
| `ps2_runtime.cpp` | `ElfW`/`NT_GNU_BUILD_ID` (build id do statesync) | Fora no PS5; cai em `no-build-id` |
| Link: `memmem` | Não existe na libc do SDK | `ps5_libc_shims.c` |
| Link: `ps2xSeamFlipStamp`, `ps2xSeamTickMark` | Definidos só em `ps2_seamgs.cpp` (seamvk) | No-ops em `ps2_memory.cpp` sem `PS2X_HAVE_SEAMVK` |

## Inventário de símbolos

Com `llvm-nm`, os símbolos indefinidos das libs do runtime menos os definidos nelas, nas libs do SDK
(`libc.a`, `libpthread.a`, `libc++`, `libkernel*.so`, `libSce*.so`) e no SDL2 sobram só:

- do runner/código gerado: tabelas `g_ps2RecompiledFunctionTable*`, `g_ps2OverlayFunctionTable*`,
  `ps2x_register_*` (módulos IOP), `ps2xExeDirC`, `g_ps2ReplayVsync`, `ps2xLogLevel()`;
- do link final: `__dso_handle` (crtbegin) e `__real_pthread_create` (`--wrap`);
- GL: `glBeginQuery`, `glBindVertexArray`, `glBlitFramebuffer`, `glClearDepth`, `glDrawBuffer`,
  `glEndQuery`, `glGenQueries`, `glGenVertexArrays`, `glGetBufferSubData`, `glGetQueryObjectuiv`,
  `glGetTexImage`, `glGetTexLevelParameteriv`. Aqui o GL era só headers, então conferir contra o
  `libPS5OpenGLCore33.a` real.

## Itens da fase 2 já feitos

- **Fibers:** backend asm no PS5, testável no PC com `scripts/ps5/test-fiber-asm.sh`
  (troca, snapshot de 144 bytes e restore validados com gcc e clang).
- **Pastas:** `ps2x::hostdir` (`include/runtime/ps2_host_dir.h`) lista com `open`+`getdents` no PS5,
  porque `opendir` em `/app0` dá `EPERM`. Usado no índice do CD, na resolução de caminho sem
  diferença de maiúsculas, no memory card e no pack de texturas. `resolvePs2HostPath` só usa `stat`,
  que funciona, e ficou como está.
- **Pasta do executável:** `ps5_boot_env.c` (antes `ps5_exe_dir.c`) põe `PS2X_EXEDIR=/app0` antes do `main`.
- **Desligados no PS5:** netplay (toda sessão passa por `netStart`, que recusa), mods nativos
  (sem `dlopen` de `.so`), FFmpeg. O rcheevos fica: ele roda offline (o servidor é emulado em memória,
  sem socket) e compilou sem mudança.

## Ainda não verificado

Atualização: com a ISO, o runner gerado compilou e o `eboot.bin` foi montado. O que esta lista e o
inventário de símbolos deixavam em aberto no link está resolvido; o que sobra depende do console.
Veja [plano-console.md](plano-console.md).

- O front-end (`src/frontend/*`) entra no `ps2EntryRunner` e ainda usa `directory_iterator` em
  `fe_app.cpp`, `fe_pages.cpp`, `fe_install.cpp`, `fe_music.cpp` e `fe_picker.cpp`.
- `ps2_stepcensus.cpp` lê `/proc/self/exe` (ferramenta de diagnóstico).
- O espaço de endereço do IOP reserva 3 GiB com `mmap` anônimo; no console pode falhar ou contar
  memória. Conferir no primeiro boot.
- Timers (`clock_nanosleep`) e os `--wrap` só aparecem no link final, que depende do ps5-opengl.
