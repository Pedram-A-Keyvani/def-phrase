#!/bin/sh
# The programs of run.sh, or of the FOLDER it is given, stopped at a read or write outside their memory. Without `fortify`, which
# hides what `printf` reads.
DEF_PHRASE_CFLAGS="-O1 -g -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -fsanitize=address,undefined -fno-sanitize-recover=all" \
    exec sh "$(dirname "$0")/run.sh" "$@"
