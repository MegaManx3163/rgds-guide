#!/bin/sh
# Pack a build into dist/rgds-guide.zip, ready to unzip into the Ports folder.
# Run ./build.sh first.
set -eu
cd "$(dirname "$0")"
"${PYTHON:-python3}" - <<'PY'
import os, zipfile
files = {'Install RGDS Guide.sh': 'install/install.sh', 'Uninstall RGDS Guide.sh': 'install/uninstall.sh',
         'Install GameFAQs Browser.sh': 'install/get-browser.sh'}
for name, source in [('autoconfig.js', 'browser/autoconfig.js'), ('rgds.cfg', 'browser/rgds.cfg'),
                     ('policies.json', 'browser/policies.json'), ('user.js', 'browser/user.js'),
                     ('browser', 'browser/browser.sh')]:
    files['rgds-guide-files/browser/' + name] = source
for name, source in [('rgds-guide', 'rgds-guide'), ('htm2txt.py', 'htm2txt.py'), ('fetch.py', 'fetch.py'),
                     ('sources.txt', 'sources.txt'), ('guide-hotkey', 'guide-hotkey.sh'), ('autostart', 'autostart.sh'),
                     ('welcome.txt', 'install/welcome.txt'), ('LICENSE', 'LICENSE')]:
    files['rgds-guide-files/' + name] = source
os.makedirs('dist', exist_ok=True)
with zipfile.ZipFile('dist/rgds-guide.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    for name, source in files.items():
        z.write(source, name)
print('dist/rgds-guide.zip')
PY
