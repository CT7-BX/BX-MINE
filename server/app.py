#!/usr/bin/env python3
"""BX-MINE control plane. Python 3.9+, stdlib only. No bundled Minecraft binary."""
import argparse
import collections
import hashlib
import hmac
import ipaddress
import json
import mimetypes
import os
from pathlib import Path
import secrets
import signal
import socket
import struct
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit
import zipfile

ROOT = Path(__file__).resolve().parent.parent
MAGIC = bytes.fromhex('00ffff00fefefefefdfdfdfd12345678')
TARGET = {'title_id': 'CUSA00265', 'app_version': '03.43', 'minecraft': '26.34'}


def atomic_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix('.tmp')
    tmp.write_text(json.dumps(value, ensure_ascii=False, indent=2), encoding='utf-8')
    os.chmod(tmp, 0o600)
    tmp.replace(path)


def plugin_config(value):
    if not isinstance(value, dict) or set(value) - {'remote_ip', 'console_ip', 'remote_port', 'listen_port', 'enabled'}:
        raise ValueError('Configuração inválida.')
    out = {}
    for key in ('remote_ip', 'console_ip'):
        ip = ipaddress.IPv4Address(value.get(key, ''))
        if ip.is_multicast or ip.is_unspecified or str(ip) == '255.255.255.255':
            raise ValueError('Use um endereço IPv4 unicast.')
        out[key] = str(ip)
    for key in ('remote_port', 'listen_port'):
        n = value.get(key, 19132)
        if type(n) is not int or not 1024 <= n <= 65535:
            raise ValueError('A porta precisa estar entre 1024 e 65535.')
        out[key] = n
    if type(value.get('enabled', False)) is not bool:
        raise ValueError('O campo enabled precisa ser booleano.')
    out['enabled'] = value.get('enabled', False)
    if out['remote_ip'] == out['console_ip'] and out['remote_port'] == out['listen_port']:
        raise ValueError('O destino não pode apontar para a própria ponte.')
    return out


def ini(value):
    c = plugin_config(value)
    return '# BX-MINE 0.1 experimental / CUSA00265 03.43 / Minecraft 26.34\n' + '\n'.join(
        f'{key}={str(c[key]).lower()}' for key in ('enabled', 'remote_ip', 'remote_port', 'console_ip', 'listen_port')) + '\n'


def parse_pong(packet, nonce):
    if len(packet) < 35 or packet[0] != 0x1c or packet[1:9] != nonce or packet[17:33] != MAGIC:
        raise ValueError('Resposta RakNet inválida.')
    size = struct.unpack('>H', packet[33:35])[0]
    if len(packet) != 35 + size:
        raise ValueError('Resposta truncada.')
    fields = packet[35:].decode('utf-8', errors='strict').split(';')
    if len(fields) < 6 or fields[0] != 'MCPE':
        raise ValueError('O serviço não anunciou um servidor Bedrock.')
    return {'name': fields[1][:128], 'protocol': int(fields[2]), 'version': fields[3][:32],
            'players': int(fields[4]), 'max_players': int(fields[5])}


def ping(host, port, timeout=0.6):
    nonce = secrets.token_bytes(8)
    packet = b'\x01' + nonce + MAGIC + secrets.token_bytes(8)
    started = time.monotonic()
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
            sock.settimeout(timeout)
            sock.connect((host, port))
            sock.send(packet)
            result = parse_pong(sock.recv(2048), nonce)
        result['latency_ms'] = round((time.monotonic() - started) * 1000, 1)
        return {'responding': True, **result}
    except (OSError, ValueError, UnicodeError):
        return {'responding': False}


