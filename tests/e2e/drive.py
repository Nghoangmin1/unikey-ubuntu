import gi, glob, os, re, sys, urllib.parse, time, subprocess, threading, http.server, json, shutil, signal
gi.require_version('Gio', '2.0')
from gi.repository import Gio, GLib
W, HERE = os.environ['W'], os.environ['HERE']
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
def call(name, path, iface, m, args=None):
    return bus.call_sync(name, path, iface, m, args, None, 0, 10000, None)
RD = 'org.gnome.Mutter.RemoteDesktop'
def until(f, timeout, step=0.1):
    end = time.time() + timeout
    while time.time() < end:
        try:
            if f(): return True
        except GLib.Error: pass
        time.sleep(step)
    return False
def prop(m, *a): return call('org.gnome.Shell', '/org/gnome/Shell', 'org.freedesktop.DBus.Properties', m, GLib.Variant(*a))
def overview(): return prop('Get', '(ss)', ('org.gnome.Shell', 'OverviewActive')).unpack()[0]
def leave_overview():
    if overview(): prop('Set', '(ssv)', ('org.gnome.Shell', 'OverviewActive', GLib.Variant('b', False)))
    return not overview()
if not until(leave_overview, 20): sys.exit('HỎNG shell không khởi động được')
if not until(lambda: os.path.exists(W + '/engine.log'), 10): print('   (engine chưa chạy)')
sess = call(RD, '/org/gnome/Mutter/RemoteDesktop', RD, 'CreateSession').unpack()[0]
call(RD, sess, RD + '.Session', 'Start')
KEYS = {**{c: k for c, k in zip('1234567890', range(2, 12))}, **{c: k for c, k in zip('qwertyuiop[]', range(16, 28))},
        **{c: k for c, k in zip('asdfghjkl', range(30, 39))}, **{c: k for c, k in zip('zxcvbnm,./', range(44, 54))},
        ' ': 57, '\n': 28, '<': 14, '-': 12, '\t': 15, ':': 39}
SHIFT, CTRL = 42, 29
def key(code, down): call(RD, sess, RD + '.Session', 'NotifyKeyboardKeycode', GLib.Variant('(ub)', (code, down)))
def tap(code): key(code, True); time.sleep(0.002); key(code, False)
def typ(s, delay):
    for c in s:
        up = c.isupper() or c == ':'
        if up: key(SHIFT, True)
        tap(KEYS[c.lower()])
        if up: key(SHIFT, False)
        time.sleep(delay)

page = b'''<!doctype html><meta charset=utf-8><title>t</title><body>
<textarea id=a rows=4 cols=60 autofocus></textarea><div id=b contenteditable style="border:1px solid;min-height:60px"></div>
<script>let f=location.hash=='#ce'?b:a,docs=location.hash=='#docs',term=location.hash=='#xterm',m='',comp=false;f.focus();
if(term){a.onkeydown=e=>{if(e.ctrlKey||e.keyCode==229)return;let k=e.key;if(k=='Backspace')m=[...m].slice(0,-1).join('');else if(k=='Enter')m+='\\n';else if([...k].length==1)m+=k;else return;e.preventDefault()};
a.addEventListener('compositionend',e=>m+=e.data);a.oninput=e=>{if(!e.isComposing&&e.inputType=='insertText')m+=e.data}}
if(docs){let take=()=>{m+=a.value;a.value=''};a.addEventListener('compositionstart',()=>comp=true);a.addEventListener('compositionend',()=>{comp=false;take()});
a.oninput=()=>{if(!comp)take()};a.onkeydown=e=>{if(e.key=='Backspace'&&!comp&&a.value=='')m=[...m].slice(0,-1).join('')}}
setInterval(()=>{document.hasFocus()&&document.activeElement!=f&&f.focus();fetch('/v',{method:'POST',body:JSON.stringify([document.hasFocus(),docs||term?m:f==a?a.value:b.innerText])})},150)</script>'''
web = {'v': None, 'urls': []}
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        web['urls'].append(self.path); self.send_response(200); self.send_header('content-type', 'text/html; charset=utf-8'); self.end_headers(); self.wfile.write(page)
    def do_POST(self):
        web['v'] = json.loads(self.rfile.read(int(self.headers['content-length']))); self.send_response(200); self.end_headers()
    def log_message(self, *a): pass
srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H); PORT = srv.server_port
threading.Thread(target=srv.serve_forever, daemon=True).start()

OUT = W + '/out.txt'
def readfile():
    try: return open(OUT, encoding='utf-8', errors='replace').read()
    except FileNotFoundError: return ''
def readweb(): return web['v'][1] if web['v'] else ''
def chrome(*extra):
    return ['google-chrome', '--no-first-run', '--no-default-browser-check', '--disable-gpu', '--disable-search-engine-choice-screen', '--password-store=basic', f'--user-data-dir={W}/chrome-{time.time_ns()}', *extra]
def webready():
    for _ in range(100):
        if web['v']: return
        time.sleep(0.2)
    print('   (trang web không mở được)')
def fileready(): until(lambda: os.path.exists(OUT), 15) or print('   (app chưa sẵn sàng)')
X11 = {'GDK_BACKEND': 'x11'}
APPS = {
    'gtk4': ([sys.executable, HERE + '/gtkapp.py', '4', OUT], {}, readfile, fileready),
    'features': ([sys.executable, HERE + '/gtkapp.py', '4', OUT], {}, readfile, fileready),
    'shell-search': (['sleep', '60'], {}, lambda: call('org.gnome.Shell', '/org/gnome/Shell', 'org.gnome.Shell', 'Eval', GLib.Variant('(s)', ('Main.overview.searchEntry.get_text()',))).unpack()[1].strip('"'), lambda: None),
    'no-focus': (['sleep', '60'], {}, lambda: '', lambda: None),
    'password': ([sys.executable, HERE + '/gtkapp.py', '4p', OUT], {}, readfile, fileready),
    'gtk4-entry': ([sys.executable, HERE + '/gtkapp.py', '4e', OUT], {}, readfile, fileready),
    'gtk3-x11': ([sys.executable, HERE + '/gtkapp.py', '3', OUT], {**X11, 'GTK_IM_MODULE': 'ibus'}, readfile, fileready),
    'vte': ([sys.executable, HERE + '/vteapp.py', f'stty -echo; cat > {OUT}'], {}, readfile, fileready),
    'vte-raw': ([sys.executable, HERE + '/vteapp.py', f': > {OUT}; while read -e L; do echo "$L" >> {OUT}; done'], {}, readfile, fileready),
    'chrome': (chrome(f'http://127.0.0.1:{PORT}/'), {}, readweb, webready),
    'chrome-ce': (chrome(f'http://127.0.0.1:{PORT}/#ce'), {}, readweb, webready),
    'chrome-x11': (chrome('--ozone-platform=x11', f'http://127.0.0.1:{PORT}/'), {}, readweb, webready),
    'chrome-x11-ibus': (chrome('--ozone-platform=x11', f'http://127.0.0.1:{PORT}/'), {'GTK_IM_MODULE': 'ibus'}, readweb, webready),
    'docs': (chrome(f'http://127.0.0.1:{PORT}/#docs'), {}, readweb, webready),
    'xterm': (chrome(f'http://127.0.0.1:{PORT}/#xterm'), {}, readweb, webready),
    'omnibox': (chrome('about:blank'), {}, None, lambda: time.sleep(4)),
    'antigravity': (['/opt/antigravity/antigravity-ide', '--no-sandbox', '--disable-gpu', '--skip-welcome', '--skip-release-notes', '--disable-workspace-trust', f'--user-data-dir={W}/ag', f'--extensions-dir={W}/agx', OUT], {}, readfile, lambda: time.sleep(18)),
    'firefox': (['firefox', '--no-remote', '--profile', W + '/ff', f'http://127.0.0.1:{PORT}/'], {}, readweb, webready),
    'java': (['java', '-Dfile.encoding=UTF-8', HERE + '/SwingApp.java', OUT], {}, readfile, fileready),
}
CASES = [
    ('tieengs vieetj nam', 'tiếng việt nam'),
    ('dduowngf ddeens truowngf raats xa', 'đường đến trường rất xa'),
    ('Xin chaof BANJ nhes', 'Xin chào BẠN nhé'),
    ('windows text file vaf dduwowcj', 'windows text file và được'),
    ('hoaf thuys nguowif< i tooi', 'hòa thúy ngườ i tôi'),
    ('sai roofi<<<ddungs', 'sai đúng'),
]
def chord(*codes):
    for c in codes: key(c, True); time.sleep(0.02)
    for c in reversed(codes): key(c, False); time.sleep(0.02)
