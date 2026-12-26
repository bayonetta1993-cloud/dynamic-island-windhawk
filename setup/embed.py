"""Synchronize the draft installer. Release.ps1 pins both digests after signing."""
from pathlib import Path
here = Path(__file__).resolve().parent
script = (here/'Setup.ps1').read_text(encoding='utf-8-sig')
assert '"' not in script and len(script)<24000
source = here.parent/'dynamic-island-overlay.wh.cpp'
s = source.read_text(encoding='utf-8')
a,b = '// BEGIN embedded setup','// END embedded setup'
content = f'''
constexpr wchar_t kWizard[] = LR"wizard($pin = 'CERT_SHA256'
$bundleHash = 'ZIP_SHA256'
{script})wizard";
'''
source.write_text(s.split(a)[0]+a+content+b+s.split(b)[1],encoding='utf-8')
