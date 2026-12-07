# Testar o BX-MINE no PS4

Esta entrega contém um PRX compilado de verdade. A estrutura do binário e os
símbolos do GoldHEN passaram na inspeção estática. Ele ainda não foi carregado
em um PS4; descoberta LAN, autenticação e entrada sem PSN/PS Plus seguem sem teste.

Alvo deste binário: **Minecraft CUSA00265, APP_VER 03.43**. O código confere esses
valores no `param.sfo` do jogo. O servidor na Falix usa Bedrock 1.26.34.3.

## 1. Conferir o carregamento

1. Feche o Minecraft. Ative o carregamento de plugins nas configurações do GoldHEN.
2. Faça uma cópia de `/data/GoldHEN/plugins.ini` antes de editar.
3. Por FTP ou USB, coloque `bx-mine.prx` em
   `/data/GoldHEN/plugins/bx-mine.prx`.
4. Na seção `[CUSA00265]` do seu `plugins.ini`, acrescente esta linha, preservando
   as outras entradas:

   ```ini
   [CUSA00265]
   /data/GoldHEN/plugins/bx-mine.prx
   ```

   Se a seção já existir, acrescente apenas o caminho, sem duplicar a seção.
5. Copie `bx-mine.ini.example` para `/data/bx-mine.ini`, mantendo
   `enabled=false` nesse primeiro teste.
6. Abra o Minecraft, espere cerca de 10 segundos e consulte `/data/bx-mine.log`.
   O resultado esperado é `plugin-loaded-experimental` seguido de `disabled`.
   Isso comprova apenas que o módulo chegou ao ponto de leitura do INI.

## 2. Conferir a ponte e o mundo

1. Confirme no painel Falix que o BX-MINE está ligado. Use o botão Iniciar da
   própria Falix se necessário; a chave da API do site não é necessária para
   este teste. O plano gratuito pode hibernar quando está vazio.
2. Consulte o IPv4 local real do PS4 em suas configurações de rede.
3. No site BX-MINE, abra **Configurar plugin**, preencha esse IPv4, marque
   **Ativar a ponte experimental** e baixe o INI.
4. Feche o jogo e substitua `/data/bx-mine.ini` pelo arquivo gerado.
5. Abra Minecraft e confira o log. `relay-listening-experimental` indica somente
   que a ponte conseguiu escutar a porta local. Procure o mundo na lista LAN,
   se esse menu estiver disponível, e tente entrar.
6. Anote a mensagem exata exibida e guarde o log para avaliação. Estar listado
   ou receber um pong não comprova login ou jogabilidade.

O destino atual é `167.235.93.185:24919`. É o IP do jogo na Falix, não o endereço
HTTPS do site. A Falix usa IPv4 dinâmico; confira o endereço no painel se mudar.

## Ler o resultado

| Log | O que significa |
| --- | --- |
| plugin-loaded-experimental | O loader chamou a função de carga |
| disabled | INI lido com a ponte desativada |
| title-or-update-mismatch | Título ou APP_VER diferente do alvo, ou param.sfo não pôde ser lido |
| config-missing-or-invalid | Falta INI ou um dos valores é inválido |
| thread-failed / socket-failed | Não foi possível iniciar a thread ou o socket |
| port-in-use | Falha ao vincular a porta local; ela pode estar ocupada pelo jogo |
| relay-listening-experimental | Socket da ponte aberto; falta testar descoberta e entrada |
| session-opened | Um pacote inicial RakNet permitido chegou à ponte |

Se o próprio jogo bloquear a lista LAN sem PSN, o plugin não remove esse bloqueio.
A ponte não modifica a autenticação Microsoft. Não existe resultado confirmado
para essa combinação de jogo, firmware e GoldHEN.

## Desativar

Feche o Minecraft e remova somente a linha do BX-MINE de `plugins.ini`. Outra
opção é manter o módulo e voltar `enabled=false`. Preserve os demais plugins.
Não há modificação de saves ou dos arquivos do jogo no código do BX-MINE.

Para relatar o teste, informe firmware, GoldHEN, CUSA/APP_VER, as mensagens no
Minecraft e `/data/bx-mine.log`, retirando dados pessoais. Não envie chave Falix.
