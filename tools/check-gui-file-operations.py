#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JokanderX
# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise installed GUI copy, F2 rename, cut/move and permanent delete.

Uses an isolated Xvfb display, private D-Bus session and temporary application
profile. Requires Xvfb, xauth, Openbox, xclip and xdotool >= 4.20260303.1.
Older xdotool versions can inject Alt with function keys on xkb-data >= 2.46.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

from gui_test_support import select_and_copy, wait_until

MINIMUM_XDOTOOL = (4, 20260303, 1)


def run_check(args):
    out=args.output_dir;out.mkdir(parents=True,exist_ok=True)
    results={};timings={};root=Path(tempfile.mkdtemp(prefix='winix-gui-operations-'));source=root/'source';dest=root/'destination';source.mkdir();dest.mkdir();payload=b'Winix GUI copy, rename, move and delete fixture\n';(source/'sample.txt').write_bytes(payload)
    env=dict(os.environ,QT_FORCE_STDERR_LOGGING='1',QT_QPA_PLATFORM='xcb',QT_QUICK_BACKEND='software',HOME=str(root),XDG_CONFIG_HOME=str(root/'config'),XDG_CACHE_HOME=str(root/'cache'),XDG_DATA_HOME=str(root/'data'),XDG_STATE_HOME=str(root/'state'),XDG_CURRENT_DESKTOP='KDE',KDE_FULL_SESSION='true')
    log=(out/'gui-application.log').open('w');wm=subprocess.Popen(['openbox','--sm-disable'],env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True);time.sleep(1);app=subprocess.Popen(['/usr/bin/winix-explorer','--new-window',str(source)],env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
    def xd(*arguments):return subprocess.check_output([args.xdotool,*arguments],text=True,timeout=12).strip()
    def wait_for(predicate,label,timeout=20):
     started=time.monotonic()
     wait_until(predicate,label,alive=lambda:app.poll() is None,timeout=timeout)
     timings[label]=round(time.monotonic()-started,3)
    def key(*keys):xd('key','--clearmodifiers',*keys);time.sleep(.35)
    def go(path):
     key('ctrl+l');xd('type','--clearmodifiers','--delay','2',str(path));key('Return')
     wait_for(lambda:xd('getwindowname',window).startswith(path.name+' \u2014 '),'navigation to '+path.name)
    def focus_view():
     geometry=dict(line.split('=',1) for line in xd('getwindowgeometry','--shell',window).splitlines() if '=' in line)
     xd('mousemove','--window',window,str(int(geometry['WIDTH'])*3//5),str(int(geometry['HEIGHT'])*3//5));xd('click','1')
    def clipboard():
     return subprocess.run(['xclip','-selection','clipboard','-o','-target','text/uri-list'],capture_output=True,text=True,timeout=5)
    def selected_file(path,select,copy=lambda:key('ctrl+c'),label='file selection readiness'):
     focus_view()
     attempts=select_and_copy(path.as_uri(),select=select,copy=copy,clipboard=clipboard,alive=lambda:app.poll() is None,label=label)
     return {'passed':True,'selection_attempts':attempts,'clipboard_uri':path.as_uri()}
    def save():(out/'gui-operations.json').write_text(json.dumps({'fixture':str(root),'checks':results,'timings_seconds':timings,'readiness_deadline_seconds':20,'display':'Xvfb/X11','application':'installed package executable','xdotool':args.xdotool,'xdotool_version':args.xdotool_version,'rename_route':'F2'},indent=2)+'\n')
    try:
     windows=[]
     def window_ready():
      nonlocal windows
      p=subprocess.run([args.xdotool,'search','--onlyvisible','--class','winixexplorer'],capture_output=True,text=True)
      windows=p.stdout.splitlines();return bool(windows)
     wait_for(window_ready,'main window')
     window=windows[-1];xd('windowactivate','--sync',window);xd('windowfocus','--sync',window);time.sleep(1)
     results['startup']={'passed':True,'window_id':window,'title':xd('getwindowname',window),'active_window':xd('getactivewindow'),'focus_window':xd('getwindowfocus')};save()
     results['copy-readiness']=selected_file(source/'sample.txt',lambda:key('ctrl+a'),label='source selection/copy readiness');save()
     go(dest);focus_view();key('ctrl+v');wait_for(lambda:(dest/'sample.txt').is_file(),'copy');assert(dest/'sample.txt').read_bytes()==payload
     results['copy']={'passed':True,'bytes_verified':True};save()
     results['rename-readiness']=selected_file(dest/'sample.txt',lambda:key('ctrl+a'),label='rename selection readiness');save()
     key('F2');key('ctrl+a');xd('type','--clearmodifiers','--delay','5','renamed.txt');key('Return');wait_for(lambda:(dest/'renamed.txt').exists(),'rename');assert not(dest/'sample.txt').exists()
     results['rename']={'passed':True};save()
     key('Escape');key('Escape')
     results['cut-readiness']=selected_file(dest/'renamed.txt',lambda:key('ctrl+a'),copy=lambda:key('ctrl+x'),label='cut selection readiness');save()
     clipboard_uri=subprocess.check_output(['xclip','-selection','clipboard','-o','-target','text/uri-list'],text=True,timeout=5).strip();cut=subprocess.check_output(['xclip','-selection','clipboard','-o','-target','application/x-kde-cutselection'],text=True,timeout=5).strip();results['cut-clipboard']={'passed':clipboard_uri==(dest/'renamed.txt').as_uri() and cut=='1','uri':clipboard_uri,'cut_flag':cut};save();assert results['cut-clipboard']['passed'];go(source);key('ctrl+v');wait_for(lambda:(source/'renamed.txt').is_file() and not(dest/'renamed.txt').exists(),'move');assert(source/'renamed.txt').read_bytes()==payload
     results['move']={'passed':True,'bytes_verified':True};save()
     def select_moved_file():
      key('Escape');xd('type','--clearmodifiers','--delay','5','renamed.txt')
     results['delete-readiness']=selected_file(source/'renamed.txt',select_moved_file,label='delete selection readiness');save()
     key('shift+Delete');time.sleep(.5);key('Return');wait_for(lambda:not(source/'renamed.txt').exists(),'delete')
     assert(source/'sample.txt').read_bytes()==payload
     results['delete']={'passed':True,'original_fixture_preserved':True};save()
    except Exception as e:
     results['error']={'passed':False,'type':type(e).__name__,'message':str(e)};save()
     diagnostics={}
     for label,command in [('clipboard',['xclip','-selection','clipboard','-o','-target','text/uri-list']),('focus',[args.xdotool,'getwindowfocus']),('visible_windows',[args.xdotool,'search','--onlyvisible','--class','winixexplorer'])]:
      try:
       state=subprocess.run(command,capture_output=True,text=True,timeout=2)
       diagnostics[label]={'exit':state.returncode,'stdout':state.stdout,'stderr':state.stderr}
      except subprocess.TimeoutExpired:diagnostics[label]={'timeout':True}
     for label,path in [('process_wait_channel',Path(f'/proc/{app.pid}/wchan')),('io_pressure',Path('/proc/pressure/io')),('memory_pressure',Path('/proc/pressure/memory'))]:
      try:diagnostics[label]=path.read_text()
      except OSError:pass
     (out/'gui-diagnostics.json').write_text(json.dumps(diagnostics,indent=2)+'\n')
    finally:
     if app.poll() is None:
      os.killpg(app.pid,signal.SIGTERM)
      try:app.wait(timeout=5)
      except subprocess.TimeoutExpired:os.killpg(app.pid,signal.SIGKILL);app.wait()
     if wm.poll() is None:
      wm.terminate()
      try:wm.wait(timeout=5)
      except subprocess.TimeoutExpired:wm.kill();wm.wait()
     log.close()
     shutil.rmtree(root)
    print(json.dumps(results,indent=2),flush=True)
    return 1 if 'error' in results else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--xdotool', default='xdotool', help='Path to the QA input tool; a private build is supported')
    parser.add_argument('--isolated-child', action='store_true', help=argparse.SUPPRESS)
    args = parser.parse_args()
    tool = shutil.which(args.xdotool)
    if not tool:
        parser.error('xdotool was not found')
    args.xdotool = str(Path(tool).resolve())
    version = subprocess.check_output([args.xdotool, '--version'], text=True).strip()
    match = re.search(r'(\d+)\.(\d+)\.(\d+)', version)
    if not match or tuple(map(int, match.groups())) < MINIMUM_XDOTOOL:
        parser.error('Use xdotool >= 4.20260303.1: older versions can inject Alt with F2 on modern XKB. This is a QA tool error, not an application failure.')
    args.xdotool_version = version
    args.output_dir = args.output_dir.resolve()
    if not args.isolated_child:
        environment = dict(os.environ)
        for name in ('LD_PRELOAD', 'LD_LIBRARY_PATH', 'QT_PLUGIN_PATH', 'QT_QPA_PLATFORMTHEME', 'WAYLAND_DISPLAY', 'DBUS_SESSION_BUS_ADDRESS', 'SESSION_MANAGER'):
            environment.pop(name, None)
        command = ['xvfb-run', '-a', '-s', '-screen 0 1280x800x24',
                   'dbus-run-session', '--config-file', str(Path(__file__).parent / 'fixtures/session.conf'),
                   '--', sys.executable, '-B', str(Path(__file__).resolve()), '--isolated-child',
                   '--xdotool', args.xdotool, '--output-dir', str(args.output_dir)]
        return subprocess.call(command, env=environment)
    return run_check(args)


if __name__ == '__main__':
    raise SystemExit(main())
