# Plano a partir do primeiro boot no console

Data: 2026-12-01. Substitui a parte de fases 2 a 5 do [plano de viabilidade](plano-viabilidade.md).

Tudo o que dava para fazer e conferir no PC está feito: o `eboot.bin` é gerado, e a configuração do
PS5 (sem FFmpeg, fibers em asm, janela 1920x1080) roda o jogo no Linux até a luta de demonstração.
O que falta depende de ligar o title num PS5.

## Onde paramos

| Fase | Estado |
|---|---|
| 0: código gerado e build Linux | Feito. Boot pela ISO, logos, abertura e título conferidos. Falta só você jogar uma luta de referência. |
| 1: spike de compilação | Feito, com o código do jogo e o ps5-opengl de verdade. |
| 2: boot | Tudo o que não precisa do console está pronto. O title nunca foi executado. |
| 3 a 5 | Não começadas (a não ser por itens adiantados, listados abaixo). |

### Medidas (i7-12700H, 20 threads)

| Item | Valor |
|---|---|
| Build Linux do zero (extrair, gerar ~7.800 fontes, compilar, empacotar) | Duas etapas de 6 min 38 s (a primeira parou no erro do imgui); de uma vez, entre 7 e 13 min |
| Build do `ps2EntryRunner` para o PS5, do zero, `-j16` | 3 min 47 s |
| Objeto relocável `ps2EntryRunner.o` | 169 MB |
| `eboot.bin` | 123 MB |
| Pasta do title sem os dados do jogo | 144 MB (zip de 43 MB) |
| Dados do jogo no title (ISO + ELF) | 2,9 GB |
| Memória residente no Linux | ~330 MB nos menus, 500 a 600 MB na luta |

A memória medida cabe com folga no heap de 1,5 GiB pedido em `ps5_heap_size.c`.

### O que foi validado no PC

- `scripts/ps5/test-fiber-asm.sh`: troca, snapshot e restore das fibers em asm.
- Árvore Linux com a configuração do PS5 (`-DPS2X_ENABLE_FFMPEG=OFF -DPS2X_FIBER_FORCE_ASM=ON
  -DPS2X_ENABLE_FRONTEND_ARCHIVE=OFF -DPS2X_DISABLE_SEAMVK=ON`), sem janela
  (`SDL_VIDEODRIVER=offscreen`), com `PS2X_NOFRONTEND=1`, `PS2X_DEFAULT_BOOT_ELF`, `PS2X_CD_IMAGE` e
  a janela 1920x1080 sem bordas: passa dos logos, pula a abertura, chega ao título e roda a luta de
  demonstração a 30 fps travados. Igual com `PS2X_FIBERS=1` sobre a troca em asm.
- As 12 funções GL que estavam em aberto existem no ps5-opengl (`libglapi_bridge.a`).
- O link final fecha: nenhum símbolo fica sem definição ou sem stub do SDK.

### O que mudou desde a fase 1

| Problema | Correção |
|---|---|
| Build de PC quebrava num clone novo: o imgui vinha do branch `docking`, que removeu nomes usados aqui | imgui fixado em `v1.93.0-docking` |
| `.S` compilava sem os caminhos do SDK (o CMake ignora o launcher de ASM) | Os wrappers `ps5-clang{,++}` acham `.toolchain/ps5` sozinhos |
| Link relocável pedia `-ldl` e as libs do sistema listadas pelo SDL2 | `CMAKE_DL_LIBS` vazio; SDL2 sem dependências de link (entram no staging) |
| Construtores, `--wrap` e `ps5_opengl_heap_size` sumiam: estavam numa `.a` e nada os referenciava | Compilados direto no objeto do runner |
| `backtrace_symbols` e `ArchiveExtractJob` sem definição | Shim em `ps5_libc_shims.c`; `archive_x_none.cpp` |
| 24 funções de init de `thread_local` (`_ZTH*`) sem definição, recusadas pela tabela de imports | Stubs vazios gerados no staging |
| Janela padrão 1280x720 redimensionável; o driver SDL do PS5 só aceita 1920x1080 fixa | `ps5_boot_env.c` força modo sem bordas e 1920x1080 |
| Sem FFmpeg o jogo ficava preso pedindo quadros da abertura | `MPEG.cpp` pulsa o skip quando não há quadro |
| Reserva de 3 GiB do IOP podia falhar no console | Fallback para 256 MiB, o tamanho que o Windows sempre usou |
| Pilha mínima de thread de 2 MiB (valor do Smash) | 8 MiB, o padrão do Linux em que o jogo é validado |

