#!/usr/bin/env python3
"""Compile the recompiled C in ./src into LoM_code.so / .dll in the project root."""
import argparse, glob, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
import switchrecomp as sr

ap = argparse.ArgumentParser()
ap.add_argument('--cc', default='gcc')
ap.add_argument('-j', type=int, default=os.cpu_count() or 4)
a = ap.parse_args()
win = sys.platform.startswith('win')
files = sorted(glob.glob(os.path.join(ROOT, 'src', '*.c')))
if not files:
    sys.exit('No .c files in ./src: copy the contents of LoM_build there first.')
cc = sr.find_cc(a.cc, win) or sys.exit('Compiler not found: ' + a.cc)
objs = sr.compile_all(files, cc, '2', os.path.join(ROOT, 'src'), win, a.j, print)
sr.link_module(objs, cc, os.path.join(ROOT, 'LoM_code.' + ('dll' if win else 'so')), win, print)
