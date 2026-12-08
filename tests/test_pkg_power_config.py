"""Keep private console activations out of generic packages and public CI."""
import importlib.util
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('bx_pkg_builder',ROOT/'scripts/build-config-pkg.py')
builder=importlib.util.module_from_spec(spec);spec.loader.exec_module(builder)
CAPABILITY=b'enabled=true\ntoken='+b'a'*64+b'\n'

class PackagedPowerTest(unittest.TestCase):
    def test_only_console_capabilities_are_accepted(self):
        with tempfile.TemporaryDirectory() as folder:
            source=Path(folder)/'power.ini'
            for content in [CAPABILITY,CAPABILITY.replace(b'\n',b'\r\n')]:
                source.write_bytes(content)
                self.assertEqual(builder.load_power_config(source),CAPABILITY)
            for content in [b'flx_live_'+b'a'*40,CAPABILITY+b'url=https://example.invalid/\n',
                            CAPABILITY.replace(b'enabled=true',b'enabled=false'),b'a'*129]:
                source.write_bytes(content)
                with self.assertRaises(ValueError):builder.load_power_config(source)

    def test_generic_build_removes_any_stale_activation(self):
        with tempfile.TemporaryDirectory() as folder:
            image=Path(folder)/'image'
            builder.stage_power_config(image,CAPABILITY)
            self.assertEqual((image/'bx-mine-power.ini').read_bytes(),CAPABILITY)
            builder.stage_power_config(image,None)
            self.assertFalse((image/'bx-mine-power.ini').exists())

    def test_private_output_requires_an_external_directory_and_local_build(self):
        with tempfile.TemporaryDirectory() as folder:
            destination=Path(folder)
            with patch.dict(os.environ,{'GITHUB_ACTIONS':'false'}):
                self.assertEqual(builder.private_output(destination),destination.resolve())
                for invalid in [None,ROOT/'dist'/'private']:
                    with self.assertRaises(ValueError):builder.private_output(invalid)
            with patch.dict(os.environ,{'GITHUB_ACTIONS':'true'}):
                with self.assertRaises(ValueError):builder.private_output(destination)

if __name__=='__main__':unittest.main()
