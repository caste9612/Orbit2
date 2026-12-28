# A Claude Code of make-believe, alive: it draws as the real one does (a box at the bottom that one types in, a
# spinner, the tools with their diffs), writes the same files about itself, and answers what is asked with a turn of
# invented work on real files of the folder. No model, no network.
import sys, os, json, time, uuid, threading, msvcrt, random, datetime, ctypes
sys.stdout.reconfigure(encoding='utf-8', newline='')
a = sys.argv[1:]
def opt(n): return a[a.index(n) + 1] if n in a else ''
cfg = os.environ['CLAUDE_CONFIG_DIR']; assert 'random' in cfg # never the folder of the real one
sid = opt('--resume') or opt('--session-id') or str(uuid.uuid4())
cwd = os.getcwd(); pid = os.getpid()
os.makedirs(cfg + '/sessions', exist_ok=True)
folder = cfg + '/projects/' + ''.join(c if c.isascii() and c.isalnum() else '-' for c in cwd); os.makedirs(folder, exist_ok=True)
talk = f'{folder}/{sid}.jsonl'
def status(s):
    p = f'{cfg}/sessions/{pid}.json'; open(p, 'w').write(json.dumps(dict(pid=pid, sessionId=sid, cwd=cwd, status=s), separators=(',', ':')))
def tell(o):
    o['timestamp'] = datetime.datetime.now(datetime.UTC).strftime('%Y-%m-%dT%H:%M:%S.%f')[:-3] + 'Z'
    open(talk, 'a', encoding='utf-8').write(json.dumps(o, ensure_ascii=False, separators=(',', ':')) + '\n')
W = lambda: os.get_terminal_size().columns
E = '\x1b['
lock = threading.Lock()
typed = ''; footer_rows = 0; spin = ''
pieces = None # a drawing is written all at once, as the true one does
def out(s):
    if pieces is not None: pieces.append(s); return
    sys.stdout.write(s); sys.stdout.flush()
def whole():
    global pieces
    s = ''.join(pieces); pieces = None; out(s)
def erase():
    global footer_rows
    if footer_rows: out(f'\r{E}{footer_rows - 1}A{E}J' if footer_rows > 1 else f'\r{E}J')
    footer_rows = 0
def footer():
    global footer_rows
    w = W(); rows = []
    if spin: rows += [spin, '']
    rows.append(E + '38;5;244m' + '\u2500' * (w - 1) + E + '0m')
    body = typed; first = True
    while True:
        rows.append(('\u276f ' if first else '  ') + body[:w - 4]); body = body[w - 4:]; first = False
        if not body: break
    cur = rows[-1]
    rows.append(E + '38;5;244m' + '\u2500' * (w - 1) + E + '0m')
    rows.append(E + '38;5;211m  \u23f5\u23f5 bypass permissions on' + E + '38;5;244m (shift+tab to cycle)' + E + '0m')
    out('\r\n'.join(rows)); footer_rows = len(rows)
def say(*lines):
    global pieces
    with lock:
        pieces = []; out(E + '?2026h'); erase()
        for l in lines: out(l + '\r\n')
        footer(); out(E + '?2026l'); whole()
def redraw():
    global pieces
    with lock: pieces = []; out(E + '?2026h'); erase(); footer(); out(E + '?2026l'); whole()
