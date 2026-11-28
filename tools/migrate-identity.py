#!/usr/bin/env python3
"""Retire the former user-local identities after installing the Winix suite.

Run only after building/installing all three new programs. Old settings and logs
are archived, not imported; stock KDE Dolphin and its settings are untouched.
"""
from pathlib import Path
import argparse,datetime,json,os,re,shutil,signal,subprocess
from zoneinfo import ZoneInfo
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--backup',type=Path,required=True)
a=p.parse_args();home=Path.home();root=Path(__file__).resolve().parent.parent
backup=a.backup/'retired-installation';backup.mkdir(parents=True,exist_ok=True)
# Never retire a viewer with a live native operation.
old=home/'.local/bin/copyx'
if old.exists():
 status=subprocess.run([str(old),'--status'],capture_output=True,text=True)
 if status.returncode==0:
  info=json.loads(status.stdout)
  if info.get('jobs'):raise SystemExit('A native operation is active; finish it before retiring the old viewer.')
  subprocess.run([str(old),'--disable'],check=True,stdout=subprocess.DEVNULL)
  pid=info.get('pid')
  if pid:os.kill(pid,signal.SIGTERM)
 legacy=home/'.local/bin/copyx-integration'
 if legacy.exists():subprocess.run([str(legacy),'remove'],check=True)
# Migrate user-created launcher references and drive favorites, keeping their old
# exact bytes in the rollback directory. The Winix launcher itself is installed separately.
replacements={
 'org.dolphinxplorer.DolphinXplorer':'org.winix.Explorer',
 'org.dolphinxplorer.drive-':'org.winix.drive-',
 str(home/'DolphinXplorer'):str(root),
 'run-dolphinxplorer.sh':'run-winixexplorer.sh',
 'DolphinXplorer':'WinixExplorer','dolphinxplorer':'winixexplorer',
 'org.copyx.CopyX':'org.winix.Copy','CopyX':'Winix Copy',
 '/bin/copyx':'/bin/winixcopy','openpreview':'winixpreview','OpenPreview':'Winix Preview'}
def archive(path):
 if not path.exists() and not path.is_symlink():return
 dest=backup/path.relative_to(home);dest.parent.mkdir(parents=True,exist_ok=True)
 if dest.exists():dest=dest.with_name(dest.name+'.repeat-'+datetime.datetime.now().strftime('%Y%m%d%H%M%S'))
 shutil.move(str(path),dest)
for folder in [home/'.local/share/applications',home/'.config/autostart',home/'Desktop']:
 if not folder.exists():continue
 for f in list(folder.glob('*.desktop')):
  text=f.read_text()
  if not any(k in text or k in f.name for k in ('dolphinxplorer','DolphinXplorer','org.copyx','/bin/copyx','OpenPreview','openpreview')):continue
  if f.name in {'org.dolphinxplorer.DolphinXplorer.desktop','org.copyx.CopyX.desktop','openpreview.desktop'}:archive(f);continue
  newname=f.name
  for old,new in replacements.items():text=text.replace(old,new);newname=newname.replace(old,new)
  archive(f);(folder/newname).write_text(text)
# Update the running task manager through Plasma's configuration API.
script='''var changed=0; for (var panel of panels()) { for (var widget of panel.widgets()) { if (widget.type=="org.kde.plasma.icontasks" || widget.type=="org.kde.plasma.taskmanager") { widget.currentConfigGroup=["General"]; var list=widget.readConfig("launchers",[]); if (typeof list=="string") list=list.split(","); var out=[]; for (var value of list) { var updated=value.replace("org.dolphinxplorer.DolphinXplorer.desktop","org.winix.Explorer.desktop").replace("org.copyx.CopyX.desktop","org.winix.Copy.desktop"); if (updated!=value) changed++; out.push(updated); } widget.writeConfig("launchers",out); } } } print(changed);'''
subprocess.run(['qdbus6','org.kde.plasmashell','/PlasmaShell','org.kde.PlasmaShell.evaluateScript',script],check=True)
for rel in ['.local/bin/copyx','.local/bin/copyx-integration','.local/bin/copyx-run','.local/bin/copyx-log-writer',
 '.local/lib/copyx','.local/share/copyx','.local/state/copyx','.cache/copyx','.config/copyxrc',
 '.local/share/dolphinxplorer-dev','.config/dolphinxplorerrc','.config/dolphinxplorer-appearancerc',
 '.config/OpenPreview','.cache/OpenPreview','.local/share/OpenPreview',
 '.local/share/dbus-1/services/org.copyx.CopyX.service',
 '.local/share/icons/hicolor/scalable/apps/org.copyx.CopyX.svg',
 '.local/share/icons/hicolor/scalable/apps/org.dolphinxplorer.DolphinXplorer.svg']:
 archive(home/rel)
# Retire earlier development-generation profiles without touching stock Dolphin.
for folder in [home/'.config',home/'.cache',home/'.local/share',home/'.local/state']:
 if folder.exists():
  for path in list(folder.iterdir()):
   if path.name.lower().startswith(('dolphin-plus','dolphinxplorer','openpreview','copyx')):archive(path)
# Remove only the obsolete, installer-owned rule/notification group; backups keep all values.
for name,section in [('kwinrulesrc','copyx-progress-window'),('plasmanotifyrc','Applications][org.dolphinxplorer.DolphinXplorer')]:
 f=home/'.config'/name
 if not f.exists():continue
 text=f.read_text();dest=backup/'.config'/name;dest.parent.mkdir(parents=True,exist_ok=True)
 if not dest.exists():shutil.copy2(f,dest)
 text=re.sub(r'(?ms)^\['+re.escape(section)+r'\]\n.*?(?=^\[|\Z)','',text)
 f.write_text(text)
# Preview's standalone process uses its installed worker/libraries at this prefix.
for program in ['winixpreview','winixpreview-inspect']:
 dest=home/'.local/bin'/program
 if dest.is_symlink():dest.unlink()
 if dest.exists():raise SystemExit(f'Refusing to overwrite unexpected program: {dest}')
 dest.symlink_to(root/'work/install-winixpreview/bin'/program)
shutil.copy2(root/'winixpreview/integrations/org.winix.Preview.desktop',home/'.local/share/applications/org.winix.Preview.desktop')
# Install the executable behind a small launcher so CLI and desktop starts use
# the same optional components, profile and authoritative capture library.
program=home/'.local/bin/winixexplorer'
private=home/'.local/libexec/winixexplorer'
private.parent.mkdir(parents=True,exist_ok=True)
if program.exists() and program.read_bytes()[:2]!=b'#!':
    shutil.copy2(program,private)
import shlex
program.write_text('#!/bin/sh\nexec /bin/sh '+shlex.quote(str(root/'run-winixexplorer.sh'))+' "$@"\n')
program.chmod(0o755)
desktop=home/'.local/share/applications/org.winix.Explorer.desktop'
with desktop.open('a') as output:output.write('\nX-WinixExplorer-Development=true\n')
# Register the development launcher, which also supplies private capture and plugin paths.
subprocess.run(['/bin/sh',str(root/'run-winixexplorer.sh'),'--version'],check=True)
subprocess.run(['update-desktop-database',str(home/'.local/share/applications')],check=True)
print('Retired identities archived at',backup)
