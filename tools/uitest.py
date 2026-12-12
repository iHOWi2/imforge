#!/usr/bin/env python3
"""Drives the desktop build of the editor like a user: taps what it finds on screen by OCR and checks the editor state.
Needs: tools/desktop/build.sh done, an X display, ImageMagick, tesseract with rus+eng.
    python3 tools/uitest.py [--size 400x760] [--keep]"""
import json, os, shutil, subprocess, sys, tempfile, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

class Editor:
    def __init__(self, size='400x760', locale='ru', data=None, density='1'):
        self.tmp = tempfile.mkdtemp(prefix='imforge-ui-')
        self.data = data or os.path.join(self.tmp, 'data'); self.save = os.path.join(self.tmp, 'saved'); os.makedirs(self.save, exist_ok=True)
        self.w, self.h = map(int, size.split('x')); self.n = 0; self.fails = 0
        self.p = subprocess.Popen([os.path.join(ROOT, 'build/desktop/imforge_desktop'), '--size', size, '--density', density, '--data', self.data, '--locale', locale, '--save-dir', self.save, '--script', '-'],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=open(os.path.join(self.tmp, 'log.txt'), 'w'), text=True, cwd=ROOT)
        self._ready()
    def _ready(self):
        line = self.p.stdout.readline()
        if not line.startswith('ready'): raise RuntimeError('editor exited: ' + open(os.path.join(self.tmp, 'log.txt')).read()[-800:])
    def do(self, cmd):
        self.p.stdin.write(cmd + '\n'); self.p.stdin.flush(); self._ready()
    def state(self):
        f = os.path.join(self.tmp, 'state.json'); self.do('state ' + f); return json.load(open(f))
    def shot(self, name=None):
        self.n += 1; base = os.path.join(self.tmp, name or 'shot%03d' % self.n); self.do('wait 6'); self.do('shot ' + base + '.ppm')
        subprocess.check_call(['convert', base + '.ppm', base + '.png']); os.remove(base + '.ppm'); return base + '.png'
    def words(self, region=None):
        """OCR: list of (text, cx, cy) in window pixels."""
        png = self.shot(); x0 = y0 = 0; args = ['convert', png]
        if region: x0, y0, x1, y1 = [int(v) for v in region]; args += ['-crop', '%dx%d+%d+%d' % (x1 - x0, y1 - y0, x0, y0), '+repage']
        big = png[:-4] + '_ocr.png'; subprocess.check_call(args + ['-resize', '300%', '-negate', big])
        tsv = subprocess.run(['tesseract', big, '-', '-l', 'rus+eng', '--psm', '11', 'tsv'], capture_output=True, text=True).stdout
        out = []
        for row in tsv.splitlines()[1:]:
            c = row.split('\t')
            if len(c) >= 12 and c[11].strip() and float(c[10]) > 20: out.append((c[11].strip(), x0 + (int(c[6]) + int(c[8]) / 2) / 3, y0 + (int(c[7]) + int(c[9]) / 2) / 3))
        return out
    def find(self, text, region=None, nth=0):
        hits = [w for w in self.words(region) if text.lower() in w[0].lower()]
        return hits[nth] if len(hits) > nth else None
    def tap(self, x, y): self.do('tap %.1f %.1f' % (x, y)); self.do('wait 8')
    def tap_text(self, text, region=None, dx=0, dy=0, nth=0):
        hit = self.find(text, region, nth)
        if not hit: self.fail('text not on screen: ' + text); return False
        self.tap(hit[1] + dx, hit[2] + dy); return True
    def tap_text_scrolling(self, text, region, tries=6):
        """Like tap_text, but swipes the region up until the text shows."""
        for i in range(tries):
            hits = [w for w in self.words(region) if w[0].lower() == text.lower()]; hit = hits[0] if hits else None      # the whole word: "Кнопка", not "Радиокнопка"
            if hit and hit[2] < region[3] - 12: self.tap(hit[1], hit[2]); return True
            x = (region[0] + region[2]) / 2; self.do('drag %.1f %.1f %.1f %.1f 10' % (x, region[3] - 40, x + 3, region[3] - 180)); self.settle()
        self.fail('text not on screen: ' + text); return False
    def settle(self, seconds=1.6):
        """Lets inertia and animations finish: the editor only draws frames when told to, so give it real time."""
        import time
        t0 = time.time()
        while time.time() - t0 < seconds: self.do('wait 4'); time.sleep(0.03)
    def check(self, cond, what):
        if cond: print('  ok   ' + what)
        else: self.fail(what)
    def fail(self, what):
        self.fails += 1; print('  FAIL ' + what + '   (screenshots in ' + self.tmp + ')')
    def project(self):
        """The saved project file of the current project."""
        import time
        self.do('wait 10'); st = self.state(); t0 = time.time()
        while st.get('unsaved') and time.time() - t0 < 8: self.do('wait 20'); st = self.state()      # autosave runs one second after the last change
        name = st['project']
        return json.load(open(os.path.join(self.data, 'projects', name + '.json'), encoding='utf-8'))
    def close(self):
        try: self.p.stdin.write('quit\n'); self.p.stdin.flush(); self.p.wait(timeout=20)
        except Exception: self.p.kill()

