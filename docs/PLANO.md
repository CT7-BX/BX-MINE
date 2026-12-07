# Primeira fase: um servidor

## Decisões do projeto

- Cliente-alvo: Minecraft Bedrock 26.34, CUSA00265, atualização 03.43.
- PS4 com GoldHEN e intenção de funcionar sem PSN/PS Plus.
- Priorizar hospedagem gratuita; nenhum serviço pago foi contratado.
- Um único servidor definido pelo proprietário. Lista pública de servidores e
  inclusão de destinos pelos jogadores ficam fora desta fase.
- Buscar diferentes firmwares com suporte a plugins, sem presumir compatibilidade
  nem reutilizar offsets de outras versões do Minecraft.

## Caminho de teste

1. Conferir no painel de uma host gratuita a disponibilidade de Bedrock nativo que
   aceite o cliente 26.34. Falix é o primeiro candidato pesquisado; a disponibilidade
   da versão antiga não foi confirmada. Aternos e FreeMcServer são alternativas
   condicionadas à mesma verificação.
2. Registrar o domínio, porta e versão anunciados pelo único servidor escolhido.
   O endereço definitivo ainda não foi informado.
3. Confirmar a entrada em um mundo real com um cliente compatível antes de atribuir
   qualquer falha ao plugin do PS4.
4. Implementar resolução DNS no adaptador PS4 e o perfil do único destino. A 0.1
   aceita apenas IPv4 numérico; isso precisa mudar para hosts com IP dinâmico.
5. Investigar a descoberta LAN e os requisitos de autenticação do Minecraft 03.43.
   Há referências de patches em versões antigas, mas elas não comprovam suporte
   ao executável atual e não devem ser aplicadas diretamente.
6. Compilar o PRX e testar no console: carregamento, menu LAN, conexão, saída do
   jogo, reconexão e preservação do funcionamento normal sem o plugin.

## Limites da 0.1

Nenhum PRX foi compilado, nenhum firmware foi validado e a entrada sem PSN/PS Plus
não foi demonstrada. Publicar este repositório não hospeda o mundo nem valida a
compatibilidade com uma host. O backend Python é para uma máquina sob controle
do administrador; não é uma integração automática com painéis de hosts gratuitas.

## Referências pesquisadas

- Falix, Bedrock nativo e planos: https://guides.falixnodes.net/game-servers/minecraft-bedrock-and-crossplay
- Aternos, transporte Bedrock: https://support.aternos.org/hc/en-us/articles/39155890785053-NetherNet-protocol-Minecraft-Bedrock-Edition
- Geyser, versões atuais: https://geysermc.org/wiki/geyser/supported-versions/
- FreeMcServer, plano gratuito: https://freemcserver.net/free-minecraft-server-hosting-europe
- GoldHEN, código LAN da versão antiga 02.35: https://github.com/GoldHEN/GoldHEN_Cheat_Repository/blob/main/json/CUSA00265_02.35.json
