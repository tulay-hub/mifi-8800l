import QtQuick 1.1

Rectangle {
    id: card
    width: 320
    height: 48
    color: "#ffffff"
    property string carrier: "移动网络"
    property string band: "--"
    property string power: "--"
    property string snr: "--"
    property bool busy: false
    property bool logged: false
    property string technology: parent ? parent.rat : ""
    function operatorName(country, code) {
        if (country == 460) {
            if ([0,2,4,7,8].indexOf(code) >= 0) return "中国移动"
            if ([1,6,9].indexOf(code) >= 0) return "中国联通"
            if ([3,5,11].indexOf(code) >= 0) return "中国电信"
        }
        if (country > 0 && country < 1000 && code < 1000)
            return country + "-" + (code < 10 ? "0" : "") + code
        return "移动网络"
    }
    function render(line) {
        var f = line.trim().split(/\s+/)
        var age = Date.now()/1000 - Number(f[0])
        var ok = f.length == 6 && age >= -2 && age < 18
        carrier = ok ? operatorName(+f[1],+f[2]) : "移动网络"
        band = ok && +f[3] > 0 ? "B"+f[3] : "--"
        power = ok && +f[4] >= -160 && +f[4] < 0 ? f[4] : "--"
        snr = ok && +f[5] >= -300 && +f[5] <= 500 ? String(Math.round(+f[5]/10)) : "--"
        if (ok && !logged) {
            logged = true
            console.log("NetworkCard ready " + band + " " + power + " " + snr)
        }
    }
    function refresh() {
        if (busy) return
        busy = true
        var req = new XMLHttpRequest()
        req.onreadystatechange = function() {
            if (req.readyState == 4) {
                card.busy = false
                card.render(req.responseText || "")
            }
        }
        req.open("GET", "file:///dev/shm/home-lte.txt")
        req.send()
    }
    Timer { interval: 3000; running: card.visible; repeat: true; triggeredOnStart: true; onTriggered: card.refresh() }
    Text {
        x: 8; y: 0; width: 304; height: 24
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        color: "#005c87"; font.pixelSize: 18
        text: card.carrier + "    " + card.band + "    " + card.technology
    }
    Text {
        y: 23; width: 320; height: 23
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        color: "#182839"; font.pixelSize: 16
        text: "RSRP " + card.power + " dBm     SNR " + card.snr + " dB"
    }
}