## Primeiros boots no console (2026-12-01/02)

O title foi instalado e aberto num PS5. Em cinco tentativas o boot foi de "cai no `main`" até o
laço principal do jogo, onde fica em **tela preta sem log**. É aí que o trabalho continua.

| Tentativa | Até onde foi | Causa | Correção |
|---|---|---|---|
| 1 | `main entered`, SIGSEGV | Não localizada: o handler não dava registradores | Handler com `sigaction`, pilha alternativa e mais marcos |
| 2 | `settings preloaded`, SIGSEGV | O `main` redirecionava o `stderr` de novo | No PS5 o `main` não refaz o redirecionamento |
| 3 | `runtime initialize`, salto para 0 | `pathconf` está no stub do SDK mas o console não resolve; a libc++ chama em `std::filesystem::current_path()` | `pathconf` próprio em `ps5_libc_shims.c` |
| 4 e 5 | `entering the run loop`, tela preta | Em aberto | Ver abaixo |

O que se aprendeu sobre a plataforma:

- **Imports nulos:** uma função pode existir no stub de link do SDK e não ser resolvida no console.
  A chamada salta para o endereço 0. No `boot.txt` aparece `rip=0`, e `rdi`/`rsi` são os argumentos,
  o que basta para identificar a função (foi assim com o `pathconf`). Pode haver outras.
- **Contexto do sinal:** os registradores ficam seis palavras de 64 bits adiante do que o
  `ucontext_t` do SDK declara. O handler lê por índice (`ps5_log.c`). `backtrace` dentro do handler
  derruba o processo.
- **Endereços:** o title carrega com deslocamento. A linha do crash traz o endereço de `main`;
  subtraia dele o `main` de `build-ps5/ps5-app/build/llvm-pie.elf` para obter o deslocamento
  (0x400000 nos testes) e resolva os outros endereços com `llvm-nm`/`llvm-addr2line`.
- **Title suspenso:** "fechar" voltando para a home deixa o processo vivo. Um `boot.txt` com horário
  antigo significa que o processo anterior foi retomado; feche pelo botão Options antes de abrir.
  Com o processo vivo o FTP recusa sobrescrever o `eboot.bin` (erro 550): envie com outro nome e
  renomeie.
- **FTP:** o servidor devolve o `eboot.bin` já como ELF, então o tamanho e o hash diferem do arquivo
  local. Para conferir um envio, procure no arquivo baixado uma string do código novo.
- **Arte:** o urso de fundo e o som eram do boilerplate (`pic0.dds`, `pic1.dds`, `snd0.at9`). O
  staging agora os remove quando o title não traz arte própria.

### Em aberto: tela preta e log vazio

O `logs/bt3.log` só recebe a linha de teste escrita antes do `main`; nada do runtime chega lá. Duas
hipóteses, ainda não separadas: o redirecionamento feito num construtor não vale depois que o
runtime C termina de subir, ou a thread de flush criada no construtor não roda. O último build
(aberto uma vez: tela preta de novo; o `boot.txt` e o log dessa execução **ainda não foram lidos**,
porque o console foi desligado em seguida) refaz o redirecionamento e cria a thread dentro do `main`, e a
thread grava `log: flush thread running` no `boot.txt`.

Próximo passo: com o console ligado, ler o `boot.txt` e o `logs/bt3.log` que essa execução deixou
(valem até o title ser aberto de novo). Se o log continuar vazio, abrir, esperar ~20 s e ler com o
title aberto.
Com o log funcionando, a tela preta se investiga pelas linhas `[boot]`, `[winlog]`, `[fps]` e
`[cdread]`: se `[fps]` anda, o jogo roda e o problema é de GL ou de present (testar `PS2X_GPU=0`);
se não anda, é o guest que parou (leitura da ISO, timers, threads).

