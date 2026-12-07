#!/usr/bin/env python3
"""Test the taskbar previews (tools/swtaskbar.c) with thumbtest.exe under a headless KWin.
usage: KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 QT_LOGGING_RULES='kwin_scripting.debug=true;js.debug=true' \\
       QT_FORCE_STDERR_LOGGING=1 kwin-headless.sh LOG env KWLOG=LOG.kwin timeout 200 python3 thumbharness.py SCRATCH_PREFIX
Prints PASS/FAIL lines and "N failures"."""
import os, subprocess, sys, time, dbus

HERE = os.path.dirname(os.path.abspath(__file__))
prefix = sys.argv[1]
env = dict(os.environ, WINEPREFIX=prefix)
out = prefix.rstrip('/') + '.thumbtest.log'
app = subprocess.Popen([HERE + '/../../bin/sw-wine', 'wine', 'Z:' + (HERE + '/thumbtest.exe').replace('/', '\\')],
                       stdout=open(out, 'w'), stderr=subprocess.DEVNULL, env=env)
bus = dbus.SessionBus()
fails, seq = [], [0]


def log():
    return open(out, errors='replace').read()


def check(what, ok, detail=''):
    print('PASS' if ok else 'FAIL', what, detail)
    if not ok:
        fails.append(what)


def script(js):
    seq[0] += 1
    path = f'{prefix}.{seq[0]}.js'
    open(path, 'w').write(js)
    s = dbus.Interface(bus.get_object('org.kde.KWin', '/Scripting'), 'org.kde.kwin.Scripting')
    n = s.loadScript(path)
    dbus.Interface(bus.get_object('org.kde.KWin', f'/Scripting/Script{n}'), 'org.kde.kwin.Script').run()
    os.unlink(path)


def windows():
    tag = f'L{seq[0] + 1}'
    script('for (const w of workspace.windowList()) if (w.caption.indexOf(".sldprt") >= 0) '
           f'print("{tag}|" + w.caption + "|" + w.internalId + "|" + w.minimized + "|" + (workspace.activeWindow === w) + "|" + w.skipTaskbar);')
    time.sleep(1.5)
    found = {}
    for line in open(os.environ['KWLOG'], errors='replace'):
        if tag + '|' in line:
            cap, wid, mini, act, skip = line.split(tag + '|', 1)[1].strip().split('|')
            found[cap] = dict(id=wid, min=mini == 'true', active=act == 'true', skip=skip == 'true')
    return found


def grab(method, *args):
    shot = dbus.Interface(bus.get_object('org.kde.KWin', '/org/kde/KWin/ScreenShot2'), 'org.kde.KWin.ScreenShot2')
    r, w = os.pipe()
    info = getattr(shot, method)(*args, dbus.Dictionary({}, signature='sv'), dbus.types.UnixFd(w), timeout=20)
    os.close(w)
    data = b''
    while True:
        b = os.read(r, 1 << 20)
        if not b:
            break
        data += b
    os.close(r)
    return int(info['width']), int(info['height']), int(info['stride']), data


def colours(method, *args):
    wd, ht, st, d = grab(method, *args)
    count = {}
    for y in range(0, ht, 3):
        for x in range(0, wd, 3):
            o = y * st + x * 4
            c = (d[o], d[o + 1], d[o + 2])
            count[c] = count.get(c, 0) + 1
    return count, sum(count.values())


GREEN, MAGENTA, CARD = (0, 200, 0), (220, 0, 220), (43, 45, 49)


def preview(name, wins, colour):
    if os.environ.get('THUMB_SAVE'):
        from PySide6.QtGui import QImage
        wd, ht, st, d = grab('CaptureWindow', wins[name]['id'])
        QImage(d, wd, ht, st, QImage.Format_RGBA8888_Premultiplied).save(f"{os.environ['THUMB_SAVE']}/{name}.png")
    count, total = colours('CaptureWindow', wins[name]['id'])
    return count.get(colour, 0) / total, count


def frame_active(wins):
    return any('thumbtest' in k and v['active'] for k, v in wins.items())


for _ in range(120):
    time.sleep(1)
    if 'OPENED' in log():
        break
time.sleep(6)
w = windows()
check('inactive documents are minimized entries, the active one has none',
      all(n in w and w[n]['min'] and not w[n]['skip'] for n in ('Doc1.sldprt', 'Doc2.sldprt')) and
      ('Doc3.sldprt' not in w), str({k: v['min'] for k, v in w.items()}))
