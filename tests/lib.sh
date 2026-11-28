#!/bin/sh
# 테스트 공통 함수. 각 테스트 스크립트가 ". tests/lib.sh"로 불러온다.
#   check "설명" "쉘에 넣을 입력" "기대 출력"
SHELL_BIN=${SHELL_BIN:-./chocoShell}
PASS=0
FAIL=0

check() {
    desc=$1
    input=$2
    expected=$3
    actual=$(printf '%s\n' "$input" | "$SHELL_BIN" 2>&1)
    if [ "$actual" = "$expected" ]; then
        PASS=$((PASS + 1))
        echo "  ok    $desc"
    else
        FAIL=$((FAIL + 1))
        echo "  FAIL  $desc"
        echo "        expected: $(printf '%s' "$expected" | tr '\n' '|')"
        echo "        actual:   $(printf '%s' "$actual" | tr '\n' '|')"
    fi
}

finish() {
    echo "$1: $PASS passed, $FAIL failed"
    [ "$FAIL" -eq 0 ]
}
