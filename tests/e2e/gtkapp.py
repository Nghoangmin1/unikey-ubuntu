import gi, sys
v, out = sys.argv[1], sys.argv[2]
gi.require_version('Gtk', v[0] + '.0')
from gi.repository import Gtk, GLib
def dump(s): open(out, 'w', encoding='utf-8').write(s)
if v == '3':
    w = Gtk.Window(); t = Gtk.TextView(); b = t.get_buffer(); w.add(t); w.set_default_size(500, 300)
    b.connect('changed', lambda b: dump(b.get_text(b.get_start_iter(), b.get_end_iter(), True))); w.show_all(); w.present(); dump(''); Gtk.main()
else:
    app = Gtk.Application()
    def act(a):
        w = Gtk.ApplicationWindow(application=a, default_width=500, default_height=300)
        if v in ('4e', '4p'):
            t = Gtk.PasswordEntry() if v == '4p' else Gtk.Entry(); t.connect('changed', lambda e: dump(e.get_text()))
        else:
            t = Gtk.TextView(); b = t.get_buffer(); b.connect('changed', lambda b: dump(b.get_text(b.get_start_iter(), b.get_end_iter(), True)))
        if v == '4': w.maximize()
        w.set_child(t); w.present(); t.grab_focus(); dump('')
    app.connect('activate', act); app.run([])
