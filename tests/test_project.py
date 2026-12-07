import importlib.util
import io
import errno
import json
import os
from pathlib import Path
import socket
import select
import struct
import subprocess
import tempfile
import threading
import time
import unittest
from http.server import ThreadingHTTPServer
import zipfile

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('bxapp', ROOT/'server/app.py')
app = importlib.util.module_from_spec(spec)
spec.loader.exec_module(app)
TOKEN = 'x' * 40


def pong(packet, port=19132):
    text = f'MCPE;Test World;999;26.34;2;8;123;BX;Survival;1;{port};19133;'.encode()
    return b'\x1c' + packet[1:9] + struct.pack('>Q', 123) + app.MAGIC + struct.pack('>H', len(text)) + text


class BackendTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = Path(self.temp.name)
        bedrock = self.base/'bedrock'
        bedrock.mkdir()
        self.manager = app.Manager(self.base/'data', bedrock, self.base/'backups', TOKEN, 'https://ui.example')

    def tearDown(self):
        self.manager.stop()
        self.temp.cleanup()

    def request(self,path,body=None,authorized=True,origin=None):
        headers={'Content-Type':'application/json','Host':'127.0.0.1:8080','Connection':'close'}
        if authorized: headers['Authorization']='Bearer '+TOKEN
        if origin: headers['Origin']=origin
        data=json.dumps(body).encode() if body is not None else b''
        headers['Content-Length']=str(len(data))
        request=(f'{"POST" if body is not None else "GET"} {path} HTTP/1.1\r\n'+''.join(f'{k}: {v}\r\n' for k,v in headers.items())+'\r\n').encode()+data
        class MemoryConnection:
            def __init__(self):self.output=bytearray()
            def makefile(self,*args,**kwargs):return io.BytesIO(request)
            def sendall(self,data):self.output.extend(data)
            def settimeout(self,value):pass
        connection=MemoryConnection()
        app.handler(self.manager)(connection,('127.0.0.1',12345),None)
        response=bytes(connection.output)
        head,payload=response.split(b'\r\n\r\n',1)
        return int(head.split(b' ')[1]),json.loads(payload)

    def test_config_auth_and_persistence(self):
        cfg={'remote_ip':'192.0.2.10','console_ip':'192.168.1.100','remote_port':19132,'listen_port':19132,'enabled':False}
        self.assertEqual(self.request('/api/config',cfg,False)[0],401)
        status,result=self.request('/api/config',cfg)
        self.assertEqual(status,200)
        self.assertNotIn(TOKEN,result['ini'])
        self.assertEqual(json.loads((self.base/'data/plugin.json').read_text()),cfg)
        self.assertEqual(self.request('/api/config')[1]['config'],cfg)
        bad={**cfg,'remote_ip':'127.0.0.1\nenabled=true'}
        self.assertEqual(self.request('/api/config',bad)[0],400)
        self.assertEqual(self.request('/api/config',cfg,origin='https://evil.example')[0],403)

    def test_status_is_truthful_and_unknown_commands_rejected(self):
        status,data=self.request('/api/status',authorized=False)
        self.assertEqual(status,200)
        self.assertFalse(data['ps4_validated'])
        self.assertFalse(data['plugin_binary_available'])
        self.assertFalse(data['server_installed'])
        self.assertEqual(self.request('/api/control',{'action':'rm -rf /'})[0],400)
        self.assertEqual(self.request('/api/control',{'action':'start'})[0],400)
        self.assertEqual(self.request('/../server/app.py',authorized=False)[0],404)
        self.assertEqual(self.request('/api/logs',authorized=False)[0],401)

    def test_backup_and_symlink_rejection(self):
        world=self.base/'bedrock/worlds/BX-MINE'
        world.mkdir(parents=True)
        (world/'level.dat').write_bytes(b'world-data')
        result=self.manager.backup()
        archive=self.base/'backups'/result['backup']['name']
        with zipfile.ZipFile(archive) as z:
            self.assertEqual(z.read('worlds/BX-MINE/level.dat'),b'world-data')
        (world/'outside').symlink_to(self.base/'data')
        with self.assertRaises(ValueError):self.manager.backup()
        self.assertEqual(len(list((self.base/'backups').glob('*.zip'))),1)
        self.assertFalse(list((self.base/'backups').glob('*.partial')))

    def test_real_process_lifecycle_and_backup_restart(self):
        exe=self.base/'bedrock/bedrock_server'
        exe.write_text('#!/usr/bin/env python3\nimport sys\nprint("test process ready",flush=True)\nfor line in sys.stdin:\n if line.strip()=="stop": break\n')
        exe.chmod(0o700)
        (self.base/'bedrock/server.properties').write_text('server-name=test\n')
        world=self.base/'bedrock/worlds/BX-MINE';world.mkdir(parents=True)
        (world/'level.dat').write_bytes(b'saved-world')
        self.manager.accepted_eula=True
        self.manager.start()
        self.assertTrue(self.manager.running())
        self.manager.backup()
        self.assertTrue(self.manager.running())
        self.manager.stop()
        self.assertFalse(self.manager.running())


