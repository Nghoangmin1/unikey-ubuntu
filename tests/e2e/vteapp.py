# Cửa sổ terminal VTE (cùng thư viện với Ptyxis/GNOME Terminal) chạy lệnh cho sẵn.
import gi, sys
gi.require_version('Gtk', '3.0'); gi.require_version('Vte', '2.91')
from gi.repository import Gtk, Vte, GLib
w = Gtk.Window(); t = Vte.Terminal(); w.add(t); w.show_all(); w.present(); t.grab_focus()
t.spawn_async(Vte.PtyFlags.DEFAULT, None, ['bash', '--norc', '-c', sys.argv[1]], None, GLib.SpawnFlags.DEFAULT, None, None, -1, None, None)
Gtk.main()
