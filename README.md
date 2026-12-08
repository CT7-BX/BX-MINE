# BX-MINE 0.1 — Minecraft 26.34 no PS4

**Site publicado:** [Abrir BX-MINE](https://bx-mine.4rt949zpj8.workers.dev/)

O painel, tutorial e downloads estão disponíveis. O mundo BX-MINE foi instalado
na Falix e iniciou com Bedrock 1.26.34.3 em 07/12/2026. O plugin PS4 continua
experimental: há um PRX compilado com verificações estáticas, ainda sem teste
no console. O estado atual exige consulta à host.
Veja [como o site é publicado](docs/PUBLICACAO.md).
Veja [a integração Falix e o teste pendente no PS4](docs/FALIX.md).
**[Baixar kit experimental PS4](https://bx-mine.4rt949zpj8.workers.dev/downloads/BX-MINE-PS4-teste-v0.1.1.zip)** ·
[Instalação e resultados esperados](docs/INSTALAR-PS4.md)

Plataforma experimental para preparar um servidor privado e uma ponte de rede
carregada pelo GoldHEN junto do Minecraft.

**Alvo informado pelo usuário:** CUSA00265 / aplicativo 03.43 / Minecraft Bedrock 26.34.

## Escopo inicial

Esta primeira fase será dedicada a **um único servidor escolhido pelo proprietário**,
priorizando uma host gratuita. Adicionar outros servidores fica para uma fase futura.
O plano e as verificações pendentes estão em [docs/PLANO.md](docs/PLANO.md).
O site gera configuração somente para o destino atual do BX-MINE na Falix.
O código C continua configurável por INI e não oferece suporte a domínio/DNS.

## Estado real

| Componente | Entrega |
| --- | --- |
| Site | Painel publicado, configuração INI/JSON, tutorial e integração oficial Falix para um servidor |
| API Falix | Adaptador implementado e testado com fixtures; falta chave autorizada para validar chamadas reais |
| Backend | Serviço Python executável, controle do BDS, consulta RakNet, logs e backups |
| Ponte de rede | Código C compartilhado entre o teste local e o adaptador do PS4 |
| Plugin PS4 | PRX compilado; formato SELF e exports Orbis verificados; sem teste no console |
| Servidor Minecraft | Instalado na Falix, Bedrock 1.26.34.3; inicialização confirmada; hiberna sem jogadores |
| Entrada sem PSN/PS Plus | Não demonstrada; esta versão não modifica autenticação |
| Firmwares testados no PS4 | Nenhum |

O painel não executa o mundo. Ele pode administrar o backend instalado em
uma VPS com rede UDP e armazenamento persistente. Uma página estática ou um Worker
HTTP não substitui o processo do Bedrock Dedicated Server.

## Abrir o site e backend localmente

Requer Python 3.9 ou superior, sem bibliotecas externas:

```sh
python3 server/app.py
```

Abra `http://127.0.0.1:8080`. O token administrativo é gerado em
`server/data/admin-token.txt`, com permissão 0600, e não é impresso nos logs.
Na aba **Conectar hospedagem**, informe a URL local e esse token. A consulta
mostrará o servidor como não instalado até que os arquivos reais existam.

O gerador de configuração também funciona sem backend. Endereços e configuração
ficam no armazenamento local do navegador; o token fica somente na sessão.
O site não lê nem instala arquivos do PS4 automaticamente.

## Hospedar o mundo

1. Prepare uma VPS Linux x86-64 capaz de executar o BDS. Não há provisionamento
   de VPS nem cobrança automatizada neste projeto.
2. Obtenha o servidor pelo canal oficial da Mojang. **Não use `latest` para este
   cliente antigo.** Primeiro identifique e teste uma build que aceite o protocolo
   anunciado pelo Minecraft 26.34. A 26.34 é um hotfix de console; não é assumida
   a existência de um download Linux com exatamente esse número. Essa seleção
   ainda não foi validada neste projeto.
3. Extraia os arquivos oficiais em `server/bedrock/`. O executável deve se chamar
   `bedrock_server`. Conceda a ele permissão de execução.
4. Copie `server/server.properties.example` para
   `server/bedrock/server.properties`. Configure `allowlist.json` de acordo com
   a documentação da Mojang. O exemplo mantém autenticação ativada e allowlist.
5. Copie `server/env.example` para `server/.env`, edite a origem HTTPS do painel
   e leia os termos do BDS antes de definir `BX_ACCEPT_EULA=true`.
6. Usando Docker Compose, dê ao usuário 10001 acesso às pastas `data`, `bedrock`
   e `backups`, então execute `docker compose up --build -d` na raiz.
7. Configure Caddy ou outro proxy HTTPS na VPS para `127.0.0.1:8080`.
   `server/Caddyfile.example` é um exemplo, não um domínio registrado.
8. Libere a porta do jogo, por padrão **19132/UDP**. A API HTTP do Compose fica
   vinculada a loopback e deve ser exposta apenas pelo proxy HTTPS.
9. Conecte o backend no site e inicie o servidor. **Processo iniciado** significa
   apenas que o executável abriu; **Respondendo** exige uma resposta RakNet real.
   Compare versão/protocolo e teste a entrada no mundo.

O backend inicia o BDS por ação autenticada no painel. O mundo não inicia
automaticamente ao reiniciar o container nesta primeira versão. Backups são
ZIPs locais na VPS, feitos após uma parada limpa, e não são publicados na web.
Uma rotina de cópia para outro armazenamento ainda não foi implementada.

## Ponte de rede experimental

O código usa APIs de rede, sem offsets de firmware, patches de kernel ou alterações
em saves. O adaptador PS4 verifica `TITLE_ID` e `APP_VER` no `param.sfo` antes de
iniciar uma thread, espera a inicialização da rede pelo jogo e lê
`/data/bx-mine.ini`.

A ponte tenta receber descoberta RakNet na porta local 19132, abre um socket
upstream separado para cada origem e encaminha datagramas ao IPv4 configurado.
Pongs válidos têm a porta anunciada reescrita para a porta da ponte. Somente
loopback e o IP do console configurado podem usá-la. Há limites de sessões,
pacotes e tamanho, e sessões ociosas expiram. O código não implementa um servidor
Minecraft nem decodifica o protocolo completo do jogo.

### Limitações que precisam de teste no PS4

- A lista LAN pode continuar bloqueada pelo próprio jogo sem PSN.
- A descoberta da própria máquina e a entrega de broadcast dentro do processo
  precisam ser verificadas. Teste UDP entre processos no Mac não comprova isso.
- Se o Minecraft já ocupar a porta 19132, a ponte retorna `port-in-use`; ela
  **não** reutiliza o socket nem tenta tomar a porta do jogo.
- Conexão remota pelo BDS pode exigir identidade Microsoft mesmo com
  `online-mode=false`. O exemplo mantém `online-mode=true`. Não há remoção de
  autenticação, relay autenticado de longa distância ou túnel privado neste pacote.
- Atualizações com outro transporte, como NetherNet, não são suportadas por esta
  ponte RakNet. Não há atualização automática do Minecraft ou do servidor.
- O plugin foi compilado e verificado estaticamente, mas não foi carregado,
  medido ou testado em PS4 real.
  Não se declara nenhum firmware compatível com BX-MINE.

### Compilação local da ponte

```sh
make -C plugin host
plugin/build/bx-relay plugin/bx-mine.ini.example
```

O exemplo fica desativado por padrão. Para um teste controlado, copie-o, configure
IPv4s/portas reais e defina `enabled=true`. Para uso entre dispositivos, o IP
`console_ip` é a origem permitida. O host de teste não é necessário na proposta
final, mas é útil para verificar o transporte antes do PS4.

### Compilar o plugin PS4

Requer OpenOrbis PS4 Toolchain, LLVM com `ld.lld` e o CRT compilado do
GoldHEN Plugins SDK. Defina os caminhos das instalações:

```sh
export OO_PS4_TOOLCHAIN=/caminho/OpenOrbis-PS4-Toolchain
export GOLDHEN_SDK=/caminho/GoldHEN_Plugins_SDK
make -C "$GOLDHEN_SDK"
make -C plugin ps4
```

O Makefile usa `clang` e `ld.lld` no PATH. Em macOS, a instalação LLVM deve permitir
emitir ELF x86-64 e a ferramenta `create-fself` do OpenOrbis deve executar no host.
Saída esperada após uma compilação real: `plugin/build/bx-mine.prx`.
Uma compilação real foi concluída em macOS arm64 com Apple Clang 21,
OpenOrbis 0.5.4, CRT do GoldHEN SDK e LLD 19.1.7 fornecido pelo Zig 0.14.1.
Para repetir com downloads oficiais e verificação de integridade:

```sh
python3 scripts/build-ps4.py
python3 scripts/package-ps4.py
```

O script prepara as dependências em `.release/toolchains`, sem instalação global.
Em hosts diferentes de macOS arm64, LLVM com `ld.lld` deve estar instalado.
O manifesto publicado contém SHA-256 do PRX e dos arquivos de código-fonte.

### Instalação de uma build experimental

O kit disponível já contém o PRX compilado. Use o procedimento detalhado em
[docs/INSTALAR-PS4.md](docs/INSTALAR-PS4.md); comece com a ponte desativada.

1. Feche o Minecraft e faça backup de `/data/GoldHEN/plugins.ini`.
2. Transfira `bx-mine.prx` para `/data/GoldHEN/plugins/`.
3. Mescle o conteúdo de `plugin/plugins.ini.fragment` na seção `[CUSA00265]`.
   Preserve os demais plugins; não substitua o INI inteiro pelo fragmento.
4. Gere o INI no site e transfira-o para `/data/bx-mine.ini`.
5. Ative o carregamento de plugins no GoldHEN e abra Minecraft.
6. Procure o mundo na lista LAN e consulte `/data/bx-mine.log`.
7. Para reverter, feche o jogo e remova apenas a entrada do BX-MINE ou defina
   `enabled=false`. Os arquivos do jogo e saves não são alterados pelo código.

## Firmwares

O objetivo é suportar diferentes firmwares mediante APIs de userland e o loader
de plugins do GoldHEN. `dist/compatibility.json` separa a lista de uma release
oficial consultada, candidatos adicionais e testes próprios. O suporte do HEN
não comprova que o Minecraft 26.34 execute nesse firmware; backports podem ser
necessários. Não há promessa de suporte a toda versão entre dois números.

## API

| Rota | Autenticação | Uso |
| --- | --- | --- |
| GET /api/status | Consulta pública limitada | Processo, resposta RakNet e estado de validação |
| GET /api/logs | Bearer token | Últimas 300 linhas do BDS |
| GET /api/config | Bearer token | Configuração persistida da ponte |
| POST /api/config | Bearer token | Validar e salvar JSON da ponte |
| POST /api/control | Bearer token | `start`, `stop` ou `backup` |
| GET /api/backups | Bearer token | Nomes e tamanhos dos backups locais |

Não há execução de comandos arbitrários ou upload de executáveis pelo painel.
Somente o BDS instalado pelo administrador pode ser iniciado. O token do painel
não deve ser colocado no INI do PS4.

## Verificação

```sh
make -C plugin host
python3 -m unittest discover -s tests -v
node --check dist/app.js
node tests/check-web.cjs
clang -std=c11 -D_POSIX_C_SOURCE=200809L -D_DARWIN_C_SOURCE -Wall -Wextra -Werror -fsanitize=address,undefined plugin/source/bridge.c tests/bridge_unit.c -o /tmp/bx-bridge-unit
/tmp/bx-bridge-unit /tmp/bx-unit-config.ini
```

Os testes fazem tráfego UDP real entre clientes de teste e a ponte, incluindo
reescrita de portas e isolamento de sessões, e testam autenticação/configuração,
respostas RakNet e backup. O teste de processo usa um processo fixture, não BDS.
Nenhum desses testes comprova login ou jogabilidade em um PS4.

O relatório de verificações e bloqueios da entrega inicial está em
`docs/VALIDACAO.md`. A publicação posterior do painel na Cloudflare está descrita
em [docs/PUBLICACAO.md](docs/PUBLICACAO.md). A distribuição também inclui uma
versão HTML independente para abrir diretamente no navegador. Ela pode gerar
configurações sem hospedagem; o controle de mundo exige o backend real.

## Fontes

- https://github.com/GoldHEN/GoldHEN_Plugins_Repository
- https://github.com/GoldHEN/GoldHEN_Plugins_SDK
- https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain
- https://github.com/jhead/phantom
- https://learn.microsoft.com/en-us/minecraft/creator/documents/bedrockserver/server-properties
- https://www.minecraft.net/en-us/download/server/bedrock
- https://feedback.minecraft.net/hc/en-us/articles/47592941525517-Minecraft-Bedrock-Edition-26-34-35-Hotfix-Changelog

Projeto independente, sem vínculo com Mojang, Microsoft ou Sony.

## Auto Power 0.2.0 experimental

O configurador e o plugin agora incluem pedido de início ao abrir Minecraft.
A política da Falix continua responsável por desligar o mundo vazio.
Ativação: https://bx-mine-power.4rt949zpj8.workers.dev/ .
Consulte [AUTO-POWER.md](docs/AUTO-POWER.md). O novo pacote será publicado
em Releases após os testes; o teste real no PS4 e a ativação com a chave
do proprietário são etapas separadas.