def title(s): out(f'\x1b]0;{s}\x07')
asking = None
def turn(text):
    global spin
    name = text.strip().capitalize()[:40]
    status('busy'); title('\u2802 ' + name)
    tell(dict(type='user', origin=dict(kind='human'), message=dict(role='user', content=text)))
    say('', E + '48;5;237m\u276f ' + text + ' ' + E + '0m', '')
    stop = threading.Event(); t0 = time.time()
    def spinner():
        global spin
        i = 0
        while not stop.is_set():
            spin = f'{E}38;5;174m{"·✢✳✶✻✽"[i % 6]} Rimuginando… {E}38;5;244m({int(time.time() - t0)}s · ↑ {i * 7 / 10:.1f}k tokens · esc to interrupt){E}0m'
            redraw(); i += 1; time.sleep(.12)
        spin = ''
    th = threading.Thread(target=spinner, daemon=True); th.start()
    files = [f for f in os.popen('git ls-files').read().split('\n') if f.endswith(('.cpp', '.h', '.md', '.ps1'))]
    random.seed(text)
    n = 6 if 'lungo' in text else 3
    def bullet(s): say(f'{E}38;5;114m\u25cf{E}0m {s}', '')
    bullet('Guardo prima come è fatto adesso.')
    for f in random.sample(files, 2):
        time.sleep(.5); say(f'{E}38;5;114m\u25cf{E}0m {E}1mRead{E}0m({f})', f'  \u23bf  Read {E}1m{random.randint(40, 600)}{E}0m lines', '')
    if 'agenti' in text: # three of them at the same time, each on files of its own; their conversations are beside this one
        theirs = f'{folder}/{sid}/subagents'; os.makedirs(theirs, exist_ok=True)
        picks = random.sample(files, 6)
        bullet('Mando tre agenti.')
        def agent(k):
            p = f'{theirs}/agent-{uuid.uuid4().hex[:16]}.jsonl'
            def its(o):
                o['isSidechain'] = True; o['timestamp'] = datetime.datetime.now(datetime.UTC).strftime('%Y-%m-%dT%H:%M:%S.%f')[:-3] + 'Z'
                open(p, 'a', encoding='utf-8').write(json.dumps(o, separators=(',', ':')) + '\n')
            for f in picks[k * 2:k * 2 + 2]:
                time.sleep(1 + k * .7); u = uuid.uuid4().hex; full = os.path.join(cwd, f.replace('/', '\\'))
                its(dict(type='assistant', message=dict(content=[dict(type='tool_use', id=u, name='Edit', input=dict(file_path=full))])))
                time.sleep(1); open(full, 'a', encoding='utf-8', newline='').write('// di un agente\n')
                its(dict(type='user', message=dict(content=[dict(type='tool_result', tool_use_id=u, content='fatto')])))
        ts = [threading.Thread(target=agent, args=(k,)) for k in range(3)]
        for x in ts: x.start()
        for x in ts: x.join()
    elif 'leggi' not in text:
        for f in random.sample(files, n):
            u = uuid.uuid4().hex; full = os.path.join(cwd, f.replace('/', '\\'))
            tell(dict(type='assistant', message=dict(content=[dict(type='tool_use', id=u, name='Edit', input=dict(file_path=full))])))
            time.sleep(.7)
            b = open(full, encoding='utf-8', errors='replace', newline='').read().split('\n'); k = min(len(b) - 1, 12)
            b[k:k + 1] = [b[k] + ' ', '// una riga nuova', '// e un\'altra']
            open(full, 'w', encoding='utf-8', newline='').write('\n'.join(b))
            tell(dict(type='user', message=dict(content=[dict(type='tool_result', tool_use_id=u, content='fatto')])))
            w = W() - 1
            say(f'{E}38;5;114m\u25cf{E}0m {E}1mUpdate{E}0m({f})', f'  \u23bf  Added {E}1m2{E}0m lines, removed {E}1m1{E}0m line',
                f'      {k + 1} {b[k][:w - 12]}', *[(f'{E}48;5;22m      {k + 2 + i} + {b[k + 1 + i]}').ljust(w + 8)[:w + 8] + E + '0m' for i in range(2)], '')
        u = uuid.uuid4().hex # 'compila': it lasts; 'dietro': it goes on by itself, after the turn too
        tell(dict(type='assistant', message=dict(content=[dict(type='tool_use', id=u, name='Bash', input=dict(command='./celere.ps1 build release -Test', description='Compila in release e prova'))])))
        if 'dietro' in text:
            tell(dict(type='user', message=dict(content=[dict(type='tool_result', tool_use_id=u, content='va')]), toolUseResult=dict(backgroundTaskId=u[:9])))
            def ends():
                time.sleep(12); status('idle')
                tell(dict(type='queue-operation', operation='enqueue', content=f'<task-notification>\n<task-id>{u[:9]}</task-id>\n<tool-use-id>{u}</tool-use-id>\n<status>completed</status>\n</task-notification>'))
            threading.Thread(target=ends, daemon=True).start()
        else:
            time.sleep(9 if 'compila' in text else .4)
            tell(dict(type='user', message=dict(content=[dict(type='tool_result', tool_use_id=u, content='fatto')])))
        say(f'{E}38;5;114m\u25cf{E}0m {E}1mBash{E}0m(./celere.ps1 build release -Test)', f'  \u23bf  554 tests passed', f'{E}38;5;244m     (ctrl+o to expand){E}0m', '')
    time.sleep(.6)
    q = 'chiedi' in text
    last = ('Ho sistemato tutto e le prove passano.\n\nVuoi che lo mandi anche su **GitHub**?' if q else 'Fatto: tre file cambiati, le prove passano.')
    stop.set(); th.join()
    tell(dict(type='assistant', message=dict(content=[dict(type='text', text=last)], stop_reason='end_turn')))
    say(*[('\u25cf ' if i == 0 else '  ') + l.replace('**', '') for i, l in enumerate(last.split('\n'))], '', f'{E}38;5;244m\u273b Rimuginato per {int(time.time() - t0)}s{E}0m', '')
    title('\u2733 ' + name); status('shell' if 'dietro' in text else 'idle')