def move(dx, dy):
    call(RD, sess, RD + '.Session', 'NotifyPointerMotionRelative', GLib.Variant('(dd)', (dx, dy))); time.sleep(0.1)
def click():
    for d in (True, False): call(RD, sess, RD + '.Session', 'NotifyPointerButton', GLib.Variant('(ib)', (272, d))); time.sleep(0.05)
    time.sleep(0.4)
def features(read, name):
    bad = 0
    def check(what, want, act):
        nonlocal bad
        chord(CTRL, 30); time.sleep(0.05); tap(14); time.sleep(0.4)      # xoá trắng ô nhập
        act(); time.sleep(0.4); got = read()
        if got != want: bad += 1
        print(f"   {'ok ' if got == want else 'SAI'} {what}: {got!r}" + ('' if got == want else f' muốn {want!r}'))
    T = lambda k: typ(k, 0.03)
    if name == 'password': check('ô mật khẩu giữ nguyên phím', 'tieengs', lambda: T('tieengs')); return bad
    check('gõ thường', 'tiếng', lambda: T('tieengs'))
    check('Ctrl+Shift đổi E rồi về V', 'tieengs tiếng', lambda: (chord(CTRL, SHIFT), T('tieengs '), chord(CTRL, SHIFT), T('tieengs')))
    check('Shift+Ctrl (nhấn Shift trước)', 'as á', lambda: (chord(SHIFT, CTRL), T('as '), chord(SHIFT, CTRL), T('as')))
    check('Ctrl+Shift+phím khác không đổi chế độ', 'á', lambda: (chord(CTRL, SHIFT, 105), T('as')))
    check('gõ tắt', 'Việt Nam đẹp', lambda: T('vn ddepj'))
    check('mũi tên trái ngắt từ', 'aa', lambda: (T('a'), chord(105), T('a')))
    resets = lambda: open(W + '/engine.log', errors='replace').read().count('reset')
    n = resets(); T('ba'); time.sleep(0.4); move(-3000, -3000); move(2, 82); click()
    if resets() == n: print('   (bỏ qua ca bấm chuột: shell headless không giao cú bấm)')
    else: check('bấm chuột về đầu dòng', 'sba', lambda: (T('ba'), time.sleep(0.4), click(), T('s')))
    check('Ctrl+Home rồi gõ tiếp', 'as a', lambda: (T('a a'), chord(CTRL, 102), time.sleep(0.4), chord(106), T('s')))
    check('BackSpace qua dấu cách rồi sửa từ trước', 'việt', lambda: T('vieet <j'))
    check('dấu câu', 'tiếng, việt. (đúng)'.replace('(', '').replace(')', ''), lambda: T('tieengs, vieetj. ddungs'))
    check('chữ hoa giữ Shift', 'ĐƯỜNG', lambda: T('DDUOWNGF'))
    return bad
