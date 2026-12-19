#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
for script in radioctl radio.cgi;do sh -n "$script";done
bash -n build.sh
node --check radio.js
node --check candidates.js
REQUEST_METHOD=GET sh radio.cgi |grep -q '"error":"request"'
REQUEST_METHOD=POST CONTENT_TYPE=text/plain CONTENT_LENGTH=45 sh radio.cgi |grep -q '"error":"request"'
d=$(mktemp -d)
gcc -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all tests/test.c -o "$d/test"
"$d/test" | python3 -c 'import json,sys
reply=json.load(sys.stdin)
assert reply["configuredScc"]==2 and reply["activeScc"]==1
x=reply["cells"]
assert [(c["band"],c["mhz"],c["state"]) for c in x]==[(3,20,2),(1,10,2),(41,1.4,1)]
print("radio tests OK")'
node tests/ui.js
bash -n screen/compile.sh
node tests/network-card.js
