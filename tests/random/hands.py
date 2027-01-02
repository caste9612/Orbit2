# Hands that do anything: clicks, keys, words, files dropped, tabs dragged, on throw-away repositories, with a Claude Code and a
# shell that start nothing. Orbit is closed and opened again three times, with what it kept. It looks for a fall, a
# window that does not answer, and with the asan build for memory used badly.
#   python tests/random/hands.py [--config asan] [--seconds 100] [--hands 6] [--seed 1] [--files 40]
# Every hand has a seed: the same one makes the same kind of day, not the same day (the programs in the terminals have their own
# times). What it did last, what the program said and its last window stay in build/random/<seed>. It never touches "Elimina"
# (the recycle bin is the user's) nor the buttons of the window.
import sys, os, re, random, subprocess, time, shutil, argparse, glob
here = os.path.dirname(os.path.abspath(__file__)).replace('\\', '/')
root = here[:here.rindex('/tests/')]
ask = argparse.ArgumentParser(); ask.add_argument('--config', default='asan'); ask.add_argument('--seconds', type=float, default=100); ask.add_argument('--hands', type=int, default=6)
ask.add_argument('--seed', type=int, default=int(time.time()) % 100000); ask.add_argument('--files', type=int, default=40); ask.add_argument('--one', action='store_true')
ask.add_argument('--page', default='') # a key that opens a page, as Ctrl+Shift+G, and a box that is in it, as past_view: they go back there every time they leave it. (The windows of the chats: Ctrl+Shift+W, whose)
ask.add_argument('--box', default='')
ask = ask.parse_args(); seed, seconds = ask.seed, ask.seconds
exe, tools = f'{root}/build/{ask.config}/orbit2.exe', f'{root}/build/random/tools'
if not ask.one: # one process for each hand, all together
    if not os.path.exists(exe): sys.exit(f'there is no {exe}: ./celere.ps1 build {ask.config}')
    os.makedirs(tools, exist_ok=True)
    said = subprocess.run([glob.glob('C:/Windows/Microsoft.NET/Framework64/v4*/csc.exe')[0], '/nologo', '/out:' + f'{tools}/pwsh.exe'.replace('/', '\\'), f'{here}/shell.cs'.replace('/', '\\')], capture_output=True, text=True)
    if said.returncode: sys.exit(said.stdout)
    shutil.copy(exe, f'{tools}/orbit2-{ask.config}.exe') # so that one can build meanwhile
    hands = [subprocess.Popen([sys.executable, __file__, '--one', '--seed', str(seed + n), '--config', ask.config, '--seconds', str(seconds), '--files', str(ask.files), '--page', ask.page, '--box', ask.box]) for n in range(ask.hands)]
    bad = sum(1 for h in hands if h.wait())
    print(f'{bad} of {len(hands)} hands found something' if bad else f'all {len(hands)} hands found nothing'); sys.exit(1 if bad else 0)
asan = ''
if ask.config == 'asan': # its library is beside the compiler
    asan = os.path.dirname(re.search(r'CMAKE_CXX_COMPILER:\w+=(.*)', open(f'{root}/build/asan/CMakeCache.txt', encoding='utf-8').read())[1]).replace('/', '\\')