check('the frame keeps the focus', frame_active(w))
script('for (const x of workspace.windowList()) if (x.demandsAttention) print("START|" + x.caption);')
time.sleep(1.2)
early = [l.split('START|', 1)[1].strip() for l in open(os.environ['KWLOG'], errors='replace') if 'START|' in l]
check('no entry wants attention after opening', not early, str(early))
if 'Doc1.sldprt' in w and 'Doc2.sldprt' in w:
    share, _ = preview('Doc1.sldprt', w, GREEN)
    check("Doc1's preview is the picture the program gave", share > 0.5, f'{share:.0%} green')
    share, count = preview('Doc2.sldprt', w, CARD)
    text = sum(n for c, n in count.items() if min(c) > 180)
    check('a document without a picture gets the name card, not black', share > 0.5 and text > 0 and count.get((0, 0, 0), 0) < 50,
          f'{share:.0%} card colour, {text} light pixels')

    # pick Doc1 as the taskbar does; Doc3 then gets its entry and draws its picture: nothing may show on screen
    before = log().count('activated Doc1')
    script('for (const x of workspace.windowList()) if (x.caption == "Doc1.sldprt") workspace.activeWindow = x;')
    seen, lost_focus = 0, 0
    for i in range(14):
        count, _ = colours('CaptureWorkspace')
        seen = max(seen, count.get(MAGENTA, 0))
        time.sleep(0.15)
    time.sleep(4)
    w = windows()
    check('picking Doc1 switches to it once', 1 <= log().count('activated Doc1') - before <= 3 and
          any(k == 'Doc1.sldprt - thumbtest' for k in w), f"{log().count('activated Doc1') - before} activations")
    check('the picture being drawn never shows on screen', seen < 20, f'{seen} sampled pixels in its colour')
    check('the frame is active again', frame_active(w))
    check('Doc3 now has a minimized entry, Doc1 none', 'Doc3.sldprt' in w and w['Doc3.sldprt']['min'] and 'Doc1.sldprt' not in w,
          str({k: v['min'] for k, v in w.items()}))
    if 'Doc3.sldprt' in w:
        share, _ = preview('Doc3.sldprt', w, MAGENTA)
        check("Doc3's preview is its picture", share > 0.5, f'{share:.0%} magenta')
    # a second round: Doc1 comes back with its picture after having been shown and hidden
    script('for (const x of workspace.windowList()) if (x.caption == "Doc3.sldprt") workspace.activeWindow = x;')
    if os.environ.get('THUMB_TRACE'):
        for i in range(5):
            now = windows()
            d = now.get('Doc1.sldprt')
            print('TRACE Doc1', d and (d['min'], sorted(preview('Doc1.sldprt', now, GREEN)[1].items(), key=lambda kv: -kv[1])[:2]))
    time.sleep(6)
    w = windows()
    if 'Doc1.sldprt' in w:
        share, count = preview('Doc1.sldprt', w, GREEN)
        top = sorted(count.items(), key=lambda kv: -kv[1])[:3]
        check('an entry that comes back has its picture again', share > 0.5 and w['Doc1.sldprt']['min'],
              f"{share:.0%} green, minimized={w['Doc1.sldprt']['min']}, mostly {top}")
    else:
        check('an entry that comes back has its picture again', False, 'no entry')
    # switch quickly, while pictures are still being drawn; then nothing may be left over or keep switching
    def attention():
        tag = f'A{seq[0] + 1}'
        script(f'for (const x of workspace.windowList()) if (x.demandsAttention) print("{tag}|" + x.caption);')
        time.sleep(1.2)
        return [l.split(tag + '|', 1)[1].strip() for l in open(os.environ['KWLOG'], errors='replace') if tag + '|' in l]
    check('no window is flagged as wanting attention', not attention(), str(attention()))
    flagged = []
    for name in ('Doc1', 'Doc2', 'Doc3', 'Doc1', 'Doc2'):
        script(f'for (const x of workspace.windowList()) if (x.caption == "{name}.sldprt") workspace.activeWindow = x;')
        flagged += attention()
    time.sleep(8)
    n1 = log().count('activated ')
    time.sleep(5)
    check('quick switching stops switching', log().count('activated ') == n1, f"{log().count('activated ') - n1} more after 5 s")
    w = windows()
    active = [k for k in w if 'thumbtest' in k]
    doc = active[0].split('.sldprt')[0] if active else '?'
    entries = sorted(k for k in w if 'thumbtest' not in k)
    expected = sorted(f'{d}.sldprt' for d in ('Doc1', 'Doc2', 'Doc3') if d != doc)
    check('after quick switching: one minimized entry per other document, none for the active one',
          entries == expected and all(w[k]['min'] for k in entries), f'active {doc}, entries {entries}')
    check('after quick switching: nothing wants attention, frame active', not attention() and frame_active(w), str(flagged[:3]))
print('thumbnail requests answered:', log().count('hr='))
print(len(fails), 'failures')
subprocess.run([HERE + '/../../bin/sw-wine', 'wineserver', '-k'], env=env)
app.wait(timeout=30)
