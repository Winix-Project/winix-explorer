# SPDX-License-Identifier: GPL-2.0-or-later
import json
import sys
import gi
gi.require_version('Gtk', '3.0')
from gi.repository import Gtk

operation, folder = sys.argv[1:]
action = {'save': Gtk.FileChooserAction.SAVE, 'directory': Gtk.FileChooserAction.SELECT_FOLDER}.get(operation, Gtk.FileChooserAction.OPEN)
dialog = Gtk.FileChooserNative.new('GTK choose', None, action, '_Save' if operation == 'save' else '_Open', '_Cancel')
dialog.set_current_folder(folder)
if operation == 'save':
    dialog.set_current_name('new.txt')
text = Gtk.FileFilter(); text.set_name('Text'); text.add_pattern('*.txt'); dialog.add_filter(text)
result = dialog.run()
print(json.dumps({'selected': dialog.get_filename() if result == Gtk.ResponseType.ACCEPT else ''}), flush=True)
dialog.destroy()
