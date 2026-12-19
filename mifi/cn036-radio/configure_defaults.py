"""Set the three independent portal credentials in a unpacked CN 0.3.6 root."""
from pathlib import Path
import sys, re
root=Path(sys.argv[1])
password=b'12345678'
settings=root/'sysconf/settings_def.xml'
xml=settings.read_bytes()
for field in (b'WebuiPassword', b'WebuiDefaultPassword'):
    tag=b'<'+field+b'>'
    xml,n=re.subn(tag+b'[^<]*</'+field+b'>',tag+password+b'</'+field+b'>',xml)
    if n!=1:
        raise ValueError(field)
settings.write_bytes(xml)
for filename in ('etc/radio.key','opt/nvtl/etc/webui/imei_tool.pass'):
    path=root/filename
    if not path.is_file() or path.is_symlink():
        raise ValueError(filename)
    path.write_bytes(password)
# Limit the upstream first-boot substitutions to the Wi-Fi XML elements.
path=root/'opt/nvtl/bin/int.sh'
script=path.read_bytes()
for old,var in ((b'12345678',b'$password'), (b'00000000',b'$passwordguest')):
    match=b's/'+old+b'/'+var+b'/gi'
    if script.count(match)!=1:
        raise ValueError('unexpected first boot script')
    script=script.replace(match,b's|<Passphrase>'+old+b'</Passphrase>|<Passphrase>'+var+b'</Passphrase>|g')
path.write_bytes(script)
