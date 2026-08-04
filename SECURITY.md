# 보안 안내

## 배포 파일 검증

공식 실행 파일은 이 저장소의 GitHub Releases에서만 배포합니다. 함께 제공되는 `SHA256SUMS.txt`와 내려받은 파일의 SHA-256 값을 비교할 수 있습니다.

```powershell
Get-FileHash .\MinecraftServerTracker.exe -Algorithm SHA256
```

## 현재 빌드 보호 설정

- 스택 보호 및 추가 보안 검사 (`/GS`, `/sdl`)
- DEP/NX 및 64비트 High Entropy ASLR
- Control Flow Guard와 Intel CET 호환 설정
- 정적 Visual C++ 런타임 사용
- 안전한 종속 DLL 검색 설정

## 코드 서명

현재 공개판 실행 파일에는 Authenticode 코드 서명이 없습니다. Windows SmartScreen 경고가 나타날 수 있습니다.

## 취약점 신고

민감한 취약점은 공개 이슈에 재현용 비밀정보를 올리지 말고 저장소 소유자에게 비공개로 알려 주세요.
