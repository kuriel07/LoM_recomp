#!/usr/bin/env python3
"""Extract -> recompile -> build. Lines starting with @ are read by the launcher."""
import argparse, glob, os, re, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WIN = sys.platform.startswith('win')
P = lambda *a: os.path.join(ROOT, *a)
EXT = '.exe' if WIN else ''
TOOL = P('tools', 'nsromexefs', 'nsromexefs' + EXT)

def say(m): print(m, flush=True)

def has_data(d):
    return all(os.path.isfile(os.path.join(d, 'exefs', n)) for n in ('main', 'main.npdm')) and os.path.isdir(os.path.join(d, 'romfs'))

def run(cmd):
    p = subprocess.Popen(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    for line in p.stdout:
        say(line.rstrip())
        m = re.search(r'compiled (\d+)/(\d+)', line)
        if m: say('@PROGRESS %f' % (int(m[1]) / int(m[2])))
    if p.wait(): sys.exit('Step failed (exit %d).' % p.returncode)

def check(cc, need_tool):
    bad = []
    if sys.version_info < (3, 8): bad.append('Python 3.8 or newer')
    if not shutil.which(cc): bad.append(cc + ' (Linux: build-essential, Windows: MSYS2 mingw gcc on PATH)')
    elif not WIN:
        src = ''.join('#include <%s>\n' % h for h in ('GL/gl.h', 'GL/glx.h', 'X11/Xlib.h'))
        if subprocess.run([cc, '-E', '-xc', '-'], input=src, text=True, capture_output=True).returncode:
            bad.append('OpenGL/X11 headers (libgl-dev libx11-dev)')
    if need_tool and not os.path.isfile(TOOL): bad.append(os.path.relpath(TOOL, ROOT))
    if shutil.disk_usage(ROOT).free < 5 << 30: say('Warning: less than 5 GB of free disk space.')
    if bad: sys.exit('Missing requirements:\n  ' + '\n  '.join(bad))
    say('All requirements found.')

def extract(nsp, keys):
    tmp = P('data_tmp')
    shutil.rmtree(tmp, ignore_errors=True)
    if not WIN: os.chmod(TOOL, 0o755)
    run([TOOL, 'dump', nsp, '-o', tmp, '-k', keys])
    found = next((d for d, _, _ in os.walk(tmp) if has_data(d)), None)
    if not found: sys.exit('Extraction produced no exefs/ + romfs/.')
    os.makedirs(P('data'), exist_ok=True)
    for n in ('exefs', 'romfs'):   # anything else in data/ is kept
        shutil.rmtree(P('data', n), ignore_errors=True)
        os.rename(os.path.join(found, n), P('data', n))
    shutil.rmtree(tmp, ignore_errors=True)

def recompile(cc):
    tmp = P('src_tmp')   # same depth as src/, so relative includes stay valid
    shutil.rmtree(tmp, ignore_errors=True)
    run([sys.executable, '-u', P('switchrecomp.py'), P('data'), '-o', 'LoM', '--outdir', ROOT, '--src', tmp, '--cc', cc])
    os.makedirs(P('src'), exist_ok=True)
    for f in glob.glob(P('src', '*.[co]')): os.remove(f)   # only after a successful translation
    for f in os.listdir(tmp): shutil.move(os.path.join(tmp, f), P('src', f))
    os.rmdir(tmp)

def build(cc):
    run([sys.executable, '-u', P('tools', 'build_code.py'), '--cc', cc])
    run([sys.executable, '-u', P('switchrecomp.py'), '--build-runtime', '--cc', cc])
    rt = 'runtime_win64_win32.exe' if WIN else 'runtime_linux_x11'
    shutil.copy(P('bin', rt), P('LoM' + EXT))

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cc', default='gcc')
    ap.add_argument('--nsp'); ap.add_argument('--keys')
    ap.add_argument('--recompile', action='store_true')
    ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    check(a.cc, bool(a.nsp))
    if a.check: return
    steps = []
    if a.nsp: steps.append(('Extracting NSP', lambda: extract(a.nsp, a.keys)))
    if a.recompile or not glob.glob(P('src', '*.c')): steps.append(('Recompiling ARM64 to C', lambda: recompile(a.cc)))
    steps.append(('Compiling', lambda: build(a.cc)))
    if not a.nsp and not has_data(P('data')): sys.exit('./data is missing: choose an NSP and prod.keys first.')
    for i, (name, f) in enumerate(steps):
        say('@STEP %d %d %s' % (i, len(steps), name))
        f()
    say('Build complete.')

if __name__ == '__main__':
    main()
