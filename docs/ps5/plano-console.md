# Plano a partir do primeiro boot no console

## v0.1.1 validation checklist

The dated notes below describe earlier builds. The current PS5 default is
`PS2X_BT3_SNDACK=1`; Linux defaults to `0`. Neither setting confirms music playback.

- [x] Verify clean installation, save reload, opening movie and overlay navigation on PS5.
- [x] Validate the thread wake fix and opt-in alias, audio, CD/RPC, frame and fixup traces on Linux and PS5.
- [x] Check half-step logging on Linux: only the startup summary remained in the 115-second run.
- [x] Verify default logging on Linux and PS5: no periodic half-step, texture or display traces.
- [x] Verify all three diagnostics with explicit opt-in on Linux (105 seconds).
- [x] Load two COM vs COM fights in one PS5 session, returning to character select between them.
- [x] Run Linux with `PS2X_BT3_SNDACK=1` for six minutes before the audio change and five minutes after it.
  Neither run reported a zero-fps interval. The second run showed advancing playback at every five-second sample from 100 to 296 seconds.
- [x] Test late channel arrival, stereo ordering, device backpressure, `fed` credit and recovery from a failed 48-to-24 kHz reopen with `bash scripts/ps5/test-audio.sh`.
- [x] Reach COM vs COM on two separate PS5 launches of the audio build. With `PS2X_SNDBEAT=1`
  and `PS2X_SNDLEVEL=1`, both channels had nonzero input and playback advanced by 962,560 frames
  between seconds 100 and 140. The second launch used no overrides and produced no periodic audio traces.
- [ ] Confirm audible music through the console output. The counters measure software playback only.
  Intermittent loading stalls and silent music remain unconfirmed fixes.

To investigate a regression, enable only the relevant trace: `PS2X_HSLOG=1`,
`PS2X_TEXCLOBBER=1` or `PS2X_DISPLATCHDIAG=1`. The last switch controls sampling;
`PS2X_DISPLATCH` controls which buffer is presented.

## Historical notes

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
- **`dlsym` não vê o GL do title.** O `eboot.bin` liga o GL estaticamente e não exporta símbolo
  dinâmico algum, então `dlsym(RTLD_DEFAULT, ...)` devolve nulo para qualquer função da própria build.
  Um fallback silencioso atrás de uma consulta dessas roda sempre no console (`84ed491` corrigiu o
  caso da barreira de textura). Chame direto o que a bridge exporta, com a declaração em escopo de
  arquivo.
- **Arte:** o urso de fundo e o som eram do boilerplate (`pic0.dds`, `pic1.dds`, `snd0.at9`). O
  staging agora os remove quando o title não traz arte própria.

## Jogo de pé no console (2026-12-03)

O title boota, passa dos menus e entra em luta com DualSense e áudio. O que os testes mostraram:

- **Desempenho é número de chamadas ao driver, não GPU.** Cada flush do rlgl custa cerca de 11 µs no
  driver do PS5, contra 0,4 µs no radeonsi. O driver precisa do modo de produção
  (`scripts/ps5/build-gl-sdk.sh`: sem profiling por draw, preparação assíncrona em 2 workers); no
  modo padrão a tela atualizava uma vez por segundo.
- **Cel shading fundido** (`791e238`): o jogo desenha cada tira duas vezes (base e sombra
  subtrativa), intercaladas, e cada par forçava um flush. As duas passadas agora saem num draw, com
  a conta da sombra no shader. Imagem idêntica no replay; a luta foi de 13–21 para 28–30 fps.
  `PS2X_CELFUSE=0` desliga.
- **Faixa de alfa do HUD** (`b35ea0c`): 10 flushes por ajuste viraram 3; o HUD caiu de ~15 mil para
  ~5 mil flushes/s.
- **Medições históricas:** os perfis de laço, flush e amostragem citados neste documento foram usados
  durante o desenvolvimento e removidos da build de entrega; os números abaixo são registros históricos.
