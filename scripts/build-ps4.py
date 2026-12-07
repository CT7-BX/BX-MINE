#!/usr/bin/env python3
"""Build the experimental PS4 PRX with checked official toolchain inputs.

macOS arm64 uses the LLD shipped by official Zig. Other hosts require ld.lld.
Dependencies remain in ignored .release/toolchains; no global install is made.
"""
import argparse
import hashlib
import json
import platform
from pathlib import Path
import shutil
import subprocess
import tarfile

ROOT=Path(__file__).resolve().parents[1]
TOOLS=ROOT/'.release/toolchains'
SDK_COMMIT='bcea3c7ef01dac6d7f9f49ebf9e90fe66d86f5f7'
OO_SHA='3c7cd5bb593ca74fa1c13fd59f3938dc0fc07985167f7275063019e63abe4526'
ZIG_SHA='39f3dc5e79c22088ce878edc821dedb4ca5a1cd9f5ef915e9b3cc3053e8faefa'

def run(args,**kwargs):
    subprocess.run([str(a) for a in args],check=True,**kwargs)

def download(url,path,sha=None,git_blob=None):
    if not path.exists():
        run(['curl','-fsSL','--max-time','240','--retry','2',url,'-o',path])
    data=path.read_bytes()
    if sha and hashlib.sha256(data).hexdigest()!=sha:
        raise RuntimeError('Dependency SHA-256 mismatch: '+path.name)
    if git_blob and hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest()!=git_blob:
        raise RuntimeError('SDK source Git blob mismatch: '+path.name)

def extract(archive):
    # Archives are first authenticated against published SHA-256 values.
    with tarfile.open(archive) as package:
        for member in package.getmembers():
            target=(TOOLS/member.name).resolve()
            if target!=TOOLS.resolve() and TOOLS.resolve() not in target.parents:
                raise RuntimeError('Archive path outside dependency directory')
        package.extractall(TOOLS)

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--prepare-only',action='store_true')
    args=parser.parse_args()
    TOOLS.mkdir(parents=True,exist_ok=True)
    archive=TOOLS/'openorbis-v0.5.4.tar.gz'
    download('https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/download/v0.5.4/toolchain-llvm-18.tar.gz',archive,OO_SHA)
    oo=TOOLS/'OpenOrbis/PS4Toolchain'
    if not (oo/'include/orbis/Net.h').exists():extract(archive)
    gh=TOOLS/'goldhen-crt';(gh/'build').mkdir(parents=True,exist_ok=True)
    download(f'https://raw.githubusercontent.com/GoldHEN/GoldHEN_Plugins_SDK/{SDK_COMMIT}/crt/crtprx.c',gh/'crtprx.c',git_blob='6d143da6fc4f2b6b357123ef5dbf9eb182d17de2')
    download(f'https://raw.githubusercontent.com/GoldHEN/GoldHEN_Plugins_SDK/{SDK_COMMIT}/LICENSE',gh/'LICENSE',git_blob='2cfe87bee2941af7b3bb82b2bb492f5f1e29757c')
    cc=shutil.which('clang')
    if not cc:raise RuntimeError('clang is required')
    ld=shutil.which('ld.lld')
    if not ld:
        if platform.system()!='Darwin' or platform.machine()!='arm64':
            raise RuntimeError('Install LLVM with ld.lld for this host')
        zig_archive=TOOLS/'zig-0.14.1.tar.xz'
        download('https://ziglang.org/download/0.14.1/zig-aarch64-macos-0.14.1.tar.xz',zig_archive,ZIG_SHA)
        zig=TOOLS/'zig-aarch64-macos-0.14.1/zig'
        if not zig.exists():extract(zig_archive)
        ld=f'{zig} ld.lld'
    if args.prepare_only:return
    run([cc,'-target','x86_64-pc-linux-gnu','-ffreestanding','-nostdlib','-fno-builtin','-fPIC','-isysroot',oo,'-isystem',oo/'include','-c',gh/'crtprx.c','-o',gh/'build/crtprx.o'])
    run(['make','-C',ROOT/'plugin','ps4',f'CC={cc}',f'LD={ld}',f'OO_PS4_TOOLCHAIN={oo}',f'GOLDHEN_SDK={gh}'])
    run(['python3',ROOT/'scripts/check-ps4-build.py',ROOT/'plugin/build/bx-mine.elf',ROOT/'plugin/build/bx-mine.oelf',ROOT/'plugin/build/bx-mine.prx'])
    print('PS4 build and static format checks passed. No console validation has been performed.')

if __name__=='__main__':main()
