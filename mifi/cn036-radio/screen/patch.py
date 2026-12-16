"""Build an overlay for exactly the tested 0.3.6 devui executable."""
import hashlib
import struct
import sys
import zlib
from pathlib import Path

HASH = '2b1e995f953e5fc73eb9cb3a81f4ebfb8a1769d63c970be0100d2108e9da9dda'
OFFSET = 982620
LOADER = '''
Loader {
 anchors.fill: parent
 property int tech: AppsProvider.appsList[main.qtEnums.QT_DEVUI_APP_STATUS].Technology
 property string rat: tech==main.qtEnums.QT_DEVUI_WAN_TECH_LTE_CA?"LTE CA":tech==main.qtEnums.QT_DEVUI_WAN_TECH_LTE?"LTE":""
 source: infoText.trim()=="" && !infoIcon ? "file:///opt/nvtl/bin/NetworkCard.qml":""
}
'''

def patch(b):
    if hashlib.sha256(b).hexdigest() != HASH:
        raise ValueError('unexpected devuiappd build')
    offset = OFFSET
    size, length = struct.unpack_from('>II', b, offset)
    text = zlib.decompress(b[offset+8:offset+4+size])
    assert len(text) == length and b'InfoPanelNetwork.qml' in text
    body = '\n'.join(l.strip() for l in text.decode().splitlines()
                     if l.strip() and not l.strip().startswith(('//','console.log')))
    assert body.count('MouseArea {')==1
    body = body.replace('MouseArea {', LOADER+'MouseArea {').encode()
    data = zlib.compress(body,9)
    print('QML bytes',len(data),'slot',size-4)
    if len(data)+4>size:
        raise ValueError('QML resource too large')
    resource=struct.pack('>II',len(data)+4,len(body))+data
    result=b[:offset]+resource.ljust(size+4,b'\0')+b[offset+4+size:]
    assert len(result)==len(b) and zlib.decompress(result[offset+8:])==body
    return result

def service(s):
    marker='    #Try polite shutdown'
    start='    echo "starting $APP"'
    assert s.count(marker)==s.count(start)==1
    return s.replace(marker,'    killall home-lte 2>/dev/null || true\n'+marker).replace(
        start, start+'\n            "$NVTL_BIN/home-lte" --watch </dev/null >/dev/null 2>&1 &')

if __name__=='__main__':
    original, out = map(Path,sys.argv[1:])
    (out/'devuiappd').write_bytes(patch((original/'devuiappd').read_bytes()))
    (out/'nvtl_devui.sh').write_text(service((original/'nvtl_devui.sh').read_text()))
    (out/'NetworkCard.qml').write_bytes(Path(__file__).with_name('NetworkCard.qml').read_bytes())
