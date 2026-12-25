#!/usr/bin/env python3
import os, sys, zipfile
apk, code, abis = sys.argv[1], sys.argv[2], sys.argv[3:]
with zipfile.ZipFile(apk, 'a') as z:
    z.write(code + '/classes.dex', 'classes.dex', zipfile.ZIP_DEFLATED)
    for a in abis:
        z.write('%s/lib/%s/libmcoldgen.so' % (code, a), 'lib/%s/libmcoldgen.so' % a, zipfile.ZIP_DEFLATED)
    for d, sub, files in os.walk('data'):
        sub[:] = sorted(x for x in sub if x not in ('texturepacks', 'skinpacks'))
        if d == 'data/sound/extra': continue
        for f in sorted(files):
            z.write(d + '/' + f, 'assets/' + d + '/' + f, zipfile.ZIP_STORED if f.endswith('.bin') else zipfile.ZIP_DEFLATED)
with zipfile.ZipFile(os.path.join(os.path.dirname(apk), 'packs.zip'), 'w', zipfile.ZIP_DEFLATED) as z:
    for top in ('texturepacks', 'skinpacks'):
        for d, sub, files in os.walk('data/' + top):
            sub.sort()
            for f in sorted(files): z.write(d + '/' + f, (d + '/' + f)[5:])
