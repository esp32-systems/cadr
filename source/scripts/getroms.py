#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Fetches the CADR's microcode, and checks that it is the right one.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       getroms.py [-disk] [directory]
#
#       They are in System 100's release : its sources (4M) have the PROM and the microcode, and with -disk its
#       disk image is fetched as well (16M, which is 270M when it is here). They go in build/roms/cadr if no
#       directory is given, where the PC's emulator looks as well as in /systems/roms/cadr on its storage. "control.py
#       roms" sends them from there to the SD card. What is there already isn't fetched. See documents/roms.md.
#
import gzip,hashlib,io,os,sys,tarfile,urllib.request

SITE = "https://tumbleweed.nu/system-100-0-release/"
TARGET = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../build/roms/cadr")
SOURCES = "sys-100-0.tar.gz"
ROMS = {                                                                        # In that : SHA-256 of each
    "promh.mcr":"2c667f99f014a7130a55b255d31df02588d9396beace78abfe9325269e4ff3e6",
    "ucadr.mcr":"c62169b8ce3d675eedcdde3d989747fed7764b5b79dac63447d387823257466e",
}
DISK = "disk-sys-100-0.img"
DISK_SHA = "30c12dba3b0d4c8e992fbd64af1c708a8611143f56e8aff20971469114f980a3"

def IsRight(name,sha):
    if not os.path.exists(name): return False
    with open(name,"rb") as f: return hashlib.file_digest(f,"sha256").hexdigest() == sha

def Fetch(name):
    print("Fetching",SITE + name)
    with urllib.request.urlopen(SITE + name,timeout = 120) as r: return r.read()

def Save(target,data,sha):
    if hashlib.sha256(data).hexdigest() != sha: sys.exit(os.path.basename(target) + " isn't the right one, so it hasn't been kept")
    with open(target,"wb") as f: f.write(data)

for w in sys.argv[1:]:
    if w.startswith("-") and w != "-disk": sys.exit("getroms.py [-disk] [directory]     fetches the microcode, and the disk")
words = [ w for w in sys.argv[1:] if w != "-disk" ]
target = words[0] if words else TARGET
os.makedirs(target,exist_ok = True)
missing = { n:sha for n,sha in ROMS.items() if not IsRight(os.path.join(target,n),sha) }
if missing:
    with tarfile.open(fileobj = io.BytesIO(Fetch(SOURCES)),mode = "r:gz") as tar:
        for member in tar:                                                      # (Only read : nothing is extracted)
            name = os.path.basename(member.name)
            if member.isfile() and name in missing and "/ubin/" in member.name:
                Save(os.path.join(target,name),tar.extractfile(member).read(),missing.pop(name))
if missing: sys.exit("Not found : " + " ".join(missing))
if "-disk" in sys.argv and not IsRight(os.path.join(target,DISK),DISK_SHA):
    Save(os.path.join(target,DISK),gzip.decompress(Fetch(DISK + ".gz")),DISK_SHA)
print("They are all in",os.path.normpath(target))
