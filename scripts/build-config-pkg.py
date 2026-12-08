#!/usr/bin/env python3
"""Build and extract-verify BX-MINE Config. This script never contacts a PS4."""
import hashlib
import argparse
import json
import os
from pathlib import Path
import platform
import re
import shutil
import struct
import subprocess
import sys
import zlib

ROOT=Path(__file__).resolve().parents[1]
TOOLS=ROOT/".release/toolchains"
OO=TOOLS/"OpenOrbis/PS4Toolchain"
BUILD=ROOT/".release/config-pkg"
IMAGE=BUILD/"image"
OUTPUT=ROOT/"dist/downloads"
CONTENT="IV0000-BXMC00001_00-BXMINECONFIG0001"
NAME="BX-MINE-Config-v0.2.3.pkg"
LIBPKG="643477263b2644e0803e0f58b8726ea4e3f3b7d4"
def load_power_config(path):
    if path.stat().st_size>128:
        raise ValueError("Invalid console activation file")
    content=path.read_bytes().replace(b"\r\n",b"\n")
    if not re.fullmatch(rb"enabled=true\ntoken=[a-f0-9]{64}\n",content):
        raise ValueError("Expected only an enabled Auto Power console capability")
    return content

def stage_power_config(image,content):
    image.mkdir(parents=True,exist_ok=True)
    path=image/"bx-mine-power.ini"
    path.unlink(missing_ok=True)
    if content is not None:
        path.write_bytes(content);path.chmod(0o600)

def private_output(path):
    if path is None or path.resolve().is_relative_to(ROOT):
        raise ValueError("Private packages require an output directory outside the Git repository")
    if os.environ.get("GITHUB_ACTIONS")=="true":
        raise ValueError("Configured private packages are not published by GitHub Actions")
    return path.resolve()
def run(args,**kwargs):
    print("+"," ".join(map(str,args)),flush=True)
    return subprocess.run(list(map(str,args)),check=True,**kwargs)

def sfo(file):
    values={"APP_TYPE":1,"APP_VER":("01.04",8),"ATTRIBUTE":0,"CATEGORY":("gd",4),
            "CONTENT_ID":(CONTENT,48),"DOWNLOAD_DATA_SIZE":0,"SYSTEM_VER":0,
            "TITLE":("BX-MINE Config",128),"TITLE_ID":("BXMC00001",12),"VERSION":("01.00",8)}
    keys=b"";data=b"";entries=b""
    for key,v in sorted(values.items()):
        ko=len(keys);keys+=key.encode()+b"\0";do=len(data)
        if isinstance(v,int):raw=struct.pack("<I",v);fmt=0x0404;maxsize=4
        else:raw=v[0].encode()+b"\0";fmt=0x0204;maxsize=v[1]
        assert len(raw)<=maxsize
        entries+=struct.pack("<HHIII",ko,fmt,len(raw),maxsize,do)
        data+=raw+b"\0"*(maxsize-len(raw))
    kt=20+len(entries);dt=(kt+len(keys)+3)&~3
    file.write_bytes(struct.pack("<IIIII",0x46535000,0x101,kt,dt,len(values))+entries+keys+b"\0"*(dt-kt-len(keys))+data)

def icon(file):
    pixels=bytearray(bytes((16,18,24))*512*512)
    def rect(x,y,w,h,color):
        for yy in range(y,y+h):
            for xx in range(x,x+w):
                i=3*(yy*512+xx);pixels[i:i+3]=bytes(color)
    rect(40,40,432,432,(30,33,42));rect(40,434,432,38,(204,46,58))
    font={"B":["11110","10001","10001","11110","10001","10001","11110"],
          "X":["10001","10001","01010","00100","01010","10001","10001"],
          "C":["01111","10000","10000","10000","10000","10000","01111"],
          "O":["01110","10001","10001","10001","10001","10001","01110"],
          "N":["10001","11001","11001","10101","10011","10011","10001"],
          "F":["11111","10000","10000","11110","10000","10000","10000"],
          "I":["111","010","010","010","010","010","111"],
          "G":["01111","10000","10000","10111","10001","10001","01111"]}
    def text(txt,x,y,scale,color):
        for ch in txt:
            rows=font[ch]
            for yy,row in enumerate(rows):
                for xx,v in enumerate(row):
                    if v=="1":rect(x+xx*scale,y+yy*scale,scale,scale,color)
            x+=(len(rows[0])+1)*scale
    text("BX",84,100,30,(245,245,247));text("CONFIG",93,354,10,(245,245,247))
    raw=b"".join(b"\0"+pixels[y*1536:(y+1)*1536] for y in range(512))
    def chunk(name,data):return struct.pack(">I",len(data))+name+data+struct.pack(">I",zlib.crc32(name+data))
    file.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",512,512,8,2,0,0,0))+chunk(b"IDAT",zlib.compress(raw,9))+chunk(b"IEND",b""))