- **Luta no Linux sem janela:** `scripts/ps5/linux-fight.sh <runner> <pasta> 135 PS2X_RAGSTAT=1`, com
  `PS2X_DEFAULT_BOOT_ELF` e `PS2X_CD_IMAGE` apontando para os arquivos do disco de quem compilou.
- **`readlink` não existe para um title** (ponteiro nulo): o modo 60 fps derrubava o boot ao procurar
  `fps60_sites.txt`. Há um `__wrap_readlink` em `ps5_path_shims.c`.
- **`PS2X_GS_RECORD` no console deixa a tela preta** (`GAME=0`, sem crash). Causa não investigada;
  `PS2X_SHOT_DIR` funciona.
- **Title ID:** `PPSA91678`. O anterior era sequencial e outro projeto instalou por cima dele.
- **Padrões do build de PS5** (`7e2ed44`): 3x, 60 fps e música a 0,4, no código e não no
  `settings.toml`.

### Em aberto

- **60 fps na luta.** Com o modo 60 ligado a luta fica em 29–35 fps; o menu segura 60. Por quadro,
  a lógica do jogo leva 15–18 ms e o laço de desenho ~560 ms/s, com ~13 mil flushes/s. O maior
  grupo é a geometria (~5.500 flushes/s; a troca da textura de sombra por peça responde por quase
  um quarto do total). No Linux a mesma luta segura 60.
- **Cenário borrado só no PS5.** Com as mesmas configurações efetivas, o Linux desenha o cenário
  com bordas nítidas em 3x e o console não; personagens e HUD saem nítidos nos dois. Não é
  profundidade de campo (desligada nos dois). Falta uma captura de tela do console
  (`PS2X_SHOT_DIR`) para comparar.
- **Mixagem:** a música a 1,0 encobria vozes e efeitos (limitados a 0,4). O padrão foi para 0,4;
  falta confirmar de ouvido.
- **Texturas do cenário** têm a resolução do PS2. O caminho é um pacote ampliado em
  `data/Textures` (o carregador de substituição já existe); falta extrair e ampliar.

## Como montar e instalar

```sh
# uma vez
scripts/ps5/setup-toolchain.sh
source .toolchain/ps5/env.sh && scripts/ps5/build-gl-sdk.sh   # ou copie .toolchain/ps5 do BattleShip-Remix
bash scripts/ps5/build-mpeg2-sdk.sh

# código do jogo (fase 0) e title
./scripts/build-linux.sh /caminho/bt3-usa.iso
scripts/ps5/configure.sh
cmake --build build-ps5 --target ps2x_ps5_title -j 16

# dados do jogo na pasta do title e envio
scripts/ps5/stage-game-data.sh /caminho/bt3-usa.iso
scripts/ps5/deploy.sh <ip-do-ps5> dist/ps5/PPSA91678
```

Copiar `.toolchain/ps5` do BattleShip-Remix funciona (mesmo `packages.lock`): rode
`scripts/ps5/setup-toolchain.sh --offline` depois, para refazer o `env.sh` com os caminhos novos.

O title lê os dados de `/app0/data`, em um de dois formatos (`ps5_boot_env.c`):

1. `data/SLUS_216.78`, `data/BIN/DBZP.BIN` e `data/game.iso`: o que o `stage-game-data.sh` monta.
   São arquivos extraídos ou copiados da ISO do jogador.
2. `data/Modules/BOOT` e o resto da pasta que o instalador do front-end de PC cria. Tem precedência
   se existir. Serve para texture pack e mods de arquivo, mas são milhares de arquivos por FTP.

## Primeiro boot: o que olhar

Arquivos na pasta do title, lidos por FTP:

