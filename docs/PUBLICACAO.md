# Publicação do site

Endereço público: https://bx-mine.4rt949zpj8.workers.dev/

O painel foi publicado em 7 de dezembro de 2026 como um Cloudflare Worker de
arquivos estáticos, sem compra de plano. A atualização inclui um adaptador
autenticado para a API Falix, descrito em [FALIX.md](FALIX.md). Não há processo
Minecraft ou armazenamento do mundo nesse endereço. O plugin ainda não tem
validação no PS4; há um PRX compilado e verificado estaticamente.

## Preparar uma atualização

Na raiz do projeto:

```sh
python3 scripts/build-web-worker.py
node tests/check-web-worker.mjs
```

O script gera `.release/worker.mjs` a partir de `dist/`, incluindo o ZIP de
código-fonte v0.1 oferecido na página. Essa pasta gerada não é versionada. O ZIP
é uma distribuição da versão 0.1; as alterações mais recentes ficam no GitHub.

Envie o módulo para o Worker `bx-mine` pela API ou painel autenticado da
Cloudflare, com `main_module=worker.mjs`, `compatibility_date=2026-12-07` e sem
bindings. Ative o endereço workers.dev. Nenhuma credencial deve ser adicionada
ao código ou ao repositório.

A publicação atual foi feita diretamente pela API. Commits no GitHub não
atualizam automaticamente o site; uma integração contínua ainda não foi criada.

## Verificação

O teste local verifica as rotas, conteúdo, cabeçalhos, cache, métodos HTTP e ZIP.
Depois de publicar, abra o site e confira a navegação e o download.
`/healthz` informa explicitamente que o mundo não é executado neste Worker e que
o plugin ainda não passou em teste de hardware. `/api/falix/` só aceita as três operações
descritas no documento de integração. As rotas antigas `/api/status` e
`/api/control` não oferecem o backend Python neste Worker.

Para o BX-MINE na Falix, use o adaptador oficial com uma chave do proprietário.
O backend Python continua disponível como alternativa para VPS sob seu controle;
ele exige HTTPS e origem permitida configurada para o endereço do painel. Não
precisa ser executado dentro do servidor Bedrock da Falix.
