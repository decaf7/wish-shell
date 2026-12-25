#!/bin/sh
# Runs small scripts through wish and compares what comes out.
wish="$(cd "$(dirname "$0")/.." && pwd)/wish"
work="$(mktemp -d)"
trap 'rm -r "$work"' EXIT
cd "$work" || exit 1
touch a.txt b.txt
failed=0
ERR="An error has occurred"

check() { # name, script, expected output
    printf '%b' "$2" > script
    got="$("$wish" script 2>&1)"
    if [ "$got" = "$(printf '%b' "$3")" ]; then
        echo "ok    $1"
    else
        echo "FAIL  $1"
        echo "      expected: $3"
        echo "      got:      $got"
        failed=1
    fi
}

check "runs a program"            'ls a.txt\n'                                'a.txt'
check "runs a program by path"    '/bin/ls a.txt\n'                           'a.txt'
check "wildcards"                 'ls *.txt\n'                                'a.txt\nb.txt'
check "variables"                 'echo [$WISH_TEST] $NOT_SET end\n'          '[] end'
check "redirection"               'ls a.txt > out\ncat out\n'                 'a.txt'
check "redirection of a built-in" 'echo hi > out\ncat out\n'                  'hi'
check "pipes"                     'path /bin /usr/bin\necho b a | tr a-b x | cat\n' 'x x'
check "alias with options"        'alias l ls -1\nl a.txt\n'                  'a.txt'
check "alias of itself"           'alias ls ls -1\nls a.txt\n'                'a.txt'
check "cd and pwd"                'cd /\npwd\n'                               '/'
check "empty path"                'path\nls\n'                                "$ERR"
check "unknown command"           'nosuchcommand\necho on\n'                  "$ERR\non"
check "half a pipe"               'ls |\necho on\n'                           "$ERR\non"
check "exit takes no arguments"   'exit 1\necho on\n'                         "$ERR\non"

long="$(printf 'x%.0s' $(seq 1 3000))"
export LONG="$long"
check "a very long variable"      'echo $LONG\n'                              "$long"

start=$(date +%s)
check "parallel commands"         'sleep 1 & sleep 1 & sleep 1\necho done\n'  'done'
[ $(($(date +%s) - start)) -le 2 ] || { echo "FAIL  parallel commands ran one after another"; failed=1; }

[ $failed = 0 ] && echo "All tests passed."
exit $failed
