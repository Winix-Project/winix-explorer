#!/usr/bin/env python3
"""Regenerate the consolidated Winix host patch from its effective source.
Canonical additions remain readable and are overlaid by reconstruct-host.py.
"""
from pathlib import Path
import argparse,hashlib,lzma,shutil,subprocess,tempfile
root=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--source-dir',type=Path,default=root/'work/source')
args=parser.parse_args()
source=args.source_dir.resolve();additions=root/'changes/additions'
# Use the same verified inputs as the reconstruction tool.
checks={
 'dolphin_25.04.3-1+deb13u1.dsc':'61381769d0d81b17e5748e49fafddf2ad524d675eedeba26ca8f4e723f4c326b',
 'dolphin_25.04.3.orig.tar.xz':'e822faf02d3d727faf14789eacd331288cb8a74bb9b9881f1e7cd1789752c3f1',
 'dolphin_25.04.3-1+deb13u1.debian.tar.xz':'0450627ca82cf8668c821aeff38e8ced176b5b811dedfd0ea8bc45b7cdb14d83'}
for name,digest in checks.items():
 if hashlib.sha256((root/'work/downloads'/name).read_bytes()).hexdigest()!=digest:raise SystemExit('Unverified source input: '+name)
with tempfile.TemporaryDirectory(prefix='winix-patch-') as temp:
 temp=Path(temp);before=temp/'before';after=temp/'after'
 result=subprocess.run(['dpkg-source','--no-check','-x',str(root/'work/downloads/dolphin_25.04.3-1+deb13u1.dsc'),str(before)],capture_output=True,text=True)
 if result.returncode:raise SystemExit(result.stderr)
 shutil.copytree(source,after,symlinks=True,ignore=shutil.ignore_patterns('.pc','.git','__pycache__'))
 shutil.rmtree(before/'.pc',ignore_errors=True)
 for item in additions.rglob('*'):
  if not item.is_file():continue
  rel=item.relative_to(additions);effective=source/rel
  if not effective.exists() or effective.read_bytes()!=item.read_bytes():raise SystemExit('Unsynchronized canonical addition: '+str(rel))
  target=after/rel
  if target.exists() or target.is_symlink():target.unlink()
  original=before/rel
  if original.exists():target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(original,target)
 diff=subprocess.run(['git','diff','--no-index','--binary','--no-renames','before','after'],cwd=temp,capture_output=True)
 if diff.returncode not in (0,1):raise SystemExit(diff.stderr.decode())
 patch=diff.stdout
 for old,new in [(b'a/before/',b'a/'),(b'a/after/',b'a/'),(b'b/before/',b'b/'),(b'b/after/',b'b/')]:patch=patch.replace(old,new)
 destination=root/'changes/patches/winixexplorer-host.patch.xz'
 destination.write_bytes(lzma.compress(patch,preset=9))
 print(destination, len(patch),'uncompressed bytes')