def shell_eval(js): return call('org.gnome.Shell', '/org/gnome/Shell', 'org.gnome.Shell', 'Eval', GLib.Variant('(s)', (js,))).unpack()[1].strip('"')
def toggles(name):
    # Ctrl+Shift phải đổi chế độ và đổi chữ V/E trên thanh, dù nhấn/thả theo thứ tự nào.
    def state():
        c = open(W + '/config/unikey-vn/mode').read() == 'V'
        return 'V' if c else 'E', shell_eval("Object.values(Main.panel.statusArea.keyboard._indicatorLabels).filter(l => l.visible).map(l => l.text).join()")
    if name == 'no-focus':   # GNOME không giao phím cho bộ gõ khi không có ô nhập; chỉ còn Super+Space
        seen = [state()[1]]
        for _ in range(2): chord(125, 57); time.sleep(0.6); seen.append(state()[1])
        bad = seen != ['V', 'en', 'V'] and (print('   SAI Super+Space:', seen) or 1)
        # Như khi đang ở Word trong LinOffice: chữ trên thanh vẫn phải theo file mode.
        for want in 'EV':
            with open(W + '/config/unikey-vn/mode', 'r+') as f: f.write(want)
            time.sleep(0.5); got = state()
            if got != (want, want): bad = 1; print('   SAI file mode khi không có ô nhập:', want, got)
        return bad
    bad = 0; want = 'V'
    LC, LS, RC, RS = 29, 42, 97, 54
    for what, press, release in [('Ctrl,Shift / thả Shift trước', (LC, LS), (LS, LC)), ('Ctrl,Shift / thả Ctrl trước', (LC, LS), (LC, LS)),
                                 ('Shift,Ctrl / thả Ctrl trước', (LS, LC), (LC, LS)), ('Shift,Ctrl / thả Shift trước', (LS, LC), (LS, LC)),
                                 ('Ctrl phải,Shift phải', (RC, RS), (RS, RC)), ('Ctrl trái,Shift phải', (LC, RS), (RS, LC))]:
        for c in press: key(c, True); time.sleep(0.05)
        for c in release: key(c, False); time.sleep(0.05)
        want = 'E' if want == 'V' else 'V'
        time.sleep(0.3); got = state()
        if got != (want, want): bad += 1; print(f'   SAI {what}: muốn {want}, chế độ={got[0]} chữ trên thanh={got[1]}'); want = got[0]
    def expect(what, w):
        nonlocal bad
        time.sleep(0.3); got = state()
        if got != (w, w): bad += 1; print(f'   SAI {what}: muốn {w}, chế độ={got[0]} chữ trên thanh={got[1]}')
        return got[0]
    flip = lambda m: 'E' if m == 'V' else 'V'
    now = state()[0]
    key(LC, True); tap(LS); time.sleep(0.1); tap(LS); time.sleep(0.1); tap(LS); time.sleep(0.05); key(LC, False)
    now = expect('giữ Ctrl gõ Shift 3 lần', flip(now))
    key(LC, True); tap(46); time.sleep(0.05); tap(LS); key(LC, False)
    now = expect('Ctrl+C rồi Shift khi còn giữ Ctrl', flip(now))
    key(LC, True); key(LS, True); tap(105); tap(105); key(LS, False); key(LC, False)
    expect('Ctrl+Shift+mũi tên thì không đổi', now)
    # Chương trình khác ghi đè một byte vào file: engine và thanh phải theo.
    for want in (flip(now), now):
        with open(W + '/config/unikey-vn/mode', 'r+') as f: f.write(want)
        expect('file mode đổi từ ngoài sang ' + want, want)
    return bad
def shot(path):
    try: call('org.gnome.Shell', '/org/gnome/Shell/Screenshot', 'org.gnome.Shell.Screenshot', 'Screenshot', GLib.Variant('(bbs)', (True, False, path)))
    except GLib.Error as e: print('   (không chụp được màn hình)', e.message)
def omnibox():
    # Lần 2 và 3 thanh địa chỉ tự gợi ý nốt địa chỉ đã vào, dễ sinh lỗi lặp chữ.
    bad = 0
    for i, (k, v) in enumerate([('tieengs-vieetj', 'tiếng-việt'), ('tieengs-vieetj', 'tiếng-việt'), ('tieemf', 'tiềm'), ('tieengs-vieetj', 'tiếng-việt')]):
        web['urls'].clear()
        key(CTRL, True); tap(38); key(CTRL, False); time.sleep(0.4)
        typ(f'127.0.0.1:{PORT}/{k}', 0.06); time.sleep(0.3); tap(28)
        want = urllib.parse.quote('/' + v)
        ok = until(lambda: want in web['urls'], 4)
        if not ok: bad += 1; print('   SAI lần', i + 1, 'muốn', v, 'được', [urllib.parse.unquote(u) for u in web['urls'] if 'favicon' not in u])
    return bad
