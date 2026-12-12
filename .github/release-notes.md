## BT3-Recomp para PS5

Port nativo experimental de *Dragon Ball Z: Budokai Tenkaichi 3* para PS5 com jailbreak.
O jogo inicia diretamente no console, com suporte a DualSense, áudio e memory card.

**Nenhum jogo, ISO ou executável recompilado é distribuído nesta release.** O executável
contém código gerado a partir do disco do próprio jogador e precisa ser compilado localmente.
É necessária uma imagem da versão americana **SLUS-21678**.

### Compilar no Linux

Use um computador Linux x86-64 com as dependências descritas no
[guia do PS5](https://github.com/lucasliet/BT3-Recomp/blob/main/docs/ps5/README.md).
Baixe o código-fonte desta release e, na raiz do repositório, execute:

```sh
uv run --no-project python games/bt3/setup.py /caminho/para/bt3-usa.iso --gen-only
scripts/ps5/setup-toolchain.sh
scripts/ps5/build-gl-sdk.sh
bash scripts/ps5/build-mpeg2-sdk.sh
scripts/ps5/configure.sh
cmake --build build-ps5 --target ps2x_ps5_title -j "$(nproc)"
scripts/ps5/stage-game-data.sh /caminho/para/bt3-usa.iso
```

O último comando prepara `dist/ps5/PPSA91678/`, incluindo a ISO em
`data/game.iso` e os arquivos necessários extraídos do disco. Não compartilhe essa
pasta: ela contém o jogo.

### Instalar no PS5

Com FTP e ShadowMountPlus ativos, feche completamente o jogo no console e execute:

```sh
scripts/ps5/deploy.sh <ip-do-ps5> dist/ps5/PPSA91678
```

Os arquivos vão para `/data/homebrew/PPSA91678/`; a ISO fica em
`/data/homebrew/PPSA91678/data/game.iso`. O script solicita um rescan ao
ShadowMountPlus. Aguarde e abra **BT3 Recomp** na seção de jogos. Preserve a pasta
`savedata/` ao reinstalar. O [guia do PS5](https://github.com/lucasliet/BT3-Recomp/blob/main/docs/ps5/README.md)
inclui a configuração de áudio e diagnóstico usada nos testes.

Para atualizar apenas o executável, sem reenviar a ISO:

```sh
scripts/ps5/deploy.sh --eboot-only <ip-do-ps5> dist/ps5/PPSA91678
```

Consulte o [guia do PS5](https://github.com/lucasliet/BT3-Recomp/blob/main/docs/ps5/README.md)
para requisitos, controles e limitações. Travamentos intermitentes no boot ou carregamento
e uma falha ocasional de música ainda estão em investigação.

### Verificações da release

No PS5, foram verificados o carregamento do save, a abertura, a navegação no painel
de configuração e as lutas 1P vs COM e COM vs COM.

A CI verifica o código sem conteúdo do jogo e compila as ferramentas e o runtime nas
plataformas suportadas. O title completo depende da ISO e deve ser compilado localmente.
