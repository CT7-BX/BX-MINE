#!/usr/bin/env python3
"""Build the public source ZIP and a self-contained offline dashboard."""
import base64
import argparse
from pathlib import Path
import zipfile

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--output-dir',type=Path,default=ROOT.parent.parent/'outputs')
args=parser.parse_args()
OUTPUT=args.output_dir.resolve()
OUTPUT.mkdir(parents=True,exist_ok=True)
name='BX-MINE-v0.1-projeto.zip'
target=OUTPUT/name
files=[]
for directory in ('dist','plugin','server','tests','docs','scripts','worker'):
    for path in sorted((ROOT/directory).rglob('*')):
        rel=path.relative_to(ROOT)
        if not path.is_file() or path.is_symlink():continue
        if any(part in ('build','data','backups','bedrock','__pycache__','downloads') for part in rel.parts):continue
        if path.name.startswith('.') or path.suffix=='.pyc':continue
        files.append(path)
files.extend([ROOT/'README.md',ROOT/'compose.yaml',ROOT/'.gitignore'])
with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as archive:
    for path in files:
        archive.write(path,Path('BX-MINE')/path.relative_to(ROOT))
with zipfile.ZipFile(target) as archive:
    assert archive.testzip() is None
    assert not any('admin-token' in name or name.endswith('.prx') for name in archive.namelist())
downloads=ROOT/'dist/downloads'
downloads.mkdir(exist_ok=True)
(downloads/name).write_bytes(target.read_bytes())
html=(ROOT/'dist/index.html').read_text()
html=html.replace('<link rel="stylesheet" href="styles.css">','<style>'+(ROOT/'dist/styles.css').read_text()+'</style>')
html=html.replace('<script defer src="app.js"></script>','<script defer src="app.js"></script>')
html=html.replace('<script defer src="app.js"></script>','')
html=html.replace('</body>','<script>'+(ROOT/'dist/app.js').read_text()+'</script></body>')
html=html.replace('href="downloads/'+name+'"','href="data:application/zip;base64,'+base64.b64encode(target.read_bytes()).decode()+'"')
(OUTPUT/'BX-MINE-v0.1.html').write_text(html)
print(f'ZIP: {len(files)} files, {target.stat().st_size} bytes; offline HTML: {(OUTPUT/"BX-MINE-v0.1.html").stat().st_size} bytes')
