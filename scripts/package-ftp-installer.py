#!/usr/bin/env python3
"""Package the Mac launcher; never run the FTP installation from this script."""
import argparse
import hashlib
import ipaddress
from pathlib import Path
import zipfile

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--host',required=True)
parser.add_argument('--port',type=int,default=2121)
args=parser.parse_args()
host=str(ipaddress.IPv4Address(args.host))
assert 1<=args.port<=65535
prx=(ROOT/'dist/downloads/bx-mine.prx').read_bytes()
assert hashlib.sha256(prx).hexdigest()=='58376d281d5de8015a0af7d0c5fa520cce67866d79af01ff1a9c0ad63621b1cd'
launcher=f'''#!/bin/zsh
cd -- "$(dirname -- "$0")" || exit 1
/usr/bin/python3 ./install-ftp.py --host {host} --port {args.port} --prx ./bx-mine.prx
bx_ftp_result=$?
printf '\\nPressione Return para fechar esta janela.\\n'
read -r bx_ftp_key
exit "$bx_ftp_result"
'''
readme=f'''BX-MINE · INSTALAÇÃO FTP NO MAC

Destino preparado: {host}:{args.port}

1. Deixe o PS4 e este Mac na mesma rede.
2. Ative o FTP do GoldHEN e feche Minecraft.
3. Extraia o ZIP e abra Instalar-BX-MINE.command.

O instalador usa Python 3, verifica a integridade do PRX, faz backup local e
remoto dos arquivos existentes, preserva os outros plugins e envia o PRX e o
INI. A ponte fica DESATIVADA para o primeiro teste. O resultado esperado no
Terminal é INSTALAÇÃO E LEITURA DE CONFIRMAÇÃO CONCLUÍDAS.

Depois ative Enable Plugin Loader no GoldHEN e abra o Minecraft. Espere
10 segundos e consulte /data/bx-mine.log. O esperado é:
plugin-loaded-experimental e disabled.

Esta instalação ainda não comprova entrada no servidor. Não foi executada
automaticamente pelo assistente: o FTP direto do ambiente foi bloqueado e
o aplicativo local não permitiu concluir as ações de transferência.

O código Python está incluído para leitura e não usa pacotes externos.
Backups locais ficam na pasta backup-BX-MINE-data-hora criada ao lado dele.
Backups remotos recebem o mesmo sufixo .bak, sem substituir os anteriores.
Não são modificados saves, arquivos do jogo ou opções de segurança da rede.
'''
target=ROOT/'dist/downloads/BX-MINE-instalar-FTP-Mac.zip'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as archive:
    entry=zipfile.ZipInfo('BX-MINE-FTP/Instalar-BX-MINE.command')
    entry.create_system=3;entry.external_attr=0o100755<<16
    archive.writestr(entry,launcher)
    for source,name in [('scripts/install-ftp.py','install-ftp.py'),('dist/downloads/bx-mine.prx','bx-mine.prx'),('third_party/GoldHEN-SDK-LICENSE','GoldHEN-SDK-LICENSE')]:
        archive.write(ROOT/source,'BX-MINE-FTP/'+name)
    archive.writestr('BX-MINE-FTP/LEIA-ME.txt',readme)
with zipfile.ZipFile(target) as archive:assert archive.testzip() is None
print(target.name,target.stat().st_size,'bytes; FTP was not executed.')
