# SPDX-License-Identifier: GPL-2.0-or-later
"""Drive a disposable Chromium profile against a local file input/download."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import urllib.request
import websocket

operation, folder = sys.argv[1:]
with tempfile.TemporaryDirectory(prefix='winix-browser-chooser-') as temporary:
    profile = Path(temporary)
    (profile / 'Default').mkdir()
    (profile / 'Default/Preferences').write_text(json.dumps({'download': {'prompt_for_download': True, 'default_directory': folder}}))
    html = profile / 'fixture.html'
    html.write_text('<input id="file" type="file"><a id="save" download="new.txt" href="data:text/plain,fixture">Save</a>')
    log = (profile / 'browser.log').open('w+')
    browser = subprocess.Popen([os.environ['WINIX_CHOOSER_TEST_BROWSER'], '--user-data-dir=' + str(profile), '--remote-debugging-port=0',
        '--no-first-run', '--no-default-browser-check', '--disable-background-networking', '--disable-component-update', '--disable-sync',
        '--disable-gpu', '--password-store=basic', '--ozone-platform=' + ('wayland' if os.environ.get('WINIX_CHOOSER_TEST_WAYLAND') else 'x11'), html.as_uri()], stdout=log, stderr=log)
    try:
        deadline = time.monotonic() + 15
        while not (profile / 'DevToolsActivePort').is_file():
            if browser.poll() is not None or time.monotonic() > deadline:
                log.seek(0); raise RuntimeError(log.read())
            time.sleep(0.1)
        port = (profile / 'DevToolsActivePort').read_text().splitlines()[0]
        while True:
            with urllib.request.urlopen(f'http://127.0.0.1:{port}/json/list') as response:
                pages = json.load(response)
            page = next((item for item in pages if item.get('url') == html.as_uri()), None)
            if page:
                break
            if time.monotonic() > deadline:
                raise RuntimeError('The local browser fixture did not load.')
            time.sleep(0.1)
        ws = websocket.create_connection(page['webSocketDebuggerUrl'], timeout=15, suppress_origin=True)
        sequence = 0

        def command(method, params):
            global sequence
            sequence += 1
            ws.send(json.dumps({'id': sequence, 'method': method, 'params': params}))
            while True:
                reply = json.loads(ws.recv())
                if reply.get('id') == sequence:
                    if 'error' in reply:
                        raise RuntimeError(reply['error'])
                    result = reply.get('result', {})
                    if 'exceptionDetails' in result:
                        raise RuntimeError(result['exceptionDetails'])
                    return result

        while not command('Runtime.evaluate', {'expression': "!!document.getElementById('file')", 'returnByValue': True})['result'].get('value'):
            if time.monotonic() > deadline:
                raise RuntimeError('The local browser fixture DOM did not load.')
            time.sleep(0.1)
        command('Runtime.evaluate', {'expression': "document.getElementById('%s').click()" % ('save' if operation == 'save' else 'file'), 'userGesture': True})
        deadline = time.monotonic() + 20
        selected = ''
        while time.monotonic() < deadline:
            if operation == 'save':
                destination = Path(folder) / 'new.txt'
                if destination.exists():
                    assert destination.read_text() == 'fixture'
                    selected = str(destination)
                    break
            else:
                result = command('Runtime.evaluate', {'expression': "document.getElementById('file').files[0]"})['result']
                if result.get('className') == 'File' and result.get('objectId'):
                    selected = command('DOM.getFileInfo', {'objectId': result['objectId']})['path']
                    break
                if operation == 'cancel' and deadline - time.monotonic() < 16:
                    break
            time.sleep(0.1)
        if operation != 'cancel' and not selected:
            raise RuntimeError('The browser did not receive the file chooser result.')
        print(json.dumps({'selected': selected}), flush=True)
        ws.close()
    finally:
        browser.terminate()
        try:
            browser.wait(timeout=4)
        except subprocess.TimeoutExpired:
            browser.kill(); browser.wait()
        log.close()