class Manager:
    def __init__(self, data_dir, bedrock_dir, backups_dir, token, origin='', game_port=19132, accepted_eula=False):
        self.data_dir, self.bedrock_dir, self.backups_dir = map(Path, (data_dir, bedrock_dir, backups_dir))
        self.token, self.origin, self.game_port, self.accepted_eula = token, origin, game_port, accepted_eula
        self.lock = threading.RLock()
        self.logs = collections.deque(maxlen=300)
        self.process = None
        self.started_at = None
        self.ping_cache = (0, {'responding': False})
        self.last_exit = None
        self.last_backup = None
        self.data_dir.mkdir(parents=True, exist_ok=True)
        self.backups_dir.mkdir(parents=True, exist_ok=True)

    def running(self):
        if self.process is not None and self.process.poll() is not None:
            self.last_exit = self.process.returncode
        return self.process is not None and self.process.poll() is None

    def status(self):
        with self.lock:
            active = self.running()
            if time.monotonic() - self.ping_cache[0] > 4:
                self.ping_cache = (time.monotonic(), ping('127.0.0.1', self.game_port))
            return {'project': 'BX-MINE', 'release': '0.1.0-experimental', 'target': TARGET,
                    'process_running': active, 'server_installed': (self.bedrock_dir / 'bedrock_server').is_file(),
                    'uptime_seconds': int(time.time() - self.started_at) if active and self.started_at else 0,
                    'game': self.ping_cache[1], 'last_exit': self.last_exit, 'last_backup': self.last_backup,
                    'ps4_validated': False, 'no_psn_validated': False, 'plugin_binary_available': False}

    def read_output(self, proc):
        for raw in proc.stdout:
            # Bound each stored line and avoid control characters in exported logs.
            line = ''.join(ch for ch in raw[:2000].rstrip() if ch >= ' ' or ch == '\t')
            self.logs.append({'time': int(time.time()), 'message': line})
        proc.stdout.close()

    def start(self):
        with self.lock:
            if self.running():
                return {'message': 'O processo já está em execução.'}
            if not self.accepted_eula:
                raise ValueError('Leia os termos oficiais do Bedrock Dedicated Server e configure BX_ACCEPT_EULA=true se concordar.')
            exe = self.bedrock_dir / 'bedrock_server'
            if not exe.is_file() or not os.access(exe, os.X_OK):
                raise ValueError('Instale o Bedrock Dedicated Server compatível na pasta bedrock e conceda permissão de execução.')
            if not (self.bedrock_dir / 'server.properties').is_file():
                raise ValueError('Copie server.properties.example para a pasta bedrock como server.properties.')
            env = dict(os.environ)
            env.pop('BX_ADMIN_TOKEN', None)
            env['LD_LIBRARY_PATH'] = str(self.bedrock_dir.resolve())
            self.process = subprocess.Popen([str(exe.resolve())], cwd=str(self.bedrock_dir.resolve()),
                                            env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                            stderr=subprocess.STDOUT, text=True, encoding='utf-8', errors='replace',
                                            bufsize=1, start_new_session=True)
            self.started_at = time.time()
            threading.Thread(target=self.read_output, args=(self.process,), daemon=True).start()
            self.ping_cache = (0, {'responding': False})
            return {'message': 'Processo iniciado. Aguarde a resposta de rede para confirmar que o mundo está disponível.'}

    def stop(self):
        with self.lock:
            if not self.running():
                return {'message': 'O processo já está parado.'}
            proc = self.process
            try:
                proc.stdin.write('stop\n')
                proc.stdin.flush()
                proc.wait(timeout=25)
            except (BrokenPipeError, OSError, subprocess.TimeoutExpired):
                # Never force-kill a world and then report a clean shutdown/backup.
                raise ValueError('Não foi possível confirmar uma parada limpa. O backup foi cancelado; consulte os logs.')
            finally:
                if proc.poll() is not None and proc.stdin:
                    proc.stdin.close()
            self.last_exit = proc.returncode
            self.ping_cache = (0, {'responding': False})
            if self.last_exit != 0:
                raise ValueError('O servidor encerrou com erro. Confira os logs antes de copiar o mundo.')
            return {'message': 'Servidor encerrado.'}

    def backup(self):
        with self.lock:
            worlds = self.bedrock_dir / 'worlds'
            if not worlds.is_dir():
                raise ValueError('Nenhuma pasta de mundos foi encontrada.')
            if worlds.is_symlink():
                raise ValueError('Backup interrompido: a pasta de mundos é um link simbólico.')
            was_running = self.running()
            if was_running:
                self.stop()
            name = time.strftime('worlds-%Y%m%d-%H%M%S', time.gmtime()) + '-' + secrets.token_hex(3) + '.zip'
            destination = self.backups_dir / name
            temp = destination.with_suffix('.partial')
            try:
                with zipfile.ZipFile(temp, 'x', zipfile.ZIP_DEFLATED) as archive:
                    for path in sorted(worlds.rglob('*')):
                        if path.is_symlink():
                            raise ValueError('Backup interrompido: o mundo contém links simbólicos.')
                        if path.is_file():
                            archive.write(path, path.relative_to(self.bedrock_dir))
                temp.replace(destination)
                self.last_backup = {'name': name, 'size': destination.stat().st_size, 'time': int(time.time())}
            finally:
                if temp.exists():
                    temp.unlink()
                if was_running:
                    self.start()
            return {'message': 'Backup salvo na hospedagem.', 'backup': self.last_backup}


