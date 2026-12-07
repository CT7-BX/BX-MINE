# Verificação da entrega 0.1

## Atualização: build experimental PS4 0.1.1

Em 07/12/2026 foi concluída uma compilação real com OpenOrbis 0.5.4, CRT do
GoldHEN SDK, Apple Clang 21 e LLD 19.1.7 (Zig 0.14.1), em macOS arm64.
O PRX tem 54.784 bytes. O manifesto `dist/downloads/bx-mine-build.json` registra
SHA-256, fontes e resultado das verificações estáticas: ELF x86-64, tipo Orbis
dynamic library, símbolos de carga/descarga e metadados do loader, magic SELF e
tamanho do arquivo. Nenhuma dessas verificações executa o plugin em um PS4.

O teste UDP host passou nas etapas de duas sessões reais, eco de datagramas,
reescrita de portas e sockets upstream separados após trocar a espera fixa por
espera pelo sinal de prontidão da ponte. O subteste de origem 127.0.0.2 foi
pulado por não haver esse alias configurado no Mac. Foram executados também os
seis testes Python restantes, o teste C com ASAN/UBSAN e os testes web/Falix.

O site foi publicado na Cloudflare, o BDS 1.26.34.3 foi instalado e iniciou na
Falix, e um kit PRX com instruções foi preparado. O controle autenticado pelo
site aguarda a criação autorizada de uma chave. A API não foi testada com chave
real. O relato abaixo é histórico, anterior a essas entregas.

## Executado neste ambiente

- Compilação da ponte host em C11 pelo Clang, com `-Wall -Wextra -Werror`.
- Verificação de sintaxe do JavaScript pelo Node.
- Testes das funções do site em um DOM de teste: validação de URL, bloqueio de
  credenciais em URLs, rejeição de injeção no INI, geração de configuração e
  controles desabilitados sem backend. Isso não substitui teste de renderização.
- Seis testes Python aprovados: autenticação e persistência de configuração,
  rejeição de origens, estado sem simulação, comandos limitados, bloqueio de
  caminhos fora do site, backup ZIP, rejeição de links simbólicos, ciclo de um
  processo fixture e reinício após backup, parsing e validação de Pong/config.
- Um executável C de teste rodou com AddressSanitizer e UndefinedBehaviorSanitizer:
  parsing IPv4, configuração, pacotes truncados, magic e reescrita de porta do Pong.

## Não validado

- Teste UDP de duas sessões: incluído, mas pulado porque o ambiente nega bind de
  portas locais (`PermissionError: Operation not permitted`).
- Prévia HTTP local: bloqueada pela mesma restrição de portas.
- Prévia pelo arquivo local: o navegador recusou o protocolo `file:`. Não foi
  realizada inspeção visual ou validação de interação em navegador real.
- Publicação: o envio de fonte pelo fluxo do site falhou porque o ambiente não
  conseguiu resolver `git.chatgpt-team.site`. O site não foi publicado.
- Compilação PS4: `make -C plugin ps4` parou na verificação do SDK ausente.
  Não foi criado um PRX.
- Bedrock Dedicated Server real: nenhum executável oficial instalado ou iniciado.
  O teste de processo usa fixture, não um servidor Minecraft.
- Compatibilidade de protocolo do cliente 26.34 com uma build Linux do BDS.
- Descoberta LAN no mesmo processo do Minecraft no PS4.
- Entrada sem PSN, sem conta Microsoft ou sem PS Plus.
- Funcionamento em qualquer firmware de PS4; a matriz de testes permanece vazia.

Um painel publicado ou uma ponte compilada para Mac não comprovam que o servidor
de jogo esteja hospedado nem que o cliente PS4 consiga entrar.