def pkgtool():
    if platform.system()=="Darwin":
        return [OO/"bin/macos/PkgTool.Core"]
    source=TOOLS/"LibOrbisPkg"
    if not source.exists():
        run(["git","clone","--no-checkout","https://github.com/maxton/LibOrbisPkg.git",source])
        run(["git","-C",source,"checkout","--detach",LIBPKG])
    got=subprocess.check_output(["git","-C",str(source),"rev-parse","HEAD"],text=True).strip()
    assert got==LIBPKG,"Unexpected packaging source revision"
    for project in ("PkgTool.Core/PkgTool.Core.csproj","LibOrbisPkg.Core/LibOrbisPkg.Core.csproj"):
        p=source/project
        p.write_text(p.read_text(encoding="utf-8-sig").replace("netcoreapp3.0","net8.0"),encoding="utf-8")
    destination=BUILD/"pkgtool"
    run(["dotnet","build",source/"PkgTool.Core/PkgTool.Core.csproj","-c","Release","-o",destination,"--nologo"])
    return ["dotnet",destination/"PkgTool.Core.dll"]

def main():
    global BUILD,IMAGE,OUTPUT,NAME
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--power-config",type=Path,help="Private console activation INI; never a Falix API key")
    parser.add_argument("--output-dir",type=Path)
    args=parser.parse_args()
    content=None
    if args.power_config:
        OUTPUT=private_output(args.output_dir)
        content=load_power_config(args.power_config)
        BUILD=ROOT/".release/config-pkg-private";IMAGE=BUILD/"image"
        NAME=NAME.replace(".pkg","-configurado.pkg")
    elif args.output_dir:OUTPUT=args.output_dir.resolve()
    run([sys.executable,ROOT/"scripts/build-ps4.py"])
    IMAGE.mkdir(parents=True,exist_ok=True);OUTPUT.mkdir(parents=True,exist_ok=True)
    stage_power_config(IMAGE,content)
    payload=(ROOT/"plugin/build/bx-mine.prx").read_bytes()
    (OUTPUT/"bx-mine-autopower-v0.2.3.prx").write_bytes(payload)
    (BUILD/"payload.h").write_text("static const unsigned char bx_payload[]={"+",".join(str(x) for x in payload)+"};\n")
    cc=shutil.which("clang");found_ld=shutil.which("ld.lld")
    ld=[found_ld] if found_ld else [TOOLS/"zig-aarch64-macos-0.14.1/zig","ld.lld"]
    assert cc and Path(ld[0]).exists(),"LLVM clang and ld.lld are required"
    objects=[]
    for name in ("core","main","power"):
        obj=BUILD/(name+".o");objects.append(obj)
        source=ROOT/"plugin/source/power.c" if name=="power" else ROOT/"ps4-config"/(name+".c")
        run([cc,"--target=x86_64-pc-freebsd12-elf","-std=c11","-fPIC","-funwind-tables","-O2",
             "-Wall","-Wextra","-Werror","-isysroot",OO,"-isystem",OO/"include","-I",BUILD,
             "-c",source,"-o",obj])
    elf=BUILD/"config.elf";oelf=BUILD/"config.oelf"
    run([*ld,"-m","elf_x86_64","-pie","--script",OO/"link.x","--eh-frame-hdr",
         *objects,OO/"lib/crt1.o","-L"+str(OO/"lib"),"-lc","-lkernel",
         "-lSceMsgDialog","-lSceCommonDialog","-lSceSysmodule","-lSceNetCtl","-lSceNet","-lSceUserService","-lSceSystemService","-o",elf])
    osname="macos" if platform.system()=="Darwin" else "linux"
    tool=OO/"bin"/osname/("create-fself-macos" if osname=="macos" else "create-fself")
    run([tool,"-in="+str(elf),"-out="+str(oelf),"--eboot",IMAGE/"eboot.bin","--paid","0x3800000000000011"],env={**os.environ,"OO_PS4_TOOLCHAIN":str(OO)})
    raw=(IMAGE/"eboot.bin").read_bytes()
    assert struct.unpack_from("<I",raw)[0]==0x1D3D154F
    assert payload in elf.read_bytes(),"Embedded PRX missing from ELF"
    (IMAGE/"sce_sys/about").mkdir(parents=True,exist_ok=True)
    (IMAGE/"sce_module").mkdir(exist_ok=True)
    sfo(IMAGE/"sce_sys/param.sfo");icon(IMAGE/"sce_sys/icon0.png")
    for name in ("libc.prx","libSceFios2.prx"):
        choices=[OO/"samples/dialogs/sce_module"/name,OO/"samples/piglet/sce_module"/name,OO/"src/modules"/name]
        src=next((p for p in choices if p.exists()),None)
        assert src,"Required homebrew module missing: "+name
        shutil.copyfile(src,IMAGE/"sce_module"/name)
    rights=next((p for p in (OO/"samples/dialogs/sce_sys/about/right.sprx",OO/"samples/piglet/sce_sys/about/right.sprx") if p.exists()),None)
    assert rights,"Homebrew right.sprx missing from the official toolchain"
    shutil.copyfile(rights,IMAGE/"sce_sys/about/right.sprx")
    shutil.copyfile(ROOT/"third_party/GoldHEN-SDK-LICENSE",IMAGE/"GoldHEN-SDK-LICENSE.txt")
    shutil.copyfile(OO/"LICENSE",IMAGE/"OpenOrbis-LICENSE.txt")
    pack=pkgtool()
    files=sorted(p.relative_to(IMAGE).as_posix() for p in IMAGE.rglob("*") if p.is_file() and p.name!="pkg.gp4")
    run([OO/"bin"/osname/"create-gp4","-out","pkg.gp4","--content-id="+CONTENT,"--files"," ".join(files)],cwd=IMAGE)
    run([*pack,"pkg_build",IMAGE/"pkg.gp4",BUILD])
    built=BUILD/(CONTENT+".pkg");assert built.is_file()
    validation=subprocess.check_output([str(x) for x in [*pack,"pkg_validate",built]],text=True)
    print(validation);assert "[ERROR]" not in validation and "[OK]" in validation,"PKG validation failed"
    (BUILD/"validation.txt").write_text(validation)
    extracted=BUILD/"extracted";extracted.mkdir(exist_ok=True)
    run([*pack,"pkg_makegp4","--passcode","0"*32,built,extracted])
    for relative in files:
        source=IMAGE/relative;target=extracted/relative
        if not target.is_file():
            matches=[p for p in extracted.rglob(source.name) if p.is_file() and p.as_posix().endswith(relative)]
            assert len(matches)==1,"Missing extracted file: "+relative
            target=matches[0]
        if relative=="sce_sys/param.sfo":
            def fields(p):
                b=p.read_bytes();assert b[:4]==b"\x00PSF"
                keys,values,count=struct.unpack_from("<III",b,8);out={}
                for i in range(count):
                    ko,fmt,n,cap,vo=struct.unpack_from("<HHIII",b,20+i*16)
                    key=b[keys+ko:b.index(0,keys+ko)].decode()
                    out[key]=(fmt,b[values+vo:values+vo+n])
                return out
            original=fields(source);actual=fields(target)
            assert all(actual.get(k)==v for k,v in original.items()),"Extracted SFO metadata mismatch"
        else:
            assert hashlib.sha256(source.read_bytes()).digest()==hashlib.sha256(target.read_bytes()).digest(),"Extracted file mismatch: "+relative
    final=OUTPUT/NAME;shutil.copyfile(built,final)
    info={"name":NAME,"title_id":"BXMC00001","version":"0.2.3","size":final.stat().st_size,
          "sha256":hashlib.sha256(final.read_bytes()).hexdigest(),"embedded_prx_sha256":hashlib.sha256(payload).hexdigest(),
          "package_validation":"passed; extracted files match the input image","hardware_tested":False,
          "first_install_bridge_enabled":False,"target":"Minecraft CUSA00265 / APP_VER 03.43",
          "private_configuration":content is not None,
          "auto_power":"included console capability; Instalar tudo imports it automatically" if content is not None else "requires owner enrollment and USB INI import; idle shutdown managed by Falix",
          "server":"167.235.93.185:24919","source_commit":os.environ.get("GITHUB_SHA","local"),
          "requires":"GoldHEN active; enable Plugin Loader manually if disabled"}
    (OUTPUT/"BX-MINE-Config-build.json").write_text(json.dumps(info,indent=2)+"\n")
    print(json.dumps(info,indent=2))
if __name__=="__main__":main()