R = random.Random(seed)
base = f'{root}/build/random/{seed}'
if os.path.exists(base): shutil.rmtree(base, onerror=lambda f, path, e: (os.chmod(path, 0o666), f(path))) # (git leaves files that are only to be read)
for d in ('data', 'config', 'run'): os.makedirs(f'{base}/{d}')
def repo(name, files, git):
    p = f'{base}/{name}'; os.makedirs(p)
    for i in range(files):
        f = f'{p}/{R.choice(["src", "src/ui", "docs", "."])}/{R.choice(["uno", "due", "tre", "citt\u00e0", "a b"])}{i}{R.choice([".cpp", ".md", ".txt", ".json", ".py", ".html"])}'
        os.makedirs(os.path.dirname(f), exist_ok=True)
        page = '<!DOCTYPE html><html><head><style>p { width: %dpx }</style></head><body>' % R.choice([200, 900, 3000]) + ''.join(R.choice(['<p>Una parola</p>', '<a href="uno1.html">qui</a>', '<a href="../src/uno1.cpp">di l\u00e0</a>', '<button onclick="location.reload()">ancora</button>', '<script>document.title += 1</script>', '<input>']) for _ in range(R.randrange(0, 60))) + '</body></html>'
        text = ''.join(["# Titolo\n\n", "Una riga con [un file](../src/uno1.cpp#L3), [un altro](due2.md) e [qui](#titolo).\n", "- [x] fatto\n- da fare\n", "```cpp\nint a = 1; // no\n```\n", "| a | b |\n|--|--:|\n| 1 | 2 |\n\n",
                        "> detto\n\n", "parola " * 60 + "\n\n"][R.randrange(7)] for _ in range(R.randrange(0, 90)))
        open(f, 'w', encoding='utf-8', newline=R.choice(['\n', '\r\n'])).write(text if f.endswith('.md') else page if f.endswith('.html') else ''.join(f'{"    " * (k % 3)}int riga_{k} = {k}; // {"parola " * (k % 9)}\n' for k in range(R.randrange(0, 200))))
    if git:
        g = lambda *a: subprocess.run(['git', '-C', p, '-c', 'user.name=x', '-c', 'user.email=x@x', *a], capture_output=True)
        g('init', '-q', '-b', 'main'); g('add', '-A'); g('commit', '-qm', 'prima')
        def more(what): open(f'{p}/storia.txt', 'a').write(what + '\n'); g('add', '-A'); g('commit', '-qm', what)
        for k in range(R.randrange(1, 5)): # branches, some merged, and a server that is a folder beside it: Push and Pull go nowhere else
            g('switch', '-qc', f'ramo-{k}'); [more(f'passo {k}.{n}') for n in range(R.randrange(1, 4))]; g('switch', '-q', 'main')
            if R.random() < .6: g('merge', '-q', '--no-ff', '-m', f'unito {k}', f'ramo-{k}')
        g('init', '-q', '--bare', '-b', 'main', f'{base}/server/{len(name)}.git'); g('remote', 'add', 'origin', f'{base}/server/{len(name)}.git'); g('push', '-qu', 'origin', 'main')
        more('non ancora mandato'); open(f'{p}/nuovo.txt', 'w').write('nuovo\n')
    return p.replace('/', '\\')
repos = [repo('Alfa', ask.files, True), repo('Beta & co', 8, True), repo('Gamma', 3, False)]
env = dict(os.environ, CLAUDE_CONFIG_DIR=f'{base}/config'.replace('/', '\\'), CLAUDECODE='1')
env['PATH'] = tools.replace('/', '\\') + ';' + asan + ';' + env['PATH']
env['GIT_CEILING_DIRECTORIES'] = base # the third is in no repository, and must not find this one
orders = ''
size = W, H = R.choice([(1500, 900), (1500, 900), (1100, 700), (860, 560)]) # W and H: of the window they are in
err = open(f'{base}/run/err.txt', 'w')
mine = f'{base}/run/orbit2.exe'; shutil.copy(f'{tools}/orbit2-{ask.config}.exe', mine)
p = None; lives = 0
def begin():
    global p, orders, lines, lives
    lives += 1; lines = 0; orders = f'{base}/run/do{lives}.txt'; open(orders, 'w').close()
    p = subprocess.Popen([mine, '--background', '--scale', '1', '--hands', orders, '--size', f'{size[0]}x{size[1]}', '--claude', f'python.exe {here}/claude.py'.replace('/', '\\'),
                          '--shell', 'cmd.exe', # PowerShell would give them the history and the clipboard of the user, and an Enter runs what it finds
                          '--data', f'{base}/data'.replace('/', '\\'), '--crash-dir', f'{base}/crash'.replace('/', '\\')], env=env, stdout=err, stderr=err, cwd=base)
lines = 0
def do(gestures, patience=12):
    global lines
    with open(orders, 'a', encoding='utf-8', newline='\n') as f: f.write('\n'.join(gestures) + '\n')
    lines += len(gestures); end = time.time() + patience
    while time.time() < end:
        if p.poll() is not None: return 'ended'
        try:
            if int(open(orders + '.done').read().split(' ')[0]) >= lines: return ''
        except (OSError, ValueError, IndexError): pass
        time.sleep(.01)
    return 'stuck'
