# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise the installed virt-manager Browse Local helper, without a VM connection."""
import json
import sys
import gi

gi.require_version('Gtk', '3.0')
from gi.repository import Gtk

sys.path.insert(0, '/usr/share/virt-manager')
# Match the installed program's startup order before importing its dialog helper.
import virtManager.config
from virtManager.error import vmmErrorDialog

operation, folder = sys.argv[1:]
parent = Gtk.Window(title='Virtual Machine Manager chooser check')
parent.show()
dialog = vmmErrorDialog(parent)
selected = dialog.browse_local(
    dialog_name='Locate ISO media' if operation != 'directory' else 'Locate folder',
    start_folder=folder,
    _type='iso' if operation != 'directory' else None,
    dialog_type=Gtk.FileChooserAction.SELECT_FOLDER if operation == 'directory' else Gtk.FileChooserAction.OPEN)
print(json.dumps({'selected': selected or ''}), flush=True)
parent.destroy()
