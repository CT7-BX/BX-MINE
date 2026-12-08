# BX-MINE Config 0.2.3 — instalação pelo próprio PS4

Estado: aplicativo experimental. A compilação só publica o PKG após testes do
instalador, validação interna do pacote e extração com comparação dos arquivos.
Isso não substitui o teste de instalação e execução no console.

## Instalar e configurar

1. Mantenha GoldHEN ativo e feche Minecraft.
2. Copie o PKG para um USB compatível e instale pelo Package Installer do GoldHEN.
3. Abra **BX-MINE Config** na tela inicial.
4. Escolha **Instalar tudo**.
5. Aguarde a mensagem **Arquivos gravados e relidos com sucesso**.
6. Ative **Enable Plugin Loader** no GoldHEN se a opção estiver desligada.
   O aplicativo preserva a configuração global do GoldHEN e não força esse botão.
7. Feche o configurador, abra Minecraft **CUSA00265 / APP_VER 03.43** e espere
   pelo menos 10 segundos. Depois de fechar Minecraft, abra o configurador e use
   **Mais opções → Ponte / backup → Outras opções → Backup / log → Diagnóstico**.

O primeiro teste usa enabled=false. O log esperado contém
plugin-loaded-experimental e disabled. A inicialização do plugin e a entrada
no mundo são etapas diferentes: entrar sem PSN/PS Plus ainda não foi validado.

## O que o aplicativo configura

- Detecta o IPv4 atual do PS4, sem depender de um IP fixo no pacote.
- Instala o PRX embutido em /data/GoldHEN/plugins/bx-mine.prx.
- Gera /data/bx-mine.ini para 167.235.93.185:24919.
- Adiciona a entrada do plugin em [CUSA00265], preservando os demais bytes do
  plugins.ini, incluindo BOM e finais CRLF.
- Faz backup verificado antes de substituir os três arquivos, com CRC32 para
  detectar corrupção antes de restaurar.
- Grava cada arquivo por temporário + rename e confirma o conteúdo por releitura.
- Interrompe a operação se detectar seções duplicadas, caminhos simbólicos nas
  pastas gerenciadas ou arquivo de formato inesperado.
- Em falha de escrita, tenta restaurar imediatamente o estado anterior e informa
  se alguma restauração não pôde ser concluída.

A hospedagem continua sendo a Falix. O PKG não hospeda Minecraft no PS4, não inicia
a host, não altera autenticação e não torna a ponte automaticamente compatível
com o jogo. Se o IP público da host mudar, será necessário atualizar o destino.
Não são alterados saves ou executáveis do Minecraft.

## Ativar ou desativar a ponte

Com Minecraft fechado, use **Mais opções → Ponte / backup → Ativar ponte** para gerar
enabled=true, ou **Mais opções → Ponte / backup → Outras opções → Desativar ponte** para voltar
a enabled=false. Cada operação recebe um novo backup.

Se o plugin registrar port-in-use, ele encerra a ponte em vez de tomar o socket
do jogo. Ativar a opção não resolve esse conflito nem cria uma opção de servidor
que o cliente não disponibiliza.

## Restaurar

**Mais opções → Ponte / backup → Outras opções → Backup / log → Restaurar backup** desfaz a última
operação registrada pelo configurador. Backups ficam em
/data/bx-mine-config/backups/. O arquivo latest aponta para o mais recente.

A restauração recusa sobrescrever um arquivo alterado externamente desde a
operação. Ela própria cria backup, permitindo desfazê-la. Arquivos que não
existiam antes são removidos; os demais são restaurados byte a byte.
Não apague a pasta de backups antes de concluir o teste.

## Compatibilidade e falhas

O aplicativo usa APIs do OpenOrbis e operações comuns de arquivos, sem offsets
de firmware. Isso evita amarrá-lo a uma tabela de endereços, mas não comprova
compatibilidade com todos os firmwares. O GoldHEN e o jogo precisam executar no
console. O plugin continua restrito a CUSA00265 / 03.43.

Se aparecer erro de acesso a /data/GoldHEN, nenhum arquivo instalado será
substituído. Ative GoldHEN e tente novamente; registre a mensagem exata se o
acesso continuar bloqueado. Nenhuma tentativa de alteração de permissões do
kernel é feita pelo aplicativo.

