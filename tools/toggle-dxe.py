#!/usr/bin/env python3
"""Enable/disable Binaries/h1 Qualcomm drivers in h1Pkg APRIORI.inc + DXE.inc.
    toggle-dxe.py off <Name>...|ALL      toggle-dxe.py on <Name>...|ALL      toggle-dxe.py list"""
import os, re, sys
INC = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Platforms', 'LG', 'h1Pkg', 'Include')
LINE = re.compile(r'^(\s*)(#\s*(?:\(bring-up\)\s*)?)?INF (?:\$B|Binaries/h1/QcomPkg/Drivers)/(\w+)/\3\.inf(.*)$')

def main():
    mode, names = sys.argv[1], set(sys.argv[2:])
    for f in ('APRIORI.inc', 'DXE.inc'):
        p = os.path.join(INC, f); out = []
        for l in open(p).read().splitlines():
            m = LINE.match(l)
            if m:
                ind, com, name, tail = m.groups()
                if mode == 'list' and f == 'APRIORI.inc':
                    print(('off ' if com else 'on  ') + name)
                if mode in ('on', 'off') and ('ALL' in names or name in names):
                    reason = tail if mode == 'off' else ''
                    if mode == 'off' and not reason.strip():
                        reason = '  -- disabled for bisecting'
                    l = f'{ind}{"# (bring-up) " if mode == "off" else ""}INF Binaries/h1/QcomPkg/Drivers/{name}/{name}.inf{reason if mode == "off" else ""}'
            out.append(l)
        open(p, 'w').write('\n'.join(out) + '\n')

main()
