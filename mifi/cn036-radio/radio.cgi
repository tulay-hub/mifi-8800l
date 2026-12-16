#!/bin/sh
printf 'Content-Type: application/json\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n\r\n'
if [ "$REQUEST_METHOD" = POST ] && [ "$HTTP_X_RADIO" = 1 ] && [ "$CONTENT_TYPE" = text/plain ]; then
 case "$CONTENT_LENGTH" in ''|*[!0-9]*) ;; *)
 if [ "$CONTENT_LENGTH" -le 240 ]; then
   exec /usr/bin/sudo -n /opt/nvtl/bin/radioctl
 fi;; esac
fi
echo '{"error":"request"}'