## Como montar e instalar

```sh
# uma vez
scripts/ps5/setup-toolchain.sh
source .toolchain/ps5/env.sh && scripts/ps5/build-gl-sdk.sh   # ou copie .toolchain/ps5 do BattleShip-Remix

# código do jogo (fase 0) e title
./scripts/build-linux.sh /caminho/bt3-usa.iso
scripts/ps5/configure.sh
cmake --build build-ps5 --target ps2x_ps5_title -j 16

# dados do jogo na pasta do title e envio
scripts/ps5/stage-game-data.sh /caminho/bt3-usa.iso
scripts/ps5/deploy.sh <ip-do-ps5> dist/ps5/PPSA99265
```

Copiar `.toolchain/ps5` do BattleShip-Remix funciona (mesmo `packages.lock`): rode
`scripts/ps5/setup-toolchain.sh --offline` depois, para refazer o `env.sh` com os caminhos novos.

O title lê os dados de `/app0/data`, em um de dois formatos (`ps5_boot_env.c`):

1. `data/SLUS_216.78` + `data/game.iso`: o que o `stage-game-data.sh` monta. São dois arquivos, o
   caminho testado no PC, e o envio por FTP é rápido.
2. `data/Modules/BOOT` e o resto da pasta que o instalador do front-end de PC cria. Tem precedência
   se existir. Serve para texture pack e mods de arquivo, mas são milhares de arquivos por FTP.

## Primeiro boot: o que olhar

Arquivos na pasta do title, lidos por FTP:

```sh
scripts/ps5/fetch-log.sh <ip> /data/homebrew/PPSA99265/boot.txt
scripts/ps5/fetch-log.sh <ip> /data/homebrew/PPSA99265/logs/bt3.log
```

`boot.txt` é escrito sem buffer, um passo por linha. A última linha diz onde parou:

| Última linha do `boot.txt` | Causa provável | O que fazer |
|---|---|---|
| Arquivo não existe | O title não chegou aos construtores: imports, `param.json` ou heap | Conferir o log do ShadowMountPlus/klog; testar o exemplo SDL do ps5-opengl para isolar |
| `static constructors started` | Falha num construtor estático (C++ global, locale) | Ver o klog; suspeitar de `std::locale` nomeado, como no Smash |
| `boot data: MISSING` | Faltam os arquivos em `/app0/data` | Rodar o `stage-game-data.sh` e reenviar |
| `log: could not open` | `/app0` não gravável (instalação que não é por pasta) | Instalar por pasta em `/data/homebrew` |
| `main entered` | Falha antes da janela: `settings.toml`, defaults | Ler `logs/bt3.log` |
| `runtime initialize (window, GL context, audio)` | `SDL_CreateWindow`/contexto GL recusado, ou a reserva de RAM do guest (128 MiB) e do IOP | `bt3.log` traz o erro do SDL (`G19 ...`) ou a linha `[iop]` |
| `runtime initialized` | ELF não encontrado ou inválido | Conferir o sha256 do `SLUS_216.78` |
| `guest ELF loaded, entering the run loop` | O jogo começou; o problema é de execução | `bt3.log`: linhas `[boot]`, `[fps]`, `[cdread]` |
| `fatal signal: ...` | Crash | O fim do `bt3.log` é o que rodava; ver a tabela abaixo |

Falhas de execução mais prováveis, em ordem de suspeita:

