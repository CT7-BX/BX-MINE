# Verificação da entrega 0.1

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
