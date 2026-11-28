# 개발자 C 구현 및 검증

원본 Choco-Shell.zip의 팀원 코드, 공통 헤더, Makefile 및 기존 테스트는 수정하지 않았다.

## 변경 파일
- src/redirect.c: open, dup2, close 기반 <, >, >>, 2> 및 오류 처리
- src/pipeline.c: N-1개 파이프, 입출력 연결, 실패 시 정리
- src/history.c: HOME 고정, 시간과 원문 기록, 번호 출력, 권한 0600, 특수 파일 및 링크 방지
- include/history.h: 실제 동작에 맞게 주석 정리
- tests/test_c_unit.c, tests/test_c_extended.py: 독립 및 통합 테스트 추가

## 명세와 기존 인터페이스 충돌
원래 명세의 close_pipes count는 파이프 개수지만 기존 executor.c와 pipeline.h는 명령어 개수를 사용한다. 팀원 코드를 변경하지 않기 위해 기존 공개 함수의 계약을 유지하고 내부 close_pipe_fds에서 count-1개의 파이프를 닫는다. 호출자는 기존 방식대로 명령어 개수를 전달해야 한다. 나머지 함수 원형 및 구조체는 변경하지 않았다.
내장 명령어 FD 저장 및 복원, fork/exec/wait 및 백그라운드 제어는 원본 팀원 코드의 기능을 이용한다.

## 실행
Linux에서 make CC=gcc, ./chocoShell, make test, python3 tests/test_c_extended.py 순서로 실행한다. 추가 테스트는 Python 3 및 Linux /proc을 이용한다.
독립 테스트:
```sh
gcc -std=c11 -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -Iinclude tests/test_c_unit.c src/redirect.c src/pipeline.c src/history.c -o /tmp/test_c_unit
TMP=$(mktemp -d)
(cd "$TMP" && HOME="$TMP" /tmp/test_c_unit)
rm -rf "$TMP"
```

## 검증
GCC 빌드 성공. 파서 81, 기존 통합 6, 프로세스 10, 기존 IO 6, 추가 통합 10, 독립 테스트 1 통과. 10만 줄 파이프, yes/head, 백그라운드, 부모 FD 50회 반복, 접근 권한 거부, 파이프 생성 실패, History 재실행 및 권한 검사 포함. 동시 History 쓰기 및 fork 실패 강제 검증은 수행하지 않았다. 기존 날짜 없는 History 행의 변환은 구현하지 않았다.
