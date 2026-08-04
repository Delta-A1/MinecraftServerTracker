# Minecraft Server Tracker

Windows용 Minecraft Java Edition 다중 서버 추적기입니다. 서버 목록 핑을 이용해 온라인 상태, 지연 시간, 접속 인원과 공개된 플레이어 정보를 표시합니다.

## 주요 기능

- 여러 서버를 서버별 비동기 단계로 조회
- 서버 버전, 구동기 및 공개된 모드 목록 표시
- 접속자·최근 종료자·과거 접속 기록과 스킨 표시
- 추적 플레이어 및 서버 상태 알림
- 한국어/영어, 밝은/어두운 테마, 축소 모드
- GitHub Releases 새 버전 확인과 공식 다운로드 페이지 연결
- 설정과 기록을 `%APPDATA%\Delta Technology\Minecraft Server Tracker`에 저장

## 실행

[Releases](https://github.com/Delta-A1/MinecraftServerTracker/releases)에서 `MinecraftServerTracker.exe`를 내려받아 실행합니다. 이 프로그램은 별도 콘솔 창을 표시하지 않습니다.

## 빌드

Visual Studio 2022의 **Desktop development with C++** 워크로드와 Windows SDK가 필요합니다.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

또는 Developer Command Prompt에서 `build-msvc.bat`을 실행할 수 있습니다.

## 제한 사항

- Java Edition 전용입니다.
- 플레이어·구동기·모드 정보는 서버가 공개한 범위에서만 표시됩니다.
- 서버 시작 전에 접속한 플레이어의 정확한 최초 접속 시각은 측정할 수 없습니다.
- 현재 공개판 실행 파일에는 Authenticode 코드 서명이 적용되지 않았습니다.

## 업데이트 확인

앱은 시작할 때 정식 GitHub Release의 버전 정보만 확인합니다. 새 버전이 있으면 메인 창의 설정 버튼 왼쪽에 `업데이트` 버튼이 나타나며, 클릭하면 공식 Release 페이지가 기본 브라우저에서 열립니다. 앱이 실행 파일을 직접 내려받거나 교체하지 않습니다.
