#!/bin/sh
# test_all.sh - 통합 테스트 [공통] (F22)   make test 로 실행
. tests/lib.sh

echo "[builtin]"
check "pwd (F04)"                 "cd /tmp
pwd"                                                           "/tmp"
check "export / env (F05)"        "export TEST=hello
env | grep ^TEST="                                             "TEST=hello"
check "unset (F05)"               "export TEST=hello
unset TEST
env | grep -c ^TEST="                                          "0"
check "exit 상태 (F04)"           "exit 3
echo not_here"                                                 ""

echo "[integration]"
check "파이프 + 리다이렉션"       "printf 'c\nb\na\n' | sort > /tmp/minishell_t.txt
cat /tmp/minishell_t.txt"                                      "a
b
c"
check "문법 오류 후 계속 (F21)"   "ls |
echo ok"                                                       "chocoShell: syntax error near unexpected token 'newline'
ok"
rm -f /tmp/minishell_t.txt

finish "all"
st=$?
sh tests/test_process.sh || st=1
sh tests/test_io.sh || st=1
exit $st
