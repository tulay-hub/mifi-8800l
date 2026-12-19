"""Exercise only first boot Wi-Fi password generation against a disposable XML copy."""
import re, subprocess, sys, tempfile
from pathlib import Path
root=Path(sys.argv[1]).resolve()
pw=b'12345678'
for path in ('etc/radio.key','opt/nvtl/etc/webui/imei_tool.pass'):
    assert (root/path).read_bytes()==pw
script=(root/'opt/nvtl/bin/int.sh').read_text()
body=script.split('wifi_new_pass() {',1)[1].split('\n}',1)[0]
commands=[x.strip() for x in body.splitlines() if x.strip().startswith('sed ')]
assert len(commands)==2 and body.count('sed ')==2
xml=(root/'sysconf/settings_def.xml').read_bytes()
def admin(b):
    for k in [b'WebuiPassword',b'WebuiDefaultPassword']:
        assert re.findall(b'<'+k+b'>([^<]+)</'+k+b'>',b)==[pw]
admin(xml)
with tempfile.TemporaryDirectory() as d:
    f=Path(d)/'settings.xml'
    f.write_bytes(xml)
    for cmd,value,var in zip(commands,['ab12cdef','f0e1d2c3'],['$password','$passwordguest']):
        assert cmd.endswith(' /sysconf/settings_def.xml') and var in cmd
        expr=cmd.split('"')[1].replace(var,value)
        subprocess.run([sys.argv[2],'-L',str(root),str(root/'bin/busybox'),'sed','-i',expr,str(f)],check=True)
    result=f.read_bytes()
    admin(result)
    assert re.findall(b'<Passphrase>([^<]*)</Passphrase>',result)==[b'ab12cdef']*2+[b'f0e1d2c3']*2
    assert result==xml.replace(b'<Passphrase>12345678',b'<Passphrase>ab12cdef').replace(b'<Passphrase>00000000',b'<Passphrase>f0e1d2c3')
print('PASS: three credentials, default/reset login, simulated ARM Wi-Fi substitutions')
