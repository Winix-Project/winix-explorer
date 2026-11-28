#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run an application with optional Winix portal routing, without a new login."""
import json
import os
from pathlib import Path
import sys

if len(sys.argv) < 2:
    raise SystemExit('Usage: winixexplorer-filechooser-run PROGRAM [ARGUMENT ...]')
state = Path(os.environ.get('XDG_STATE_HOME', Path.home() / '.local/state')) / 'winixexplorer/filechooser/integration.json'
try:
    settings = json.loads(state.read_text())
except (OSError, ValueError):
    settings = {}
if settings.get('enabled') and settings.get('toolkits'):
    os.environ['GTK_USE_PORTAL'] = '1'
    os.environ['QT_QPA_PLATFORMTHEME'] = 'xdgdesktopportal'
    plugin = settings.get('qt_plugin_root')
    if plugin:
        os.environ['QT_PLUGIN_PATH'] = plugin + (':' + os.environ['QT_PLUGIN_PATH'] if os.environ.get('QT_PLUGIN_PATH') else '')
os.execvp(sys.argv[1], sys.argv[1:])