def find_node(nodes, pred):
    for n in nodes:
        if pred(n): return n
        r = find_node(n.get('ch', []), pred)
        if r: return r
    return None
def count_nodes(nodes): return sum(1 + count_nodes(n.get('ch', [])) for n in nodes)

def run(size):
    e = Editor(size); print('== %s, data in %s' % (size, e.tmp))
    try:
        st = e.state(); panel = st['panel']; view = st['view']
        e.check(st['windows'] == 1 and st['project'] != '', 'starts with the sidebar template: ' + st['project'])
        e.check(view[2] - view[0] > 100 and view[3] - view[1] > 100, 'the preview has room: %dx%d' % (view[2] - view[0], view[3] - view[1]))
        # --- select in the preview, edit in the inspector
        e.do('tapnode a1'); st = e.state(); e.check(st['sel'] == 'a1', 'tap in the preview selects the toggle')
        e.do('cmd tab 2'); words = ' '.join(w[0] for w in e.words(panel))
        e.check('Переключатель' in words and 'Надпись' in words, 'inspector shows the toggle properties')
        before = e.project(); n0 = find_node(before['nodes'], lambda n: n['id'] == 'a1')
        hit = e.find('слева', panel)
        if hit: e.tap(panel[2] - 34, hit[2])       # the switch at the right end of the "label on the left" row
        after = e.project(); n1 = find_node(after['nodes'], lambda n: n['id'] == 'a1')
        e.check(bool(hit) and n1['p'].get('labelLeft') is True and not n0['p'].get('labelLeft'), 'tapping a switch changes the property and autosaves')
        st = e.state(); e.check(st['undo'] >= 1, 'the change is on the undo stack')
        # --- number field: the + button
        e.do('tapnode a2'); e.do('wait 5')
        hit = e.find('Макс', panel)
        if hit:
            e.tap(panel[2] - 30, hit[2]); p2 = e.project(); n2 = find_node(p2['nodes'], lambda n: n['id'] == 'a2')
            e.check(abs(n2['p']['max'] - 180.1) < 0.01, 'the + button of a number field steps the value (max = %s)' % n2['p']['max'])
            # scrub: drag sideways on the value
            e.do('drag %.1f %.1f %.1f %.1f 10' % (panel[2] - 110, hit[2], panel[2] - 150, hit[2])); p3 = e.project(); n3 = find_node(p3['nodes'], lambda n: n['id'] == 'a2')
            e.check(n3['p']['max'] < 180.0, 'dragging sideways scrubs the value (max = %s)' % n3['p']['max'])
        else: e.fail('"Макс." row not found')
        # --- vertical drag scrolls the panel instead of editing
        y0 = (panel[1] + panel[3]) / 2 + 60; snap = json.dumps(e.project(), sort_keys=True)
        w1 = ' '.join(w[0] for w in e.words(panel))
        e.do('drag %.1f %.1f %.1f %.1f 12' % (panel[2] - 110, y0, panel[2] - 104, y0 - 160)); e.do('wait 40')
        w2 = ' '.join(w[0] for w in e.words(panel))
        e.check(w1 != w2 and json.dumps(e.project(), sort_keys=True) == snap, 'a vertical drag over the controls scrolls and changes nothing')
        # --- add a widget from the palette
        total = count_nodes(e.project()['nodes'])
        e.do('cmd tab 1'); e.do('wait 5')
        ok = e.tap_text_scrolling('Кнопка', panel)
        pj = e.project(); st = e.state()
        e.check(ok and count_nodes(pj['nodes']) == total + 1 and find_node(pj['nodes'], lambda n: n['id'] == st['sel'])['type'] == 'Button', 'the palette adds a button after the selection and selects it')
        # --- undo
        ub = e.find('', None)  # warm up
        e.tap(st['top'][2] - 4 - 40 * 4 + 20 - 6, 24); pj = e.project()
        e.check(count_nodes(pj['nodes']) == total, 'undo removes it again')
        # --- move a window by dragging it in the preview
        e.do('tapnode w1 0.5 0.02'); st = e.state(); r = st['rects']['w1']; x0 = find_node(e.project()['nodes'], lambda n: n['id'] == 'w1')['p']['x']
        cx, cy = (r[0] + r[2]) / 2, r[1] + 4
        e.do('drag %.1f %.1f %.1f %.1f 10' % (cx, cy, cx + 40, cy + 10)); x1 = find_node(e.project()['nodes'], lambda n: n['id'] == 'w1')['p']['x']
        e.check(st['sel'] == 'w1' and x1 > x0 + 20, 'dragging a window in the preview moves it (x %s -> %s)' % (x0, x1))
        # --- play mode: the menu itself reacts
        st = e.state(); r = st['rects']['pg2']; e.check('a1' in st['rects'], 'page 1 of the menu is showing')
        e.do('cmd play 1'); e.do('wait 10'); e.tap((r[0] + r[2]) / 2, (r[1] + r[3]) / 2); e.do('wait 30')
        e.check(e.state()['play'] is True and e.state()['sel'] == st['sel'], 'play mode: taps go to the menu, not to the editor')
        e.do('key back'); e.do('wait 10'); st = e.state()
        e.check(st['play'] is False and 'a1' not in st['rects'] and 'v0' in st['rects'], 'the menu itself reacted (its sidebar switched to page 2); Back leaves play mode')
        # --- pinch zoom and fit
        z0 = e.state()['zoom']; vx, vy = (view[0] + view[2]) / 2, (view[1] + view[3]) / 2
        e.do('pinch %.1f %.1f 30 90' % (vx, view[3] - 30)); z1 = e.state()['zoom']
        e.check(z1 > z0 * 1.5, 'pinch zooms the preview (%.2f -> %.2f)' % (z0, z1))
        # --- themes
        e.do('cmd tab 3'); e.do('cmd themetab 0'); e.do('wait 5')
        colors0 = dict(e.project()['theme'].get('colors', {})); ws = e.words(panel)
        hit = next((w for name in ('Crimson', 'Emerald', 'Violet', 'Amber', 'Neon', 'Cyan') for w in ws if name.lower() in w[0].lower()), None)   # tile labels are coloured: OCR reads some of them
        if hit: e.tap(hit[1], hit[2])
        else: print('     words: ' + ' | '.join(w[0] for w in ws))
        pj = e.project()
        e.check(bool(hit) and pj['theme'].get('colors', {}) != colors0 and len(pj['theme']['colors']) > 10, 'a theme preset is applied (%s)' % (hit[0] if hit else 'no preset found'))
        # --- export through the sheet
        e.tap(st['top'][2] - 24, 24); e.do('wait 10')
        st = e.state(); e.check(st['popups'] >= 1, 'the export button opens the export sheet')
        hit = e.find('Поделиться'); ok = bool(hit)          # the primary button is white on blue, which OCR does not read: it sits right above "Share"
        if hit: e.tap(e.w / 2, hit[2] - 46)
        e.do('wait 20')
        zips = [f for f in os.listdir(e.save) if f.endswith('.zip')]
        e.check(ok and len(zips) == 1, 'Save ZIP hands an archive to the host')
        if zips:
            z = zipfile.ZipFile(os.path.join(e.save, zips[0])); names = z.namelist()
            e.check(any(n.endswith('src/menu.cpp') for n in names) and any(n.endswith('project.imforge.json') for n in names) and any(n.endswith('src/imx.h') for n in names), 'the archive has menu.cpp, imx.h and the project (%d files)' % len(names))
            # --- import it back as a new project
            e.do('key back'); e.do('wait 5'); e.do('cmd import ' + os.path.join(e.save, zips[0])); st2 = e.state()
            e.check(st2['project'] != st['project'] and st2['windows'] == 1, 'importing the zip creates a second project: ' + st2['project'])
        # --- every panel and sheet draws without errors, in both orientations
        for tab in range(7): e.do('cmd tab %d' % tab); e.do('wait 4')
        for t in range(4): e.do('cmd tab 3'); e.do('cmd themetab %d' % t); e.do('wait 4'); e.do('cmd tab 5'); e.do('cmd codetab %d' % t); e.do('wait 4'); e.do('cmd tab 6'); e.do('cmd projecttab %d' % t); e.do('wait 4')
        for sheet in ['menu', 'new', 'projects', 'export', 'about', 'none']: e.do('cmd sheet ' + sheet); e.do('wait 6')
        for t in range(6): e.do('cmd new %d' % t); e.do('wait 12'); e.do('cmd play 1'); e.do('wait 12'); e.do('cmd play 0')
        land = e.w > e.h
        def layout_ok(st, landscape): return st['landscape'] is landscape and ((st['panel'][0] > 100 and st['panel'][1] < 80) if landscape else (st['panel'][0] == 0 and st['panel'][1] > 100))
        e.check(layout_ok(e.state(), land), 'layout matches the orientation (%s: panel %s)' % ('landscape' if land else 'portrait', 'on the right' if land else 'at the bottom'))
        e.do('resize %d %d' % (e.h, e.w)); e.check(layout_ok(e.state(), not land), 'rotating the screen switches the layout')
        for tab in range(7): e.do('cmd tab %d' % tab); e.do('wait 4')
        e.do('resize %d %d' % (e.w, e.h)); e.check(layout_ok(e.state(), land), 'and back')
        log = open(os.path.join(e.tmp, 'log.txt')).read()
        e.check('imgui:' not in log and 'FAIL' not in log, 'no ImGui assertion was hit')
    finally:
        e.close()
    code = e.p.returncode
    if code not in (0, None): e.fail('the editor exited with code %s' % code)
    if e.fails == 0 and '--keep' not in sys.argv: shutil.rmtree(e.tmp, ignore_errors=True)
    return e.fails

if __name__ == '__main__':
    size = sys.argv[sys.argv.index('--size') + 1] if '--size' in sys.argv else '400x760'
    fails = run(size)
    print('UI test: ' + ('passed' if fails == 0 else '%d check(s) FAILED' % fails)); sys.exit(1 if fails else 0)
