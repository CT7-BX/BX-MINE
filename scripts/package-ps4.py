#!/usr/bin/env python3
"""Package a statically checked experimental PRX and its install instructions."""
import hashlib
import json
from pathlib import Path
import platform
import runpy
import shutil
import zipfile

ROOT=Path(__file__).resolve().parents[1]
build=ROOT/'plugin/build'
report=runpy.run_path(str(ROOT/'scripts/check-ps4-build.py'))['inspect'](
    build/'bx-mine.elf',build/'bx-mine.oelf',build/'bx-mine.prx')
report.update({'release':'0.1.1-experimental','title_id':'CUSA00265','app_version':'03.43',
    'minecraft_target':'26.34','openorbis_version':'0.5.4',
    'openorbis_archive_sha256':'3c7cd5bb593ca74fa1c13fd59f3938dc0fc07985167f7275063019e63abe4526',
    'goldhen_sdk_commit':'bcea3c7ef01dac6d7f9f49ebf9e90fe66d86f5f7',
    'build_host':platform.system()+' '+platform.machine(),
    'sources':{name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in
        ['plugin/source/main.c','plugin/source/bridge.c','plugin/source/bridge.h','plugin/Makefile']}})
downloads=ROOT/'dist/downloads';downloads.mkdir(exist_ok=True)
license_path=ROOT/'third_party/GoldHEN-SDK-LICENSE'
license_path.parent.mkdir(exist_ok=True)
shutil.copyfile(ROOT/'.release/toolchains/goldhen-crt/LICENSE',license_path)
shutil.copyfile(build/'bx-mine.prx',downloads/'bx-mine.prx')
shutil.copyfile(ROOT/'docs/INSTALAR-PS4.md',downloads/'INSTALAR-PS4.md')
(downloads/'bx-mine-build.json').write_text(json.dumps(report,indent=2)+'\n')
target=downloads/'BX-MINE-PS4-teste-v0.1.1.zip'
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as archive:
    for source,name in [(build/'bx-mine.prx','bx-mine.prx'),(downloads/'bx-mine-build.json','build-manifest.json'),
        (ROOT/'plugin/bx-mine.ini.example','bx-mine.ini.example'),
        (ROOT/'plugin/plugins.ini.fragment','plugins.ini.fragment'),
        (ROOT/'docs/INSTALAR-PS4.md','INSTALAR-PS4.md'),(license_path,'licenses/GoldHEN-SDK-LICENSE')]:
        archive.write(source,name)
with zipfile.ZipFile(target) as archive:
    assert archive.testzip() is None
print('Experimental PS4 kit:',target.name,report['size'],'PRX bytes; SHA-256',report['sha256'])