## Reproduzir a compilação

Em Linux com Python 3, clang, lld, git e .NET SDK 8:

    python3 -m unittest discover -s tests -p test_ps4_config.py -v
    python3 scripts/build-config-pkg.py

O script autentica o arquivo do SDK por SHA-256, verifica o PRX embutido e usa
LibOrbisPkg no commit fixado em seu código, com TargetFramework retargetado para
.NET 8. Os binários finais e o manifesto ficam em dist/downloads/.
A compilação não se conecta ao PS4. As dependências ficam em .release/.

Fontes: OpenOrbis PS4 Toolchain e seu exemplo de Message Dialog;
maxton/LibOrbisPkg para geração e validação do PKG. A licença do SDK GoldHEN e
a licença OpenOrbis são incluídas no pacote.

## Auto Power

Esta versão inclui início ao abrir Minecraft. Veja [AUTO-POWER.md](AUTO-POWER.md)
para ativar pelo site e importar o acesso por USB. O desligamento vazio fica
a cargo da política nativa da Falix. Não é feito teste de energia sem a chave
do proprietário, nem teste de entrada no jogo sem validação no PS4.

## Correção 0.2.1: fechamento ao instalar

O relato CE-34878-0 após Instalar tudo motivou o carregamento explícito de
NET e NETCTL antes da primeira consulta do IP. Também foram corrigidos o
fechamento dos diálogos, a leitura estrita do botão e a carga dos serviços
de usuário e diálogo. Isso corrige defeitos identificados no código, mas
não confirma a causa exata do erro no console sem o novo teste.

O log /data/bx-mine-config-startup.log registra as etapas antes e depois das
chamadas de inicialização, consulta do IP e instalação de arquivos. Ele não
registra a chave Falix nem o token de automação. Caso ainda feche, preserve
esse arquivo para identificar a última etapa concluída.

## Correção 0.2.3: as duas opções fechavam o app

O relato da 0.2.1 foi de retorno ao menu do PS4 sem código de erro, tanto em
Instalar tudo quanto em Mais opções. O código anterior descartava uma resposta
válida do botão caso Close ou Terminate retornasse erro. Agora a seleção é
registrada antes da limpeza; erros nessa limpeza não apagam a resposta.
Uma resposta inesperada volta ao menu e não é tratada como pedido de saída.
Sair exige escolher explicitamente Sair. Não se aceita um botão por varredura
ou por tentativa de adivinhar uma estrutura desconhecida.

Há teste que simula erro em Close/Terminate, alteração do resultado na limpeza,
resultado inválido, cancelamento e saída explícita pelo menu real. Esse teste
usa AddressSanitizer e UndefinedBehaviorSanitizer. Ele não substitui o teste
do ciclo de diálogos no PS4; a causa exata no console depende do log.

Ao concluir a instalação, o configurador solicita uma notificação nativa de
arquivos instalados e verificados. O PRX desta versão também solicita uma
notificação BX-MINE 0.2.3 quando o carregador chama plugin_load. Essas mensagens
não afirmam que o mundo esteja acessível. Notificações dependem da aceitação
do sistema e das configurações do console.

Depois de instalar este PKG sobre o anterior, abra Instalar tudo com Minecraft
fechado. Confirme o sucesso na mensagem do configurador antes de testar o jogo.
Ative Enable Plugin Loader no GoldHEN e abra CUSA00265 / APP_VER 03.43. Se a
notificação não aparecer, o carregador pode não ter injetado o PRX, ou o sistema
pode não ter exibido a mensagem; consulte /data/bx-mine.log.
O instalador e o plugin usam a mesma versão 0.2.3 nas mensagens e nos logs.

## PKG privado com acesso incluido

O construtor aceita --power-config e --output-dir para incluir somente o acesso
revogavel do console, nunca a chave Falix. Instalar tudo importa esse arquivo
com backup e verificacao; os controles da ponte preservam a ativacao existente.
Pacotes genericos preservam a importacao por USB. A distribuicao publica nao
inclui credenciais. O construtor impede o pacote privado em GitHub Actions e
exige saida fora do repositorio; builds genericos removem qualquer INI antigo.
Essa opcao nao remove verificacoes da Falix nem ativa o Plugin Loader global.