never = re.compile(r'Elimin|Cestino', re.I)
def look():
    t = f'{base}/run/tree.txt'
    r = do([f'look {t}'])
    if r: return r, []
    nodes, stack = [], []
    for l in open(t, encoding='utf-8', errors='replace'):
        m = re.match(r'( *)(\S+) \[(-?\d+),(-?\d+) (\d+)x(\d+)\](.*)', l)
        if not m: continue
        depth = len(m[1]) // 2; n = dict(kind=m[2], x=int(m[3]), y=int(m[4]), w=int(m[5]), h=int(m[6]), text=m[7], bad=bool(never.search(m[7])), up=None)
        del stack[depth:]
        n['up'] = stack[-1] if stack else None; stack.append(n); nodes.append(n)
        if n['kind'] == 'window_buttons' or (n['up'] and n['up'].get('away')): n['away'] = True # minimised, nothing is drawn and nothing is read
        if n['bad']:
            u = n['up']
            for _ in range(2): # the row or the button it is written on
                if u and u['h'] < 60: u['bad'] = True; u = u['up']
    return '', nodes
words = ['alfa ', 'riga', '#titolo', '\u00e8\u00e0', '(', '{', '"', 'uno due tre', '    ', 'lungo', 'leggi', 'chiedi', 'agenti', 'compila', 'dietro', '0', '//', '- voce']
keys = ['Enter', 'Escape', 'Tab', 'Shift+Tab', 'Up', 'Down', 'Left', 'Right', 'Home', 'End', 'PageUp', 'PageDown', 'Backspace', 'Space', 'F2', 'F3', 'F7', 'Shift+F7', 'F5', 'F11',
        'Shift+Down', 'Shift+Right', 'Shift+End', 'Shift+Home', 'Alt+Up', 'Alt+Down', 'Alt+Left', 'Alt+Right'] + \
       [f'Ctrl+{c}' for c in 'ABCDEFGHIJKLMNOPRSTUVWXYZ0123456789'] + [f'Ctrl+Shift+{c}' for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'] + \
       ['Ctrl+Tab', 'Ctrl+Shift+Tab', 'Ctrl+Enter', 'Ctrl+Home', 'Ctrl+End', 'Ctrl+Plus', 'Ctrl+Minus', 'Ctrl+Comma', 'Ctrl+Left', 'Ctrl+Right', 'Ctrl+Backspace', 'Ctrl+PageDown', 'Ctrl+PageUp', 'Ctrl+Slash', 'Alt+Z', 'Ctrl+Shift+V', 'Ctrl+Shift+Up', 'Ctrl+Shift+Down', 'Shift+Down', 'Menu']
def confirming(nodes): return any(n['bad'] for n in nodes) # its question is open, or a menu with it: only away from here
def point(nodes):
    small = [n for n in nodes if not n['bad'] and not n.get('away') and n['w'] > 3 and n['h'] > 3 and n['w'] * n['h'] < 90000 and 0 <= n['x'] < W and 0 <= n['y'] < H]
    if small and R.random() < .8:
        n = R.choice(small); return max(0, min(W - 1, n['x'] + R.randrange(n['w']))), max(0, min(H - 1, n['y'] + R.randrange(n['h'])))
    return R.randrange(W), R.randrange(H)
def talk(nodes, word): # to a chat that is in view
    there = [n for n in nodes if n['kind'] in ('terminal', 'chat_terminal') and n['w'] > 100 and n['h'] > 60]
    if not there: return []
    n = R.choice(there); return [f"click {n['x'] + n['w'] // 2},{n['y'] + n['h'] // 2}", 'key Backspace', f'type {word}', 'key Enter']
def one(nodes):
    if ask.page and not any(n['kind'] == ask.box for n in nodes) and R.random() < .3: return R.choice([f'key {ask.page}', 'key Escape', 'key Ctrl+1'])
    k = R.random(); x, y = point(nodes)
    if any((n['bad'] or n.get('away')) and n['x'] <= x < n['x'] + n['w'] and n['y'] <= y < n['y'] + n['h'] for n in nodes): return 'mouse 1,1'
    if k < .42: return f'click {x},{y}'
    if k < .47: return f'right-click {x},{y}'
    if k < .49: return f'middle-click {x},{y}'
    if k < .55: a, b = point(nodes); return 'mouse 2,2' if y < 40 and x > W - 150 else f'drag {x},{y},{a},{b}'
    if k < .575: # a file of the tree, somewhere
        rows = [n for n in nodes if n['kind'] == 'file_row' and not n['bad']]
        if rows: n = R.choice(rows); a, b = point(nodes); return f"drag {n['x'] + n['w'] // 2},{n['y'] + 12},{a},{b}"
    if k < .60: return f'mouse {x},{y}'
    if k < .64: return f'wheel {R.choice([-3, -1, 1, 3])}'
    if k < .84: return f'key {R.choice(keys)}'
    if k < .94: return f'type {R.choice(words)}'
    if k < .97: return f'wait {R.randrange(20, 400)}'
    return 'drop ' + R.choice(repos + [f'{repos[0]}\\nuovo.txt'])
begin()
do(['wait 800'] + [f'drop {r}' for r in repos] + ['wait 1500'])
start = time.time(); why = ''; gestures = inside = 0; slow = []
while time.time() - start < seconds and not why:
    if time.time() - start > seconds * lives / 4: # it is closed and opened again
        for r in range(R.randrange(4)): # some are left with a question
            why, nodes = look()
            if why or confirming(nodes): do(['key Escape']); continue
            do(talk(nodes, R.choice(['chiedi', 'chiedi', 'lungo', 'compila', 'dietro'])) + ['wait 2600', f'key Ctrl+{r + 1}', 'wait 300'])
        with open(orders, 'a', newline='\n') as f: f.write('quit\n')
        try: p.wait(15)
        except subprocess.TimeoutExpired: why = 'does not end'; break
        if p.returncode: why = 'fell while ending'; break
        begin(); do(['wait 900'])
    other = R.randrange(1, 5) if R.random() < (.6 if ask.box == 'whose' else .2) else 0 # one of the windows the chats have gone to, if there is that one
    why, nodes = do([f'window {other}']) if other else '', []
    if not why: why, nodes = look()
    if why: break
    W, H = (nodes[0]['w'], nodes[0]['h']) if nodes else (W, H)
    inside += 1 if any(n['kind'] in ('whose', 'away_row') for n in nodes) else 0
    if confirming(nodes): lot = ['key Escape'] # nothing is done on it
    else:
        lot = []
        if R.random() < .02: lot = talk(nodes, R.choice(words))
        for _ in range(R.choice([1, 1, 2, 3])): # few, and it looks again: a menu that opened is seen before the next click
            g = one(nodes); lot.append(g)
            if g.startswith(('right-click', 'key', 'click')): break
    if other: lot = lot[:1] + ['window 0'] # it may go with that: what comes next would be of the first
    t = time.time(); why = do(lot); gestures += len(lot)
    if time.time() - t > 2: slow.append((round(time.time() - t, 1), lot))
last = open(orders, encoding='utf-8').read().split('\n')[-14:]
if not why:
    do([f'look {base}/run/end.png']); open(orders, 'a', newline='\n').write('quit\n')
    try: p.wait(15)
    except subprocess.TimeoutExpired: why = 'does not end'
if p.poll() is None:
    for probe in ('wait 10', f'look {base}/run/stuck.png'):
        with open(orders, 'a', newline='\n') as f: f.write(probe + '\n')
        time.sleep(1.5); print('probe', probe, lines, open(orders + '.done').read())
    p.kill()
err.close(); said = open(f'{base}/run/err.txt', encoding='utf-8', errors='replace').read()
print(f'seed {seed} {size[0]}x{size[1]}: {gestures} gestures, {inside} in the window of a chat, {why or "fine"}, code {p.returncode}, {len(slow)} slow {slow[:3]}, {base}')
if why or p.returncode or 'ERROR' in said or 'ASSERT' in said.upper(): print('  last:', last); print('  ' + said[-1800:].replace('\n', '\n  '))
sys.exit(1 if why or p.returncode or 'ERROR' in said else 0)