title('\u2733 Claude Code')
out(f' {E}38;5;174m▐▛███▜▌{E}0m   {E}1mClaude Code{E}0m {E}38;5;244mv2.1.200{E}0m\r\n{E}38;5;174m▝▜█████▛▘{E}0m  {E}38;5;244mOpus 5.6 · Claude Max{E}0m\r\n{E}38;5;174m  ▘▘ ▝▝{E}0m    {E}38;5;244m{cwd}{E}0m\r\n\r\n')
if opt('--resume'): out(f'{E}38;5;244m  (conversazione ripresa){E}0m\r\n\r\n')
elif not os.path.exists(talk): tell(dict(type='summary'))
status('idle'); redraw(); out(E + '?2004h')
size = W(); pend = ''; pasting = False
sys.stdout.write('\x1b[?2004h'); sys.stdout.flush()
arrived = []
def reads(): # as node does: the sequences as they are
    k = ctypes.windll.kernel32; k.GetStdHandle.restype = ctypes.c_void_p; h = ctypes.c_void_p(k.GetStdHandle(-10)); k.SetConsoleMode(h, 0x200)
    b = ctypes.create_unicode_buffer(512); n = ctypes.c_ulong()
    while k.ReadConsoleW(h, b, 500, ctypes.byref(n), None):
        if n.value: arrived.append(b[:n.value])
threading.Thread(target=reads, daemon=True).start()
while True:
    if arrived:
        s = ''
        while arrived: s += arrived.pop(0)
        pend += s; s = ''
        while pend:
            if '\x1b[200~'.startswith(pend[:6]) and len(pend) < 6 or '\x1b[201~'.startswith(pend[:6]) and len(pend) < 6: break
            if pend.startswith('\x1b[200~'): pasting = True; pend = pend[6:]; continue
            if pend.startswith('\x1b[201~'): pasting = False; pend = pend[6:]; continue
            c, pend = pend[0], pend[1:]
            if pasting and c in '\r\n': typed += ' \u23ce '; continue
            if c == '\r':
                t, typed = typed, ''
                if t.strip() == 'esci': out('\r\n'); os._exit(0)
                if t.strip(): threading.Thread(target=turn, args=(t,), daemon=True).start()
            elif c == '\x08': typed = typed[:-1]
            elif c >= ' ': typed += c
        redraw()
    if W() != size: size = W(); footer_rows = min(footer_rows, 4); redraw()
    time.sleep(.01)
