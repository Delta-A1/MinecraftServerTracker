# GitHub 자동 업데이트 배포 안내

프로그램은 `Delta-A1/MinecraftServerTracker`의 최신 정식 Release를 확인합니다.

1. `v1.1.0`처럼 현재 앱 버전보다 높은 태그로 정식 Release를 만듭니다.
2. 배포 실행 파일 이름을 정확히 `MinecraftServerTracker.exe`로 지정합니다.
3. Draft 또는 Pre-release가 아닌 정식 Release로 게시합니다.
4. 소스의 `kAppVersion`도 새 Release 버전과 일치시킵니다.

앱은 GitHub Releases API가 제공하는 SHA-256 digest와 내려받은 파일을 비교하며, 값이 없거나 일치하지 않으면 설치를 거부합니다. 인증 토큰은 저장하지 않으므로 공개 저장소에서만 동작합니다.
