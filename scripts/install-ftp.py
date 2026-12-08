#!/usr/bin/env python3
"""Install the checked BX-MINE PRX over local FTP, with backups and readback.

Run this on your own computer on the console's LAN, with Minecraft closed.
The first installation always disables the bridge. No game or save is changed.
"""
import argparse
from datetime import datetime
import ftplib
import hashlib
import io
import ipaddress
from pathlib import Path
import re
import sys

PRX_SHA256='58376d281d5de8015a0af7d0c5fa520cce67866d79af01ff1a9c0ad63621b1cd'
ENTRY=b'/data/GoldHEN/plugins/bx-mine.prx'
INI='/data/GoldHEN/plugins.ini'
PRX='/data/GoldHEN/plugins/bx-mine.prx'
CONFIG='/data/bx-mine.ini'

def merge_ini(original):
    if len(original)>65536 or b'\0' in original:
        raise ValueError('plugins.ini inesperado; nenhuma alteração foi feita.')
    bom=b'\xef\xbb\xbf' if original.startswith(b'\xef\xbb\xbf') else b''
    body=original[len(bom):]
    newline=b'\r\n' if b'\r\n' in body else b'\n'
    lines=body.splitlines(keepends=True)
    sections=[]
    for i,line in enumerate(lines):
        match=re.match(rb'^\s*\[([^\]]+)\]\s*(?:[;#].*)?$',line.strip())
        if match:sections.append((i,match.group(1).upper()))
    targets=[(i,n) for i,n in sections if n==b'CUSA00265']
    if len(targets)>1:raise ValueError('Há seções CUSA00265 duplicadas; revise o INI antes de instalar.')
    for line in lines:
        if line.strip()==ENTRY and not targets:
            raise ValueError('BX-MINE aparece fora da seção do jogo; revise o INI.')
    if targets:
        start=targets[0][0]
        end=next((i for i,n in sections if i>start),len(lines))
        if any(line.strip()==ENTRY for line in lines[:start]+lines[end:]):
            raise ValueError('BX-MINE aparece em outra seção; revise o INI antes de instalar.')
        if any(line.strip()==ENTRY for line in lines[start+1:end]):return original
        if end and not lines[end-1].endswith((b'\n',b'\r')):lines[end-1]+=newline
        lines.insert(end,ENTRY+newline)
        return bom+b''.join(lines)
    tail=b'' if not body or body.endswith((b'\n',b'\r')) else newline
    return original+tail+newline+b'[CUSA00265]'+newline+ENTRY+newline

def read(ftp,path,limit=2097152):
    chunks=[];size=0
    def receive(data):
        nonlocal size
        size+=len(data)
        if size>limit:raise ValueError('Arquivo remoto excede o limite: '+path)
        chunks.append(data)
    ftp.retrbinary('RETR '+path,receive)
    return b''.join(chunks)

def exists(ftp,path):
    parent,name=path.rsplit('/',1)
    ftp.cwd(parent or '/')
    return name in {entry.rstrip('/').rsplit('/',1)[-1] for entry in ftp.nlst()}

def put_checked(ftp,path,data):
    ftp.storbinary('STOR '+path,io.BytesIO(data))
    if hashlib.sha256(read(ftp,path)).digest()!=hashlib.sha256(data).digest():
        raise RuntimeError('A verificação após envio falhou: '+path)

def install(ftp,prx,host,backup_dir):
    if hashlib.sha256(prx).hexdigest()!=PRX_SHA256:
        raise ValueError('SHA-256 do PRX não corresponde à build verificada; instalação cancelada.')
    ftp.cwd('/data/GoldHEN')
    names={x.rstrip('/').rsplit('/',1)[-1] for x in ftp.nlst()}
    has_plugins='plugins' in names
    original={}
    for path in (INI,CONFIG,PRX):
        if path==PRX and not has_plugins:original[path]=None
        else:original[path]=read(ftp,path) if exists(ftp,path) else None
    # Validate the old INI before any remote write.
    merged=merge_ini(original[INI] or b'')
    config=('enabled=false\nremote_ip=167.235.93.185\nremote_port=24919\n'
            'console_ip='+host+'\nlisten_port=19132\n').encode()
    backup_dir.mkdir(parents=True,exist_ok=False)
    stamp=backup_dir.name
    for path,data in original.items():
        if data is not None:
            local=backup_dir/Path(path).name;local.write_bytes(data)
    # Read back each remote backup before replacing any installed file.
    for path,data in original.items():
        if data is not None:put_checked(ftp,path+'.'+stamp+'.bak',data)
    if not has_plugins:ftp.mkd('/data/GoldHEN/plugins')
    changed=[]
    try:
        for path,data in ((PRX,prx),(CONFIG,config),(INI,merged)):
            changed.append(path)
            put_checked(ftp,path,data)
    except Exception:
        print('Falha no envio. Restaurando os arquivos anteriores existentes...')
        for path in reversed(changed):
            if original[path] is not None:
                try:put_checked(ftp,path,original[path])
                except Exception:print('Restaure manualmente do backup:',path)
        print('Arquivos novos podem permanecer; a ponte foi preparada com enabled=false.')
        raise
    return backup_dir

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host',required=True)
    parser.add_argument('--port',type=int,default=2121)
    parser.add_argument('--prx',type=Path)
    args=parser.parse_args()
    host=str(ipaddress.IPv4Address(args.host))
    if not ipaddress.IPv4Address(host).is_private or ipaddress.IPv4Address(host).is_loopback:
        raise ValueError('Informe o IPv4 privado do PS4 na sua rede local.')
    if not 1<=args.port<=65535:raise ValueError('Porta inválida.')
    folder=Path(__file__).resolve().parent
    source=args.prx or folder/'bx-mine.prx'
    if not source.exists():source=folder.parent/'dist/downloads/bx-mine.prx'
    prx=source.read_bytes()
    if hashlib.sha256(prx).hexdigest()!=PRX_SHA256:raise ValueError('PRX inválido. Nenhuma conexão foi feita.')
    print('BX-MINE · instalação FTP de teste')
    print('Destino:',host,args.port,'· mantenha Minecraft FECHADO.')
    backup=folder/('backup-BX-MINE-'+datetime.now().strftime('%Y%m%d-%H%M%S-%f'))
    with ftplib.FTP(timeout=15) as ftp:
        ftp.connect(host,args.port)
        ftp.login('anonymous','')
        install(ftp,prx,host,backup)
    print('INSTALAÇÃO E LEITURA DE CONFIRMAÇÃO CONCLUÍDAS.')
    print('Backup local:',backup)
    print('Também foram preservadas cópias .bak no PS4 para arquivos anteriores.')
    print('Ative Enable Plugin Loader no GoldHEN e abra o Minecraft.')
    print('Depois de 10 segundos, consulte /data/bx-mine.log.')
    print('Esperado: plugin-loaded-experimental e disabled. Entrada no mundo ainda não testada.')

if __name__=='__main__':
    try:main()
    except Exception as error:
        print('NÃO FOI POSSÍVEL CONCLUIR:',type(error).__name__,str(error))
        sys.exit(1)