class PacketTest(unittest.TestCase):
    def test_pong_validation(self):
        nonce=b'12345678'
        ping=b'\x01'+nonce+app.MAGIC+b'clientid'
        packet=pong(ping)
        self.assertEqual(app.parse_pong(packet,nonce)['version'],'26.34')
        for invalid in (packet[:-1],b'\x1c',packet[:17]+b'x'*16+packet[33:]):
            with self.assertRaises(ValueError):app.parse_pong(invalid,nonce)
        with self.assertRaises(ValueError):app.parse_pong(packet,b'87654321')

    def test_validation_edges(self):
        base={'remote_ip':'192.0.2.10','console_ip':'192.168.1.100','enabled':False}
        for patch in ({'remote_ip':'224.0.0.1'},{'remote_ip':'0.0.0.0'},{'remote_port':True},{'enabled':'true'},{'extra':'x'}):
            with self.assertRaises(ValueError):app.plugin_config({**base,**patch})


class RelayIntegrationTest(unittest.TestCase):
    def test_two_clients_real_udp_and_pong_port_rewrite(self):
        binary=ROOT/'plugin/build/bx-relay'
        self.assertTrue(binary.exists(),'Run make -C plugin host first')
        remote=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
        try:remote.bind(('127.0.0.1',0))
        except PermissionError:
            remote.close()
            self.skipTest('Environment blocks opening local network ports; real UDP test not executed.')
        remote.settimeout(.1)
        probe=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);probe.bind(('127.0.0.1',0));listen_port=probe.getsockname()[1];probe.close()
        live=threading.Event();live.set();seen=[]
        def echo():
            while live.is_set():
                try:
                    packet,addr=remote.recvfrom(2048);seen.append(addr)
                    remote.sendto(pong(packet,remote.getsockname()[1]) if packet[:1]==b'\x01' else packet,addr)
                except socket.timeout:pass
                except OSError:break
        thread=threading.Thread(target=echo,daemon=True);thread.start()
        self.addCleanup(thread.join,timeout=1)
        self.addCleanup(remote.close)
        self.addCleanup(live.clear)
        with tempfile.TemporaryDirectory() as tmp:
            config=Path(tmp)/'test.ini'
            config.write_text(f'enabled=true\nremote_ip=127.0.0.1\nconsole_ip=127.0.0.1\nremote_port={remote.getsockname()[1]}\nlisten_port={listen_port}\n')
            proc=subprocess.Popen([str(binary),str(config)],stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,text=True)
            clients=[]
            startup=[]
            try:
                deadline=time.monotonic()+5
                while time.monotonic()<deadline:
                    if not select.select([proc.stderr],[],[],max(0,deadline-time.monotonic()))[0]:break
                    line=proc.stderr.readline()
                    if not line:break
                    startup.append(line)
                    if 'relay-listening-experimental' in line:break
                self.assertIn('relay-listening-experimental',''.join(startup),
                              'Relay did not become ready: '+''.join(startup))
                for nonce in (b'client01',b'client02'):
                    client=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);client.bind(('127.0.0.1',0));client.settimeout(2);clients.append(client)
                    packet=b'\x01'+nonce+app.MAGIC+b'clientid'
                    client.sendto(packet,('127.0.0.1',listen_port));received,addr=client.recvfrom(2048)
                    self.assertEqual(addr[1],listen_port)
                    self.assertEqual(app.parse_pong(received,nonce)['players'],2)
                    self.assertIn(f';{listen_port};0;'.encode(),received)
                for i,client in enumerate(clients):
                    payload=b'\x80'+bytes([i])+b'game-payload'
                    client.sendto(payload,('127.0.0.1',listen_port))
                    self.assertEqual(client.recvfrom(2048)[0],payload)
                self.assertEqual(len(set(seen)),2,'each client needs an isolated upstream socket')
                # A different loopback address is not the configured console.
                with self.subTest('reject a different loopback source'):
                    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as bad:
                        try:bad.bind(('127.0.0.2',0))
                        except OSError as error:
                            if error.errno==errno.EADDRNOTAVAIL:
                                self.skipTest('Host has no 127.0.0.2 loopback alias; source rejection not exercised.')
                            raise
                        bad.settimeout(.2)
                        bad.sendto(b'\x01'+b'bad-test'+app.MAGIC+b'clientid',('127.0.0.1',listen_port))
                        with self.assertRaises(socket.timeout):bad.recvfrom(2048)
            finally:
                for client in clients:client.close()
                proc.terminate();proc.wait(timeout=3)
                output=''.join(startup)+proc.stderr.read();proc.stderr.close()
                self.assertIn('relay-stopped',output)
        live.clear();remote.close();thread.join(timeout=1)


if __name__=='__main__':unittest.main(verbosity=2)