| Sintoma | Suspeita | Ação |
|---|---|---|
| `SIGSEGV`/`SIGBUS` logo ao criar threads | Pilha de 8 MiB por thread negada ou cara demais | Baixar `kMinimumStackSize` em `ps5_thread_stack.c`; medir quantas threads existem |
| Tela preta com `[fps]` andando | Caminho de GL que o Mesa do PS5 não cobre, ou present | `PS2X_GPU=0` (rasterizador por software) para separar GS de present |
| Trava nos logos | `clock_nanosleep`/timers ou leitura da ISO | Linhas `[cdread]` param? Então é I/O; senão é o pacing |
| Sem áudio | Driver SceAudioOut do SDL2 | `PS2X_HOSTAUDIO=raylib` como alternativa |
| Controle não responde | Mapeamento do DualSense | O SDL2 do PS5 já traz o mapeamento do GUID do pad; conferir `[hostpad]` no log |
| Fps baixo | Carga de CPU ou chamadas GL | Fase 4 |

Variáveis `PS2X_*` não podem ser exportadas no console. Para testar uma, acrescente um `setenv` em
`ps5_boot_env.c` e remonte (o relink leva segundos).

## Próximos passos

### Fase 2: boot (o que resta)

- [ ] Primeiro boot e leitura do `boot.txt`. Corrigir até chegar a `entering the run loop`.
- [ ] Conferir no log a reserva do IOP (3 GiB ou o fallback) e o heap (`ps5_opengl_heap_size`).
- [ ] Confirmar que os `--wrap` valem em execução: `lstat`/`getcwd`/`realpath` sem `EPERM`.
- [ ] Confirmar a listagem de pastas sem `opendir` (memory card em `/app0/savedata`).
- [ ] Passar dos logos até o título (a abertura é pulada, sem decodificador).

### Fase 3: jogo de pé

- [ ] DualSense: menus e luta. Definir o atalho do overlay (o botão Create abre o menu do sistema).
- [ ] Áudio pelo SceAudioOut.
- [ ] Saves: criar, gravar e reler o memory card.
- [ ] Overlay de configurações (ImGui) navegável pelo controle; ele usa `directory_iterator` em
      alguns pontos e pode precisar do `ps2x::hostdir`.
- [ ] Front-end: hoje fica fora no PS5 (`PS2X_NOFRONTEND`). Decidir se volta, adaptado, ou se as
      opções ficam só no overlay.
- [ ] FMVs: compilar o FFmpeg (só MPEG-2 e swscale) para o PS5, ou aceitar a abertura pulada.
- [ ] Trocar a arte e o som do boilerplate em `sce_sys` (`pic0.dds`, `snd0.at9`).

### Fase 4: desempenho e estabilidade

- [ ] `PS2X_FRAMEPROF`/`PS2X_EEPROF` numa luta; quantos núcleos o title enxerga.
- [ ] Custo das chamadas GL do replay no Mesa do PS5; `PS2X_FIBERS=1` como alternativa às threads.
- [ ] Escritas em disco durante a luta (o log já é bufferizado; baixar `log_level` se pesar).

### Fase 5: release

- [ ] Title ID definitivo, arte, instruções de instalação.
- [ ] Sem CI: o build precisa da ISO, então fica local.

## Estimativa refeita

A fase 1 saiu bem mais barata do que o previsto (uma lista de 7 arquivos, e não semanas), e metade da
fase 2 foi feita junto. As estimativas abaixo são minhas e continuam sendo inferência: nenhuma linha
deste código rodou num PS5.

| Fase | Antes | Agora | Por quê |
|---|---|---|---|
| 2: boot | 2 a 4 semanas | 3 dias a 2 semanas | O que falta é depurar o primeiro boot; a margem é o desconhecido do console |
| 3: jogo de pé | 2 a 4 semanas | 2 a 3 semanas | Input, áudio e saves usam SDL2 já portado; o overlay e o FFmpeg são o trabalho novo |
| 4: desempenho | 2 a 6 semanas | 2 a 6 semanas | Sem dado novo: o risco do Mesa no PS5 só se mede lá |
| 5: release | 1 a 2 semanas | 1 semana | Staging e scripts prontos; sem CI |

Total: de 6 a 12 semanas de hobby, contra 2 a 4 meses antes. O ponto de decisão passa a ser a
fase 4: se o replay do GS não segurar 30 fps no Mesa do PS5, a saída é o renderer Vulkan, que é
outro projeto.