```sh
scripts/ps5/fetch-log.sh <ip> /data/homebrew/PPSA91678/boot.txt
scripts/ps5/fetch-log.sh <ip> /data/homebrew/PPSA91678/logs/bt3.log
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

### Fase 2: boot

Fechada: o title chega a `entering the run loop`, lê a ISO e o memory card e passa dos logos.

### Fase 3: jogo de pé

- [x] DualSense nos menus e na luta.
- [x] Áudio (driver `ps5` do SDL2).
- [x] Atalho do overlay: clique do touchpad + Options confirmado no console.
- [x] Saves: gravação, fechamento do jogo e releitura confirmados no console.
- [x] Navegação do overlay confirmada no PS5 (`440f5f1`): direcional para mover o foco,
  X para ativar o ajuste e círculo para sair da edição.
- [x] FMVs: abertura nativa decodificada no PS5 (`0b2ed9e`, FFmpeg 7.1.5 mínimo compilado com o SDK). Confirmado no console em 9 de dezembro: o filme roda completo a 60 fps, com áudio, termina na title screen e Start avança — o fluxo do hardware.

### Fase 4: desempenho e imagem

- [x] Driver em modo de produção; fusão do cel shading; faixa do HUD.
- [x] Desempenho da luta aceito para esta versão: aproximadamente 46–54 fps medidos no console.
- [ ] Medir no console a barreira de textura direta (`84ed491`) e o lote das decals (`a54353f`).
- [x] Cenário borrado no PS5: era o desfoque de profundidade ligado por padrão sem `settings.toml`.
- [x] Alocador de blocos pequenos na frente do `app_heap.c` do ps5-opengl.
- [ ] Travada intermitente no boot: a fila de leituras do disco para (`0x26B900` consultando o estado).
- [ ] Recriar a captura de replay: a baseline de paridade (`decal-base.gs`, um dump do PCSX2) foi perdida
  junto com `/tmp/bt3-work.k0` no reinício da máquina de desenvolvimento. Sem ela, as próximas mudanças de
  desenho só podem ser validadas por A/B de capturas de tela no Linux (`PS2X_SHOT_DIR` no `linux-fight.sh`)
  até um novo dump ser gravado no PCSX2 e reproduzido nas duas builds.
- [ ] Pacote de texturas ampliadas.
- [x] Remover os diagnósticos temporários e desativar os perfis automáticos no `ps2x_env.txt` do console.

### Fase 5: release

- [x] Title ID definitivo (`PPSA91678`).
- [x] Ícone empacotado e [instruções de instalação e atualização](README.md#install-on-the-console).
- [x] CI de release compila alvos independentes da ISO e impede a inclusão de conteúdo do jogo.
- [x] [CI manual](https://github.com/lucasliet/BT3-Recomp/actions/runs/48662099302): quatro builds e verificação de conteúdo.
- [x] PS5 (`440f5f1`): leitura do save, abertura, menu, carregamento e lutas 1P vs COM e COM vs COM.
- [x] Clean install (`v0.1.0`): removed the old title directory and deployed without overrides.
  Verified New Game, save creation, COM vs COM, settings and Continue after a full restart.
  The first launch returned `0x80940033`; a second ShadowMountPlus scan resolved it.
- [x] Corrected the EE wakeup transition for suspended sleeping threads and added state regression tests.
  Linux and PS5 fights passed; this does not prove that the intermittent stalls are fixed.
- [x] [v0.1.0](https://github.com/lucasliet/BT3-Recomp/releases/tag/v0.1.0) published after
  [CI passed on all four platforms](https://github.com/lucasliet/BT3-Recomp/actions/runs/49039782570).
  Created the draft manually and verified the English notes and absence of binary assets.

### Onde a luta gasta no PS5 (medido em 2026-12-07)

A emulação já roda em quatro threads: a do jogo (EE), uma para VIF1 e VU1, uma para os pacotes do GIF
e a gravação dos comandos, e a de renderização, que repete os comandos gravados. A de renderização é o
caminho crítico: 20 ms por quadro de luta antes desta data, 16,5 ms depois.

| Correção | Antes | Depois |
|---|---|---|
| Consulta de tempo de GPU desligada (`39c1077`) | 33–44 fps | 52–56 fps |

- A consulta `GL_TIME_ELAPSED` do PS5 não mede a GPU: esvazia o lote de desenhos e espera a GPU no início
  e no fim de cada chamada de renderização (~4 ms por quadro).
- A primeira amostragem do PS5 (`PS2X_SAMP=1`, `4975eac`) leu o contador de programa do lugar errado e não
  vale: o console entrega os registradores seis palavras além do que o cabeçalho do SDK diz. Corrigido na
  revisão seguinte; o perfil do console ainda é uma medida a fazer.
Para 60 fps faltam ~3 ms por quadro na thread de renderização (16,5 ms por chamada). A thread do jogo fica
em 10–12 ms por quadro. O perfil do Linux, sem capturas de tela, mostra essa thread assim: metade no próprio
laço de comandos, um quinto na emissão de vértices, um décimo no envio de cada lote e o resto em tabelas.

No console, porém, 75% das amostras dessa thread caem em código de kernel. Até `84ed491` cada barreira de
textura era um `glFinish()` ali, milhares por segundo; se a nova build não trouxer a luta para perto de 60
fps, o próximo ponto são as leituras de barreira (`flushPageToVram`), que esperam a GPU a cada quadro por
desenho.

### Medida no console em 2026-12-09 (build `0b35018`)

Duas lutas na mesma build, uma em 8 de dezembro às 18:41 (`m31`) e outra em 9 de dezembro (`m32`), com os
diagnósticos do `ps2x_env.txt` ligados. As cenas diferem, por isso cada linha vai com a sua sessão.

| Medida | Antes (7 dez) | `m31` | `m32` |
|---|---|---|---|
| GAME na luta | 38,8 fps | 36–50 fps | 36–53 fps |
| Flushes reais por segundo | 9.552 | 5.684 | 3.437 |
| Tempo dentro dos flushes | ~202 ms/s (20 µs por flush) | 178 ms/s (31 µs) | 129 ms/s (38 µs) |
| Laço de comandos, todas as classes | — | 481 ms/s | 388 ms/s |

- **Os flushes caíram 40–64%, e o fps não acompanhou.** O custo por flush subiu de 20 para 31–38 µs: o que
  sobrou são os flushes caros. Reduzir a contagem já não é o caminho; a leitura de 7 de dezembro ("faltam
  ~3 ms por quadro na thread de renderização") está superada.
- **A thread de renderização não está saturada.** Ela usa 500–680 ms de CPU por segundo (`[gpustat]`), e o
  replay de comandos é 89–100% CPU dentro do próprio wall (`[ragstat-cpu]`). Ainda assim o quadro leva
  ~17 ms: `RENDER` 9–12 ms, `present` 2–5 ms, `begin` 1,2–3,7 ms (`[frameprof]`/`[frameprof2]`). Como
  nenhuma parte chega a 16,7 ms sozinha, o quadro é feito de segmentos com espera da GPU entre eles.
- **`usleep`**: 99–283 ms/s em 21–255 chamadas, a espera que vira sleep depois de 200 µs de spin.
  `dcb submit` é barato (2.200–3.300 chamadas, 10–15 ms/s).
- **Amostrador**: 87% das amostras da thread de renderização caem num único contador da libsys
  (`0x80000038c`, 123 mil amostras), que não coincide com nenhuma das quatro funções que o `[gpustat-fn]`
  imprime. Identificar esse endereço exige símbolos do firmware, que não estão aqui. Os nomes resolvidos
  contra `llvm-pie.elf` para os contadores restantes **não são confiáveis**: o payload não tem tabela de
  linhas, e o `addr2line` dá a cada contador o símbolo anterior (funções do Mesa e do miniaudio apareceram
  como as mais quentes da thread, o que é implausível).
- **A thread do jogo** também não satura: 11–15 ms por quadro (`guest_ms`).

Consequência para a ordem de trabalho: as otimizações de CPU por comando que restam têm teto pequeno no
console. O próximo passo é medir onde o quadro espera a GPU (as barreiras de textura e as leituras
`flushPageToVram` do `[livesync]`) e quanto custa o fill na escala interna 3, antes de escolher a mudança.

#### Segunda medida (mesmo dia, build `9b68943`): a hipótese da leitura assíncrona caiu

O `[barstat]` cronometra só o caminho bloqueante e reportou **0 barreiras** em todas as 87 linhas da luta:
o `[asyncstage]` já migrara as leituras. Instrumentei então o ponto onde a espera teria ido — o
`glGetBufferSubData` que consome, na passagem seguinte, a leitura emitida no quadro anterior
(`[asyncstage] wait_ms`, atrás de `PS2X_ASYNCWAIT`). No console, a etapa de consumo somou
**3,1–5,5 ms por janela de cerca de um segundo**, em 36–103 passagens (incluindo 0–10 sem
consumo). A mesma medição no Linux dá ~214 ms por janela. Adiar esse consumo não é uma
prioridade no PS5; a medição não inclui a emissão da próxima leitura nem o fallback síncrono.

A luta desta sessão ficou em 46–51 fps (`guest` 12,7–14,6 ms). O orçamento restante do quadro, tudo
medido: `RENDER` 11,1–13,0 ms, `begin` 0,4–2,6, `present` 1,4–5. O laço de comandos domina, e as classes
no console são: `geomRun` 202,9 ms/s (Linux: 113,6) e `effectSpr` 138,2 ms/s com **75 ms/s dentro dos
flushes** (~1,5 ms por quadro de jogo). O loop do host ficou perto de 17 ms, mas o jogo levou
cerca de 20–22 ms por quadro nessa janela. Reduzir o custo de `geomRun` e `effectSpr` é um
alvo mensurável; falta verificar quanto disso chega ao ritmo da lógica do jogo.

### Otimizações medidas em 2026-12-08

- **Escrita direta no anel (`24909ae`):** no Linux, os flushes caíram de 149,06 para 6,85 ms/s nos 38
  segundos finais. No PS5, a primeira luta capturada foi de 41,2 para 48,3 fps, mas as cenas não são uma
  comparação pixel-a-pixel controlada.
- **Textura de cel por draw (`97912ab`):** 279 para 153 flushes por quadro; o custo por draw ficou em
  10,55 contra 10,75 µs, então não houve ganho de FPS demonstrável. O caminho GSRL conserva as duas passadas.
- **Emissão empacotada (`5d7be04`):** reduz chamadas entre renderer e rlgl, mas foi neutra no PS5. Não é
  uma correção para o 60 fps.
- **Uploads RGBA8 do driver (`e85de03`):** imagens completas single-sample copiam quatro pixels por vez com
  os offsets de X reutilizados. Passam 45 casos com ASan/UBSan e as suítes de staging/depth. No console, o
  prólogo medido caiu de 3,61 para 2,42 ms por quadro; a cena seguinte era mais pesada, então o FPS dessa
  comparação não isola o ganho.
- **Peças da sombra-decal em lotes (`a54353f`):** as peças da subdivisão passam a entrar no batching
  comum, ligado por padrão (`PS2X_BATCHDECAL=0` restaura). Sete replays da mesma luta, quatro com o lote
  e três sem, dão pixels idênticos fora um pixel do quadro 81, que varia entre execuções nas duas formas.
  No replay o record cai de 18,9 para 18,3 ms por quadro. Na luta do Linux com `PS2X_LOOPSPLIT=1`, a
  classe das decals sai de ~60 ms/s (22% do laço) para 3,5 ms/s, e `cmds/s` cai de 216–334 mil para
  168–173 mil entre execuções de cenas diferentes. Medida no console pendente.
- **TEXA (`3eafdd5`):** `uTexa.xyz` só é lido nos modos 1 e 2; nos demais, uma mudança de TEXA forçava um
  flush sem efeito. O sítio de TEXA era 30% dos flushes de `geomRun` e 13% dos de `composite` no Linux e
  sai do topo. Replay idêntico.
- **Barreira de textura no PS5 (`84ed491`):** `ps2xTextureBarrier()` resolvia `glTextureBarrier` por
  `dlsym` e caía em `glFinish()` no console (ver `dlsym` acima). Cada barreira era uma espera da GPU, e
  só o construtor da revisão CT16 (`PS2X_GPUALIAS=4`, default) faz cerca de 96 por quadro. Agora chama
  `glTextureBarrierNV` direto, que no driver do PS5 apenas envia o lote pendente. É a explicação
  provável para 75% das amostras da thread de renderização do console caírem em código de kernel. A
  medida no console fica pendente; `PS2X_TEXBARRIER_DIRECT=0` restaura a consulta para um A/B.
- **Revisão CT16 sem contorno e com cache (`4a30b36`):** com contorno desligado (padrão), a revisão CT16
  não é mais construída antes de descartar o composite (~2.900 passagens cruas/s a menos). Com contorno
  ligado, o cache por assinatura TEXA, geração de escritas da página 336 e época de FBO reduz as
  construções de 192 para 8/s no replay (31 quadros idênticos fora a variação do quadro 81/82;
  `PS2X_GAREVIEWCACHE=0` restaura). Classe `composite` cai de 0,56 para 0,42 ms/quadro no Linux.
- **`[datebin]` binariza na escrita (`898e715`):** draws com DATE (`dateEnable && fst == 1` em página de
  display) gravam o alfa já binarizado no bit 7 dentro da faixa `[0, bw+2) x [0, 56)` (`uStoreABin` /
  `uABand`), e o snapshot só roda quando um comando sem DATE tocou a página física (`realFbp`) ou um FBO
  foi recriado; também fixa `uTcc=1` e `uAtst=-1` durante o snapshot para garantir o limiar `>= 128`
  (`PS2X_DATEBIN_WRITE=0` restaura). No replay, 30 de 31 quadros são idênticos ao `PS2X_DATEBIN_WRITE=0`
  (só o quadro 81 varia); na luta do Linux (`PS2X_LOOPSPLIT=1 PS2X_RAGSTAT=1`), snapshots caem de
  ~3.170/s para 610/s (`nk=0`, -81%), flushes de `hud2d` caem de 10.491/s para 2.677/s e flushes totais
  caem de 324 para 181 por quadro (-44%). Com contorno ligado e com `PS2X_RENDERSCALE=1`, a
  comparação entre `PS2X_DATEBIN_WRITE=0` e o default também dá zero quadros diferentes. Medida no
  console pendente.
- **CLUT da unidade 8 cacheada e coalescência de estado (`8c12d53`):** cada draw indexado de render target
  religava a CLUT e reescrevia `uPal` com um flush próprio (~1.000/s na luta do Linux). Agora o id da
  paleta e o programa são cacheados (`PS2X_PALCACHE=0` restaura; diagnósticos `[idxpal]` exigem
  `PS2X_IDXPAL=1`), e `applyAlphaTest`, `uFboOne`, `uSubScale`, `uFba`, `uIdxMode`, swizzle, `uPerspQ`,
  `uZTex` e `uTexa` passam pelo `cmdFlushed` do `[flushcoalesce]`. Replay idêntico a `PS2X_PALCACHE=0` e à
  build anterior; flushes reais de `effectSpr` caem de 2.435/s para 1.561/s e o sítio da paleta sai do topo.
- **FBA efetivo na chave do blend (`c2734a8`):** com `PS2X_FBA` desligado, o bit bruto `bc.fba` não altera
  os fatores GL nem `uFba`, mas ainda drenava o lote ao alternar. A chave passa a usar `s_fbaOn && bc.fba`;
  com FBA ligado ou DUALSRC o estado efetivo não muda. Replay idêntico com `PS2X_FBA=0` e `=1`. O sítio de
  blend cai de 7.960 para 7.222 chamadas no replay; na luta, `geomRun` cai de 3.634 para 2.679 flushes
  reais/s (~22% após normalizar pelos comandos das cenas), e o total cai de 173 para 148 por quadro. O FPS
  segue no teto de 60 no Linux, sem ganho de FPS declarado. Medida no console pendente.
- **Estatísticas do `[glhoist]` publicadas por chamada (`0b35018`):** a amostragem atribuiu 4% das amostras
  da thread de renderização aos dois `fetch_add` globais por run (~54 mil runs/s na luta). Os totais agora são
  locais e publicados uma vez no final. Replay idêntico, ainda com 725 comandos e 7.276 triângulos içados;
  `geomRun`, normalizado pelos comandos, caiu ~6,8% na luta. Evitar a cópia de `batchView` nos runs içados
  também foi testado, mas foi neutro dentro da variação e descartado. Medida no console pendente.
- **Guardas dos lookups DATE:** A/B no mesmo binário deu apenas ~2% no `render(GL)` do replay e resultado
  inconsistente nas lutas; mudança descartada.
- **Escrita direta de vértices empacotados:** especializar `rlPs2xEmitVertex` sem as checagens de overflow por
  vértice preservou os pixels, mas o A/B no mesmo binário ficou em 0,735 ms/quadro desligado contra 0,745 ms
  ligado no replay e a luta foi inconclusiva. Mudança descartada; o caminho continua usando os setters comuns.
- **Cache de hot-call do dispatcher, de 512 para 4096 entradas:** guest de 6,37 para 6,20 ms, dentro da
  variação entre execuções da baseline (6,20 a 6,37 ms). Descartada.
- Desligar sampler, censos e frameprof não mudou o FPS de forma relevante. Não há correção escondida em
  `settings.toml` nem em `ps2x_env.txt`; escala 3, 60 fps e volumes são defaults compilados no PS5.

O cruzamento de classe por sítio de flush numa luta do Linux (40 s, depois das mudanças acima):

| Classe | Laço | Flushes | Sítios |
|---|---|---|---|
| `geomRun` | 60% | 32% | blend, TCC |
| `composite` | 19% | 11% | blend, `endMode`, passagem crua |
| `effectTri` | 10% | 2% | blend |
| `effectSpr` | 5% | 19% | blend, `endMode` |
| `decal` | 3% | 2% | `endMode`, blend |
| `hud2d` | 2% | 32% | `[datebin]`, blend |
| `geomOne` | 1% | 2% | blend |

Dois limites da leitura. Um flush sem vértices pendentes não chega ao driver. E o `[datebin]` faz três
submissões reais por snapshot, mais uma vazia, então trocar os três flushes explícitos por dois não
ganharia nada no console; o que custava ali era o número de snapshots (~53/quadro antes de `898e715`,
~10/quadro depois).

O travamento intermitente do loading continua sem causa estabelecida. A caixa `savedata/notify.request`
aceita `threads` desde `4837653`; numa ocorrência, deixar o title aberto e gravar esse pedido registra as
threads e os objetos pelos quais esperam.

O dump de 9 de dezembro em `m34` saiu durante o boot, antes de `MAIN_MENU`. A mesma sessão passou
pelas leituras do duelo (`0x1008`, `0x1288`, `0xa7986`) e chegou à luta. O dump não sustenta a
hipótese de que as threads de som tenham travado o loading. No caso anterior relatado no minigame,
as leituras observadas pararam antes de `0xa7986`; essa é a janela a capturar no próximo travamento
do duelo NTSC-U.

O log anterior de `m33` contém uma falha separada: ainda no boot, `GAME=0` e o perfil
repete o grupo `0x26cd00`, associado no código à espera de confirmação do serviço de áudio.
O perfil agrupa endereços, então não identifica sozinho a instrução que parou. O A/B no Linux
com `PS2X_BT3_SNDACK=0/1` chegou à luta nas duas execuções e não reproduziu o bloqueio;
o contorno segue desativado por padrão.

## Estimativa refeita

Estimativas minhas, a partir do que rodou no console em 2026-12-07.

| Fase | Antes | Agora | Por quê |
|---|---|---|---|
| 2: boot | 3 dias a 2 semanas | fechada | Levou dois dias de testes no console |
| 3: jogo de pé | 2 a 3 semanas | 1 semana | Input e áudio funcionam; restam overlay, saves e FMV |
| 4: desempenho e imagem | 2 a 6 semanas | 2 a 5 dias | Luta a 52–56 fps; 60 depende de cortar ~3 ms por quadro na thread de renderização |
| 5: release | 1 semana | 1 semana | Sem mudança |

O renderer Vulkan deixou de ser a saída prevista: o gargalo medido é chamada ao driver e trabalho de
CPU por comando, e os dois cedem a fusão de draws.
