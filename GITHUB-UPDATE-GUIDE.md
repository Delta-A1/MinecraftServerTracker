# GitHub 업데이트 배포 안내

프로그램은 `Delta-A1/MinecraftServerTracker`의 최신 정식 Release에서 버전 번호와 공식 페이지 주소만 확인합니다.

1. 소스의 `kAppVersion`을 새 버전으로 변경합니다.
2. `v1.1.0`처럼 더 높은 태그로 Draft나 Pre-release가 아닌 정식 Release를 게시합니다.
3. 사용자가 실행 파일을 검증할 수 있도록 `SHA256SUMS.txt`를 함께 첨부합니다.

새 버전이 감지되면 메인 창에 `업데이트` 버튼이 나타납니다. 버튼은 공식 최신 Release 페이지를 기본 브라우저로 열 뿐이며 프로그램이 EXE를 다운로드하거나 자체 파일을 교체하지 않습니다.
