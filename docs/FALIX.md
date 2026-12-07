# BX-MINE na Falix

Servidor 3602631, console: https://client.falixnodes.net/server/3602631/console

Instalação e início observados no painel em 07/12/2026 às 11:28:38 UTC:
Bedrock 1.26.34.3, mundo BX-MINE, sobrevivência, dificuldade normal.
O endereço observado foi 167.235.93.185:24919; o IP é dinâmico. O registro de
instalação não representa uma consulta de disponibilidade atual.

## Controle no site

O Cloudflare Worker inclui um adaptador para a API oficial Falix v2. Nenhum
Minecraft é executado no Worker. Somente o servidor 3602631 é acessível pelo
adaptador, com três rotas:

| Rota BX-MINE | Operação na Falix | Permissão |
| --- | --- | --- |
| GET /api/falix/status | GET /servers/3602631/console/status | servers:read |
| GET /api/falix/logs | GET /servers/3602631/console/log?lines=40 | servers:logs:read |
| POST /api/falix/power | POST /servers/3602631/power | servers:power |

O corpo da ação aceita apenas `action` igual a `start`, `stop` ou `restart`.
Não há rota para comandos arbitrários, trocar servidores, kill, excluir,
reinstalar ou restaurar backups. Ações enviam uma chave de idempotência à host.
Resposta 202 significa solicitação aceita, não inicialização concluída.

O proprietário informa uma chave Falix na página publicada. A chave atravessa o
Worker por HTTPS e segue somente para o endpoint oficial fixo. Fica na memória
da aba, não no localStorage, sessionStorage, repositório, INI ou segredo do
Worker. Recarregar a página exige nova conexão. Respostas privadas não usam cache.
Não é criada uma chave automaticamente. Não publique chaves no GitHub ou no chat.

Use as permissões personalizadas acima, sem acesso a cobrança, arquivos ou
exclusão. As permissões da chave podem alcançar outros servidores da conta;
a restrição ao servidor 3602631 é aplicada pelo adaptador BX-MINE. Não se declara
que uma chave estática seja restrita a esse servidor pela própria Falix.

Falix pode exigir verificação no navegador ao iniciar um servidor gratuito.
O site apresenta somente links HTTPS no domínio oficial da host para essa etapa.
Não repete a ação automaticamente. Logs podem vir vazios quando não existe
arquivo persistido; nesse caso use o console. O estado da API é o processo da
host, não uma verificação RakNet nem prova de autenticação no Minecraft.

Backups em nós gratuitos podem exigir o painel; o site oferece um link direto.
Não enviamos comandos de backup à API nem anunciamos um backup concluído.

## Configuração para o PS4

No gerador, o destino é fixo no IPv4/porta acima. Preencha o IP local real do
console. O INI permanece desativado por padrão. Importações para outros destinos
são rejeitadas. Se a Falix mudar o IP, atualize `dist/server-profile.json`,
os valores de destino em `dist/app.js` e os textos em `dist/index.html`, teste e
publique antes de regenerar o INI.

A instalação da host não valida a ponte. O PRX já foi compilado com o SDK e verificado estaticamente. Falta
carregá-lo no console e testar descoberta LAN, transporte, autenticação e entrada.
Veja [INSTALAR-PS4.md](INSTALAR-PS4.md).
Não há conexão automática ao PS4 pelo site ou pelo acesso à conta Falix.

No teste real, anote firmware, versão do GoldHEN, CUSA/APP_VER, versão exibida
pelo jogo, visibilidade do menu LAN, aparição do mundo e mensagem exata ao
entrar. Copie `/data/bx-mine.log`, removendo dados pessoais antes de compartilhar.
`port-in-use` significa que a ponte não conseguiu usar a porta local; ela não
assume o socket ocupado pelo jogo. Nenhuma entrada sem PSN/PS Plus foi demonstrada.

## Testes e publicação

```sh
node --check dist/app.js
node tests/check-web.cjs
node tests/check-falix.mjs
python3 scripts/package.py --output-dir .release/package
python3 scripts/build-web-worker.py
node tests/check-web-worker.mjs
```

Os testes Falix usam respostas de teste baseadas no OpenAPI oficial e verificam
isolamento de origem e servidor, autenticação, validação das ações, links de
verificação, idempotência e remoção da chave dos erros/logs. Até autorizar uma
chave, não há teste autenticado real nem comando enviado pelo site à host.

Referências consultadas em 07/12/2026:

- https://client.falixnodes.net/api/v2/openapi.json
- https://client.falixnodes.net/api/v2/llms.txt
- https://guides.falixnodes.net/workflow/api-keys
