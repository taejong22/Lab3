#!/bin/sh
printf 'Content-Type: text/plain; charset=utf-8\r\n\r\n'
printf 'CGI method: %s\n' "$REQUEST_METHOD"
printf 'Query string: %s\n' "$QUERY_STRING"
if [ "$REQUEST_METHOD" = POST ]; then
    printf 'Content-Type: %s\n' "$CONTENT_TYPE"
    printf 'POST body (%s bytes): ' "$CONTENT_LENGTH"
    cat
    printf '\n'
fi
