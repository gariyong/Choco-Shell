/* lineedit.h - 터미널 줄 편집기와 Tab 자동 완성 [A] */
#ifndef LINEEDIT_H
#define LINEEDIT_H

#include <stddef.h>

/*
 * 표준 입력이 터미널일 때 한 줄을 읽는다. (termios 비정규 모드)
 * prompt는 화면을 다시 그릴 때 쓰는 프롬프트 문자열 (이미 화면에 출력된 상태로 호출)
 *
 *   ← →, Home/End, Ctrl+A/E : 커서 이동       Backspace, Delete : 지우기
 *   ↑ ↓      : 이번 실행에서 입력한 명령       Ctrl+U : 줄 지우기   Ctrl+L : 화면 지우기
 *   Tab      : 자동 완성 (공통 부분까지 채우고, 연속 두 번째 Tab에 후보 목록. 빈 단어는 삑)
 *   Ctrl+C   : 입력 취소, $? = 130           Ctrl+D : 빈 줄이면 EOF
 *
 * 반환값: 0 = 성공 (buf에 '\n' 없이 저장), -1 = EOF 또는 오류
 * 줄을 다 읽으면 터미널 설정을 원래대로 되돌리므로 실행되는 명령은 평소 모드를 받는다.
 */
int line_edit(char *buf, size_t size, const char *prompt);

#endif
