# BX-MINE Auto Power — 0.2.2 experimental

O plugin solicita o início do servidor BX-MINE na Falix ao abrir Minecraft.
O desligamento quando vazio fica a cargo da política nativa da Falix. Não existe
comando automático de stop, jogador fictício, pinger ou renovação de tempo neste
serviço. Estar no menu de Minecraft não conta como estar conectado ao mundo.

## Ativar

1. Abra https://bx-mine-power.4rt949zpj8.workers.dev/ pelo celular ou computador.
2. Informe uma chave Falix com servers:read e servers:power. Gere um acesso.
   A chave da host será guardada cifrada no serviço; ela não vai para o console.
3. Coloque o arquivo bx-mine-power.ini na raiz de um pendrive.
4. Instale o PKG BX-MINE Config 0.2.2 e abra com Minecraft fechado.
5. Use Mais opções → Automação → Importar USB.
6. Use Instalar tudo para instalar o PRX desta versão. A configuração da ponte
   permanece desativada no primeiro teste, mas o Auto Power funciona de forma
   independente quando seu próprio INI estiver ativado.
7. Ative Enable Plugin Loader no GoldHEN, se necessário. Abra Minecraft
   CUSA00265 / APP_VER 03.43 e aguarde o carregamento do plugin.

Cada console precisa do arquivo de acesso importado. Quem tem esse arquivo pode
pedir o início do servidor, então guarde-o em privado. É possível gerar até
16 acessos e revogar todos pelo mesmo site. Não envie sua chave Falix no chat,
em issues ou no repositório.

## Comportamento

- Um pedido por abertura de Minecraft; não é enviado heartbeat de permanência.
- Se já está ligado ou iniciando, não reinicia e não envia outro start.
- Pedidos simultâneos são reunidos por um coordenador persistente por servidor.
- Há intervalo mínimo de três minutos entre tentativas de start. Resultados
  recentes também são reaproveitados para reduzir consultas à host.
- Se a Falix exigir verificação, o log informa para abrir o painel. A automação
  não resolve o desafio nem o repete em loop. O servidor não fica disponível
  apenas porque uma resposta 202 foi recebida: isso significa pedido aceito.
- Enquanto jogadores estão conectados, a política da própria Falix administra
  a permanência. Sem jogadores, a host aplica seu tempo de inatividade (não é
  desligamento instantâneo no último disconnect). Os tempos podem variar com
  o modo de sono e as condições do plano gratuito.

## Diagnóstico

Abra o Diagnóstico do configurador depois de fechar Minecraft. O log do plugin
fica em /data/bx-mine.log. Eventos relevantes:

| Evento | Significado |
| --- | --- |
| auto-power-not-configured | Falta importar o INI de automação |
| auto-power-disabled | Automação desativada no console |
| auto-power-config-invalid | INI inválido, nenhum pedido enviado |
| auto-power-already-running | A host confirmou o processo ligado |
| auto-power-start-requested-wait-host | Pedido aceito ou operação em andamento |
| auto-power-verification-required-open-falix-panel | Verificação exigida pela host |
| auto-power-device-unauthorized | Acesso revogado ou não cadastrado |
| auto-power-unconfirmed-check-panel | Falha de rede, TLS ou estado não confirmado |

O plugin mantém a verificação TLS ativada e usa contextos de rede próprios.
O funcionamento de HTTPS e o carregamento no jogo ainda precisam ser testados
no PS4; uma incompatibilidade TLS não será resolvida desativando a validação.
Não se promete compatibilidade com todos os firmwares nem entrada sem PSN.

## Desativar e recuperar

No configurador: Mais opções → Automação → Desativar. Para invalidar o acesso,
use Revogar todos os acessos automáticos no site. A configuração local é
salva em /data/bx-mine-power.ini e recebe cópia antes de ser substituída.
Os backups de automação usam a pasta power-* dentro de
/data/bx-mine-config/backups/. A restauração geral do configurador continua
cobrindo PRX, bx-mine.ini e plugins.ini; não restaura o acesso de automação.

## Serviço e privacidade

Worker separado bx-mine-power, com Durable Object SQLite por servidor 3602631.
A chave Falix é cifrada com AES-GCM usando uma chave que fica em segredo de
implantação; os acessos de console são armazenados apenas por SHA-256.
O console só pode solicitar start desse servidor. Não há stop, restart, kill,
troca de servidor, comandos de console ou acesso a arquivos pela credencial do
PS4. Logs e traces do serviço ficam desativados para evitar coletar cabeçalhos.
Nenhuma operação de energia acontece antes do cadastro pelo proprietário.

São usados recursos disponíveis no plano gratuito Workers/Durable Objects
SQLite. Os limites gratuitos continuam valendo; não foi contratado um plano.
O serviço não executa Minecraft: o mundo continua na Falix.

## Referências e validação

- https://client.falixnodes.net/api/v2/openapi.json
- https://guides.falixnodes.net/workflow/api-keys
- https://guides.falixnodes.net/start/keeping-apps-online
- https://developers.cloudflare.com/durable-objects/platform/pricing/

Testes usam respostas sintéticas da Falix. Eles não representam início real
da host. A chave de proprietário precisa ser cadastrada para ativar o serviço.
O teste real de ponta a ponta no console continua pendente.