def handler(manager, static_dir=ROOT / 'dist'):
    class Handler(BaseHTTPRequestHandler):
        server_version = 'BX-MINE/0.1'

        def setup(self):
            super().setup()
            self.connection.settimeout(10)

        def log_message(self, *_):
            pass  # Do not log Authorization, bodies or query parameters.

        def cors(self):
            origin = self.headers.get('Origin', '')
            if origin and origin == manager.origin:
                self.send_header('Access-Control-Allow-Origin', origin)
                self.send_header('Vary', 'Origin')

        def reply(self, value, status=200):
            data = json.dumps(value, ensure_ascii=False).encode()
            self.send_response(status)
            self.send_header('Content-Type', 'application/json; charset=utf-8')
            self.send_header('Cache-Control', 'no-store')
            self.send_header('X-Content-Type-Options', 'nosniff')
            self.send_header('Content-Length', str(len(data)))
            self.cors()
            self.end_headers()
            self.wfile.write(data)

        def authorized(self):
            supplied = self.headers.get('Authorization', '')
            return hmac.compare_digest(supplied.encode(), ('Bearer ' + manager.token).encode())

        def require_auth(self):
            if not self.authorized():
                self.reply({'error': 'Token de administração inválido ou ausente.'}, 401)
                return False
            origin = self.headers.get('Origin')
            host_origin = 'http://' + self.headers.get('Host', '')
            # Same-origin behind HTTPS proxies is explicitly declared via BX_UI_ORIGIN.
            if origin and origin not in (manager.origin, host_origin):
                self.reply({'error': 'Origem não autorizada.'}, 403)
                return False
            return True

        def do_OPTIONS(self):
            if self.headers.get('Origin') != manager.origin or not manager.origin:
                self.reply({'error': 'Origem não autorizada.'}, 403)
                return
            self.send_response(204)
            self.cors()
            self.send_header('Access-Control-Allow-Methods', 'GET, POST, OPTIONS')
            self.send_header('Access-Control-Allow-Headers', 'Content-Type, Authorization')
            self.end_headers()

        def do_GET(self):
            path = urlsplit(self.path).path
            if path == '/api/status':
                self.reply(manager.status())
                return
            if path.startswith('/api/'):
                if not self.require_auth():
                    return
                if path == '/api/logs':
                    self.reply({'logs': list(manager.logs)})
                elif path == '/api/config':
                    location = manager.data_dir / 'plugin.json'
                    self.reply({'config': json.loads(location.read_text()) if location.exists() else None})
                elif path == '/api/backups':
                    self.reply({'backups': [{'name': p.name, 'size': p.stat().st_size} for p in sorted(manager.backups_dir.glob('*.zip'))[-50:]]})
                else:
                    self.reply({'error': 'Rota não encontrada.'}, 404)
                return
            # A flat, explicit public allowlist; no data directories are ever served.
            allowed = {'/': 'index.html', '/index.html': 'index.html', '/app.js': 'app.js', '/styles.css': 'styles.css',
                       '/compatibility.json': 'compatibility.json', '/downloads/BX-MINE-v0.1-projeto.zip': 'downloads/BX-MINE-v0.1-projeto.zip'}
            file = static_dir / allowed.get(path, '__missing__')
            if not file.is_file():
                self.reply({'error': 'Arquivo não encontrado.'}, 404)
                return
            data = file.read_bytes()
            self.send_response(200)
            self.send_header('Content-Type', mimetypes.guess_type(file)[0] or 'application/octet-stream')
            self.send_header('Content-Length', str(len(data)))
            self.send_header('X-Content-Type-Options', 'nosniff')
            self.send_header('Referrer-Policy', 'no-referrer')
            self.send_header('Content-Security-Policy', "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; connect-src 'self' https: http://127.0.0.1:* http://localhost:*; object-src 'none'; base-uri 'none'; frame-ancestors 'none'")
            self.end_headers()
            self.wfile.write(data)

        def do_POST(self):
            if not self.require_auth():
                return
            if self.headers.get('Content-Type', '').split(';')[0] != 'application/json':
                self.reply({'error': 'Envie JSON.'}, 415)
                return
            try:
                length = int(self.headers.get('Content-Length', '0'))
                if not 0 < length <= 8192:
                    raise ValueError('Corpo vazio ou grande demais.')
                body = json.loads(self.rfile.read(length))
                if not isinstance(body, dict):
                    raise ValueError('Envie um objeto JSON.')
                path = urlsplit(self.path).path
                if path == '/api/config':
                    value = plugin_config(body)
                    with manager.lock:
                        atomic_json(manager.data_dir / 'plugin.json', value)
                    self.reply({'message': 'Configuração salva na hospedagem.', 'ini': ini(value)})
                elif path == '/api/control':
                    action = body.get('action')
                    if action not in ('start', 'stop', 'backup'):
                        raise ValueError('Ação desconhecida.')
                    self.reply(getattr(manager, action)())
                else:
                    self.reply({'error': 'Rota não encontrada.'}, 404)
            except (ValueError, json.JSONDecodeError) as exc:
                self.reply({'error': str(exc)}, 400)
            except OSError:
                self.reply({'error': 'Falha de arquivo ou processo. Verifique a instalação na hospedagem.'}, 500)
    return Handler


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--host', default=os.getenv('BX_BIND', '127.0.0.1'))
    parser.add_argument('--port', type=int, default=int(os.getenv('BX_HTTP_PORT', '8080')))
    args = parser.parse_args()
    data = Path(os.getenv('BX_DATA_DIR', str(ROOT / 'server/data')))
    data.mkdir(parents=True, exist_ok=True)
    token = os.getenv('BX_ADMIN_TOKEN', '')
    token_file = data / 'admin-token.txt'
    if not token:
        if token_file.exists():
            token = token_file.read_text().strip()
        else:
            token = secrets.token_urlsafe(36)
            fd = os.open(token_file, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
            with os.fdopen(fd, 'w') as stream:
                stream.write(token + '\n')
    if len(token) < 32:
        raise SystemExit('BX_ADMIN_TOKEN deve ter pelo menos 32 caracteres.')
    manager = Manager(data, os.getenv('BX_BEDROCK_DIR', str(ROOT / 'server/bedrock')),
                      os.getenv('BX_BACKUPS_DIR', str(ROOT / 'server/backups')), token,
                      os.getenv('BX_UI_ORIGIN', ''), int(os.getenv('BX_GAME_PORT', '19132')),
                      os.getenv('BX_ACCEPT_EULA', '').lower() == 'true')
    server = ThreadingHTTPServer((args.host, args.port), handler(manager))
    server.daemon_threads = True
    # Slow request bodies cannot occupy threads indefinitely.
    server.timeout = 1
    def shutdown(_sig, _frame):
        threading.Thread(target=server.shutdown, daemon=True).start()
    signal.signal(signal.SIGTERM, shutdown)
    signal.signal(signal.SIGINT, shutdown)
    print(f'BX-MINE control plane: http://{args.host}:{args.port}', flush=True)
    print('Admin token: configured in BX_ADMIN_TOKEN or server/data/admin-token.txt (not printed).', flush=True)
    try:
        server.serve_forever()
    finally:
        server.server_close()
        try:
            manager.stop()
        except ValueError as exc:
            print(str(exc), flush=True)


if __name__ == '__main__':
    main()
