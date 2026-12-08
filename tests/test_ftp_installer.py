import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('installer',ROOT/'scripts/install-ftp.py')
installer=importlib.util.module_from_spec(spec);spec.loader.exec_module(installer)

class FTP:
    def __init__(self,files):self.files=files.copy();self.directory='/';self.events=[]
    def cwd(self,path):self.directory=path
    def nlst(self):
        prefix=self.directory.rstrip('/')+'/'
        return list({path[len(prefix):].split('/')[0] for path in self.files if path.startswith(prefix)})
    def retrbinary(self,command,callback):callback(self.files[command[5:]])
    def storbinary(self,command,source):
        path=command[5:];self.events.append(path);self.files[path]=source.read()
    def mkd(self,path):pass

class FTPInstallerTest(unittest.TestCase):
    def test_preserves_other_plugins_bom_crlf_and_idempotency(self):
        old=b'\xef\xbb\xbf[ALL]\r\n/data/other.prx\r\n[CUSA00265]\r\n/data/existing.prx\r\n[CUSA00001]\r\n/data/another.prx\r\n'
        new=installer.merge_ini(old)
        self.assertEqual(new.count(installer.ENTRY),1)
        self.assertIn(b'/data/existing.prx\r\n'+installer.ENTRY+b'\r\n[CUSA00001]',new)
        self.assertEqual(installer.merge_ini(new),new)
        self.assertTrue(new.startswith(b'\xef\xbb\xbf[ALL]\r\n/data/other.prx'))
    def test_rejects_ambiguous_config(self):
        for old in [b'bad\0data',b'[CUSA00265]\n[CUSA00265]\n']:
            with self.assertRaises(ValueError):installer.merge_ini(old)
    def test_verified_backup_before_ini_commit(self):
        prx=(ROOT/'dist/downloads/bx-mine.prx').read_bytes()
        old=b'[ALL]\n/data/existing.prx\n'
        ftp=FTP({installer.INI:old,installer.PRX:b'old-prx',installer.CONFIG:b'enabled=false\n'})
        with tempfile.TemporaryDirectory() as temporary:
            backup=Path(temporary)/'backup-test'
            installer.install(ftp,prx,'192.168.1.7',backup)
            self.assertEqual((backup/'plugins.ini').read_bytes(),old)
            self.assertEqual(ftp.files[installer.INI+'.backup-test.bak'],old)
            self.assertTrue(all('.bak' in path for path in ftp.events[:3]))
            self.assertEqual(ftp.events[-1],installer.INI)
            self.assertIn(b'enabled=false',ftp.files[installer.CONFIG])
            self.assertIn(b'/data/existing.prx',ftp.files[installer.INI])
    def test_invalid_binary_writes_nothing(self):
        ftp=FTP({installer.INI:b'[ALL]\n'})
        with tempfile.TemporaryDirectory() as temporary:
            with self.assertRaises(ValueError):installer.install(ftp,b'invalid','192.168.1.7',Path(temporary)/'backup')
        self.assertEqual(ftp.events,[])
