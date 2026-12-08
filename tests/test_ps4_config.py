"""Exercise the native installer against a temporary console tree, without a PS4."""
import ctypes
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class Result(ctypes.Structure):
    _fields_=[("message",ctypes.c_char*2048),("backup",ctypes.c_char*512)]

class ConfigTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.build=tempfile.TemporaryDirectory()
        library=Path(cls.build.name)/"config.so"
        subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-DBX_TEST","-shared","-fPIC",
                        str(ROOT/"ps4-config/core.c"),str(ROOT/"plugin/source/power.c"),"-o",str(library)],check=True)
        cls.lib=ctypes.CDLL(str(library))
        cls.lib.bx_install.argtypes=[ctypes.c_char_p,ctypes.c_void_p,ctypes.c_size_t,ctypes.c_char_p,ctypes.c_int,ctypes.POINTER(Result)]
        cls.lib.bx_restore.argtypes=[ctypes.c_char_p,ctypes.POINTER(Result)]
        cls.lib.bx_diagnose.argtypes=[ctypes.c_char_p,ctypes.c_void_p,ctypes.c_size_t,ctypes.POINTER(Result)]
        cls.lib.bx_import_power.argtypes=[ctypes.c_char_p,ctypes.c_char_p,ctypes.POINTER(Result)]
    @classmethod
    def tearDownClass(cls):cls.build.cleanup()
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.root=Path(self.tmp.name)
        (self.root/"GoldHEN/plugins").mkdir(parents=True)
        self.original=b'\xef\xbb\xbf[default]\r\n/data/other.prx\r\n[CUSA00265]\r\n/data/old.prx\r\n[OTHER]\r\n/data/keep.prx\r\n'
        (self.root/"GoldHEN/plugins.ini").write_bytes(self.original)
        self.payload=ctypes.create_string_buffer(b"\x4f\x15\x3d\x1dTEST\x00PRX")
        self.lib.bx_test_fail_at(-1)
    def tearDown(self):self.tmp.cleanup()
    def install(self,enabled=0):
        result=Result()
        rc=self.lib.bx_install(str(self.root).encode(),self.payload,len(self.payload.raw)-1,b"192.168.1.7",enabled,ctypes.byref(result))
        return rc,result
    def restore(self):
        result=Result();rc=self.lib.bx_restore(str(self.root).encode(),ctypes.byref(result));return rc,result
    def test_install_preserves_plugins_and_restores_exact_bytes(self):
        rc,r=self.install();self.assertEqual(rc,0,r.message)
        ini=(self.root/"GoldHEN/plugins.ini").read_bytes()
        self.assertEqual(ini,self.original.replace(b"[OTHER]",b"/data/GoldHEN/plugins/bx-mine.prx\r\n[OTHER]"))
        self.assertIn(b"enabled=false\n",(self.root/"bx-mine.ini").read_bytes())
        backup=Path(r.backup.decode())
        self.assertEqual((backup/"before-2.bin").read_bytes(),self.original)
        self.assertEqual((backup/"after-0.bin").read_bytes(),self.payload.raw[:-1])
        rc,r=self.restore();self.assertEqual(rc,0,r.message)
        self.assertEqual((self.root/"GoldHEN/plugins.ini").read_bytes(),self.original)
        self.assertFalse((self.root/"bx-mine.ini").exists())
        self.assertFalse((self.root/"GoldHEN/plugins/bx-mine.prx").exists())
    def test_activation_and_deactivation_preserve_ini_without_duplicates(self):
        self.assertEqual(self.install()[0],0)
        self.assertEqual(self.install(1)[0],0)
        self.assertIn(b"enabled=true\n",(self.root/"bx-mine.ini").read_bytes())
        ini=(self.root/"GoldHEN/plugins.ini").read_bytes()
        self.assertEqual(ini.count(b"/data/GoldHEN/plugins/bx-mine.prx"),1)
        self.assertEqual(self.restore()[0],0)
        self.assertIn(b"enabled=false\n",(self.root/"bx-mine.ini").read_bytes())
    def test_external_changes_block_restore(self):
        self.assertEqual(self.install()[0],0)
        p=self.root/"GoldHEN/plugins.ini";changed=p.read_bytes()+b"/data/later.prx\n";p.write_bytes(changed)
        rc,r=self.restore();self.assertNotEqual(rc,0);self.assertIn(b"alterado depois",r.message)
        self.assertEqual(p.read_bytes(),changed)
    def test_invalid_ini_and_symlinks_do_not_replace_files(self):
        p=self.root/"GoldHEN/plugins.ini"
        for bad in (b"[CUSA00265]\n[CUSA00265]\n",b"[OTHER]\n/data/GoldHEN/plugins/bx-mine.prx\n",b"bad\x00data"):
            p.write_bytes(bad);self.assertNotEqual(self.install()[0],0);self.assertEqual(p.read_bytes(),bad)
            self.assertFalse((self.root/"GoldHEN/plugins/bx-mine.prx").exists())
        p.unlink();outside=self.root/"untouched";outside.write_bytes(b"external");p.symlink_to(outside)
        self.assertNotEqual(self.install()[0],0);self.assertEqual(outside.read_bytes(),b"external")
    def test_write_failures_roll_back_even_after_target_replacement(self):
        # Three existing originals yield 6 backup writes + state + latest + 3 commits.
        for failure in range(11):
            with self.subTest(write_number=failure):
                p=self.root/"GoldHEN/plugins.ini";p.write_bytes(self.original)
                binary=self.root/"GoldHEN/plugins/bx-mine.prx";binary.write_bytes(b"previous PRX")
                config=self.root/"bx-mine.ini";config.write_bytes(b"previous config")
                self.lib.bx_test_fail_at(failure)
                rc,r=self.install()
                self.assertNotEqual(rc,0,r.message)
                self.assertEqual(p.read_bytes(),self.original)
                self.assertEqual(binary.read_bytes(),b"previous PRX")
                self.assertEqual(config.read_bytes(),b"previous config")
                shutil.rmtree(self.root/"bx-mine-config")
    def test_corrupted_backup_is_rejected_before_restore(self):
        rc,r=self.install();self.assertEqual(rc,0)
        (Path(r.backup.decode())/"before-2.bin").write_bytes(b"damaged")
        ini=(self.root/"GoldHEN/plugins.ini").read_bytes()
        rc,r=self.restore();self.assertNotEqual(rc,0);self.assertIn(b"corrompido",r.message)
        self.assertEqual((self.root/"GoldHEN/plugins.ini").read_bytes(),ini)
    def test_failed_first_install_removes_new_files(self):
        for failure in (6,7,8):
            with self.subTest(write_number=failure):
                self.lib.bx_test_fail_at(failure)
                self.assertNotEqual(self.install()[0],0)
                self.assertEqual((self.root/"GoldHEN/plugins.ini").read_bytes(),self.original)
                self.assertFalse((self.root/"GoldHEN/plugins/bx-mine.prx").exists())
                self.assertFalse((self.root/"bx-mine.ini").exists())
                shutil.rmtree(self.root/"bx-mine-config")
    def test_first_install_with_no_ini_and_missing_backup(self):
        (self.root/"GoldHEN/plugins.ini").unlink()
        self.assertNotEqual(self.restore()[0],0)
        self.assertEqual(self.install()[0],0)
        self.assertEqual((self.root/"GoldHEN/plugins.ini").read_bytes().count(b"[CUSA00265]"),1)
        self.assertEqual(self.restore()[0],0)
        self.assertFalse((self.root/"GoldHEN/plugins.ini").exists())
    def test_auto_power_import_disable_and_reject_invalid_token(self):
        usb=self.root/"usb.ini";token=b"a"*64
        usb.write_bytes(b"enabled=true\ntoken="+token+b"\n")
        r=Result();root=str(self.root).encode()
        self.assertEqual(self.lib.bx_import_power(root,str(usb).encode(),ctypes.byref(r)),0,r.message)
        self.assertEqual((self.root/"bx-mine-power.ini").read_bytes(),usb.read_bytes())
        self.assertEqual(self.lib.bx_import_power(root,None,ctypes.byref(r)),0,r.message)
        disabled=(self.root/"bx-mine-power.ini").read_bytes()
        self.assertIn(b"enabled=false",disabled)
        for invalid in (b"enabled=true\ntoken=flx_live_secret\n",b"enabled=true\ntoken="+token+b"\nurl=http://evil\n",b"enabled=true\nenabled=false\ntoken="+token+b"\n"):
            usb.write_bytes(invalid)
            self.assertNotEqual(self.lib.bx_import_power(root,str(usb).encode(),ctypes.byref(r)),0)
            self.assertEqual((self.root/"bx-mine-power.ini").read_bytes(),disabled)
if __name__=="__main__":unittest.main()
