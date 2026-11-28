#!/bin/sh
# test_io.sh - 입출력 테스트 [C]   (make 후 프로젝트 최상위에서: sh tests/test_io.sh)
. tests/lib.sh

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

echo "[io]"
check "> 출력 리다이렉션 (F13)"   "echo one > $TMP/a
cat $TMP/a"                                                    "one"
check ">> 추가 쓰기 (F14)"        "echo two >> $TMP/a
cat $TMP/a"                                                    "one
two"
check "< 입력 리다이렉션 (F15)"   "wc -l < $TMP/a"             "2"
check "단일 파이프 (F16)"         "printf 'b\na\n' | sort"     "a
b"
check "다중 파이프 (F17)"         "printf 'b\na\nb\n' | sort | uniq | wc -l" "2"
check "2> 오류 리다이렉션 (F19)"  "ls /no_such_dir_xyz 2> $TMP/err
cat $TMP/err | wc -l"                                          "1"

finish "io"