if os.environ.get('KEYS'): CASES = [tuple((k + '=' + k).split('=')[:2]) for k in os.environ['KEYS'].split(',')]
def run(name):
    cmd, env, read, ready = APPS[name]
    if name == 'firefox': os.makedirs(W + '/ff', exist_ok=True); open(W + '/ff/user.js', 'w').write('user_pref("browser.aboutwelcome.enabled",false);user_pref("datareporting.policy.dataSubmissionEnabled",false);user_pref("browser.shell.checkDefaultBrowser",false);user_pref("termsofuse.bypassNotification",true);')
    if os.path.exists(OUT): os.remove(OUT)
    if name == 'antigravity':
        open(OUT, 'w').close(); os.makedirs(W + '/ag/User')
        json.dump({'files.autoSave': 'afterDelay', 'files.autoSaveDelay': 200, 'workbench.startupEditor': 'none', 'telemetry.telemetryLevel': 'off', 'update.mode': 'none', 'editor.quickSuggestions': {'other': 'off'}}, open(W + '/ag/User/settings.json', 'w'))
    web['v'] = None
    log = open(f'{W}/app-{name}.log', 'w')
    e = {**os.environ, **env}
    m = re.search(r'public X11 display (:\d+)', open(W + '/shell.log', errors='replace').read())
    if m: e['DISPLAY'] = m[1]
    for f in glob.glob(os.environ['XDG_RUNTIME_DIR'] + '/.mutter-Xwaylandauth*'): e['XAUTHORITY'] = f
    p = subprocess.Popen(cmd, env=e, stdout=log, stderr=log, start_new_session=True)
    bad = n = 0
    try:
        ready(); time.sleep(1.2); until(leave_overview, 3)
        key(SHIFT, True); key(SHIFT, False); time.sleep(0.2)   # phím đầu tiên chỉ để khởi tạo bàn phím ảo
        if name == 'shell-search': prop('Set', '(ssv)', ('org.gnome.Shell', 'OverviewActive', GLib.Variant('b', True))); time.sleep(1)
        if name == 'antigravity': key(CTRL, True); tap(2); key(CTRL, False); time.sleep(0.5)
        if name == 'omnibox': bad = omnibox()
        if name in ('features', 'password'): bad = features(read, name)
        if os.environ.get('TOGGLE'): bad = toggles(name)
        elif name == 'shell-search':
            typ('tieengs vieetj dduowngf', 0.035); time.sleep(0.5); got = read(); bad = got != 'tiếng việt đường'
            if bad: print('   SAI', repr(got))
        if name == 'java' and not os.environ.get('TOGGLE'):   # URL-decode của Burp, không được mở chế độ nhập Unicode của IBus
            chord(CTRL, SHIFT, 22); time.sleep(0.4); typ('tieengs ', 0.03); time.sleep(0.5)
            if read() != 'tiếng ': bad += 1; print('   SAI sau Ctrl+Shift+U', repr(read()))
            chord(CTRL, 30); time.sleep(0.05); tap(14); time.sleep(0.4)
        for delay in () if os.environ.get('TOGGLE') or name in ('shell-search', 'omnibox', 'features', 'password') else (0.035, 0.008):
            text = '\n'.join(k for k, _ in CASES) + '\n'
            want = '\n'.join(v for _, v in CASES)
            if name == 'gtk4-entry': text = text.replace('\n', ' '); want = want.replace('\n', ' ')
            before = read()
            typ(text, delay)
            cur = lambda: (lambda g: g[len(before.rstrip()):] if g.startswith(before.rstrip()) else g)(read()).strip()
            until(lambda: cur() == want.strip(), 4); time.sleep(0.2)
            got = cur()
            n += 1
            if got != want.strip():
                bad += 1; print(f'   SAI ({delay*1000:.0f}ms/phím):\n     muốn {want!r}\n     được {got!r}')
    finally:
        if bad: shot(f'{W}/{name}.png')
        try: os.killpg(p.pid, signal.SIGTERM)
        except ProcessLookupError: pass
        time.sleep(0.3)
        try: os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError: pass
    print(f'{"ĐẠT " if not bad else "HỎNG"} {name}', flush=True)
    return bad
names = sys.argv[1:] or list(APPS)
sys.exit(sum(run(n) for n in names) and 1)
