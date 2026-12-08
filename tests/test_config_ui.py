"""Host regression of the actual UI source with simulated PS4 API failures."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class UIRegression(unittest.TestCase):
    def test_module_loading_and_dialog_failures(self):
        with tempfile.TemporaryDirectory() as folder:
            folder=Path(folder)
            (folder/'payload.h').write_text('static const unsigned char bx_payload[]={0x4f,0x15,0x3d,0x1d};\n')
            app=folder/'ui-check'
            subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',
                            '-fsanitize=address,undefined','-fno-omit-frame-pointer',
                            '-I',str(folder),str(ROOT/'tests/config_ui_regression.c'),
                            str(ROOT/'ps4-config/core.c'),str(ROOT/'plugin/source/power.c'),
                            '-o',str(app)],check=True)
            data=folder/'data';data.mkdir();(data/'GoldHEN').mkdir()
            subprocess.run([str(app)],check=True,timeout=15,env={**os.environ,'BX_UI_TEST_ROOT':str(data)})
if __name__=='__main__':unittest.main()
