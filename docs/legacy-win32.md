# HOP RT

Windows RT 8.1과 Windows 10 IoT Enterprise ARM32 빌드 15035를 대상으로 개발 중인 HOP 데스크톱 포트입니다. Golbin의 HOP 0.5.6에서 사용한 rhwp 0.9.1, PDF 어댑터, 글꼴 처리 코드와 아이콘을 사용합니다. Windows 호스트와 편집 화면은 Win32로 구현했습니다.

## 설치와 실행

[ARM32 설치 EXE 다운로드](https://github.com/che5ya/hop-rt/releases/download/v0.1.0-preview.1/HOP-RT-arm32-Setup.exe) · [포터블 ZIP](https://github.com/che5ya/hop-rt/releases/download/v0.1.0-preview.1/HOP-RT-arm32-portable.zip) · [릴리스와 검증 범위](https://github.com/che5ya/hop-rt/releases/tag/v0.1.0-preview.1)

- Surface RT에서는 `dist/HOP-RT-arm32-Setup.exe`를 실행합니다. 이 ARM32 설치 프로그램은 현재 사용자의 `%LOCALAPPDATA%\Programs\HOP RT`에 파일을 설치합니다. 시작 메뉴의 **HOP RT (ARM32)**에서 열 수 있고 제어판의 프로그램 목록에서 제거할 수 있습니다.
- MSI가 필요한 경우 `dist/HOP-RT-arm32.msi`도 제공합니다. ARM 패키지 속성과 압축을 푼 파일이 EXE 배포본과 일치하는지 검사했습니다. ARM32 Wine의 Windows Installer는 이 MSI를 플랫폼 오류 1633으로 거부했습니다. 두 대상 OS의 Windows Installer에서 설치 검증이 남아 있습니다.
- 포터블 배포본 `dist/HOP-RT-arm32-portable.zip`은 압축을 풀고 `HOP.exe`를 실행합니다. 함께 배포한 `fonts` 폴더를 실행 파일 옆에 둡니다.
- 설치 프로그램과 포터블 실행 파일은 모두 서명되지 않았습니다. 실행에는 해당 기기에서 일반 ARM32 데스크톱 앱을 허용하는 환경이 필요합니다.

## 문서 작업

파일 메뉴, 탐색기 또는 끌어놓기로 문서를 엽니다. 왼쪽 페이지에서 편집할 위치를 누르거나 오른쪽 목록에서 구역, 문단, 표 셀을 선택한 뒤 입력합니다. **문단 편집 적용**을 누르면 미리보기에 반영됩니다. 저장, 페이지 전환, PDF 출력, 인쇄 시에도 입력한 내용을 적용합니다. 저장 전에 닫으면 변경 내용 처리 방법을 묻습니다.

HWP/HWPX 읽기·쓰기, 암호 문서 열기 및 보호 유지, 실행 취소·다시 실행, 문서 찾기·모두 바꾸기, 글꼴·크기·색 변경, 최근 글자색, 표와 그림 삽입, 중첩 표 셀 본문 편집, 최근 문서, 새 창, 1·2·4쪽 보기, 확대 및 축소를 구현했습니다. 암호화 문서를 PDF로 내보내면 일반 PDF가 생성됩니다. 도움말의 **문서 엔진 자체 검사**는 임시 문서를 메모리에서 만들고 두 형식의 저장·읽기, 표 셀 내용, 페이지 렌더링, 검색 가능한 PDF 출력, 수식·도형·메모의 저장과 수정을 확인합니다.

삽입 메뉴의 **수식 · 도형 · 메모**에서 현재 본문 문단의 한글 수식 스크립트를 입력·수정하고, 선·타원·사각형을 추가하거나 도형 크기를 바꿀 수 있습니다. 문서의 메모를 읽거나 수정하고, 본문 또는 표 셀에서 선택한 글에 새 메모를 붙일 수 있습니다.

원본 Studio의 리본, 페이지 위 직접 편집, 수식 기호 팔레트, 도형 회전·그룹화, 메모 답글, 인쇄 미리보기 전체 옵션과 자동 업데이트는 아직 이식되지 않았습니다. 실제 RT 빌드별 호환성은 장치에서 설치, 한글 IME 조합, 프린터 드라이버, 복잡한 문서의 레이아웃까지 확인해야 합니다.

## Linux에서 빌드

Python 3.12 이상, Bash, curl, GNU patch, Rust **1.93.1**과 **rust-src**, LLVM-MinGW **20261202 msvcrt**의 Linux x86_64 도구, **wixl**, **msitools**, **NSIS 3.11**가 필요합니다. Ubuntu/Debian의 기본 x86/x64 MinGW에는 ARM32 컴파일러가 없습니다. 아래 명령은 저장소 루트에서 실행합니다.

```sh
rustup toolchain install 1.93.1 --profile minimal --component rust-src
export RUSTUP_TOOLCHAIN=1.93.1
export PATH="/path/to/llvm-mingw-20261202-msvcrt-ubuntu-22.04-x86_64/bin:$PATH"
./scripts/build.sh
```

제공된 Debian 13 x86_64 클라우드에서는 `./scripts/setup-cloud.sh`를 실행하고 `source /workspace/.hop-rt-tools/activate`로 도구를 활성화할 수 있습니다.

검증한 LLVM-MinGW Linux x86_64 아카이브의 SHA-256은 `f3dc5a5eae99d9f4db82caba3905ff2212e1d04d39f84a0c5ce0447608b20917`입니다. [LLVM-MinGW 도구 체인](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261202)

빌드는 고정된 소스 아카이브의 체크섬을 확인하고 `target/` 아래에 준비합니다. Windows의 온라인 글꼴 요청에는 시스템 SChannel을 사용합니다. ARM PE의 예외 처리 ABI, 32비트 메모리 구조체, 컴파일러 내장 함수 연결에 필요한 조정은 `toolchain/` 및 `scripts/`에 있습니다. 원본 Rust 설치와 시스템 폰트 디렉터리를 수정할 필요는 없습니다.

## 검증 명령

```sh
python3 scripts/prepare-engine.py
cargo test --release --locked
./scripts/test-fixtures.sh
```

실행 파일과 같은 폴더에서 `HOP.exe --self-test`를 실행할 수 있습니다. 자동 검사 시 프로세스 종료 코드 0은 성공입니다. GUI에서는 도움말 메뉴가 결과를 대화상자로 표시합니다. `tests/desktop-smoke.c`는 빈 HWP의 복사본을 열어 한글과 보조 평면 문자를 입력하고, Ctrl+S로 저장한 뒤 재실행해 내용과 Ctrl+F의 한글 선택 범위를 확인하는 Win32 테스트입니다.

Surface RT에서 처음 실행할 때는 **도움말 → 문서 엔진 자체 검사**로 엔진을 확인할 수 있습니다. 이어서 평소 사용하는 문서의 복사본을 열고 표 셀에 한글을 입력해 저장한 뒤 다시 열면 해당 기기의 입력기와 문서 레이아웃도 확인할 수 있습니다.

Linux에서 일반 HWP/HWPX와 암호로 보호한 두 문서를 읽고, 저장 후 다시 여는 검사를 수행했습니다. 24쪽 암호 HWPX 예제의 첫 쪽에서는 도형이 본문 하단을 약 11픽셀 넘는 엔진 경고가 보고됐습니다. ARM32 Wine에서 한글 본문과 표의 화면 렌더링, PDF 본문 텍스트 추출, 편집 창에서 한글 입력과 Ctrl+S 후 재열기를 확인했습니다. 글리프가 없는 문자나 컬러 이모지는 설치된 글꼴에 따라 PDF 검색 결과가 달라질 수 있습니다.

[원본 HOP](https://github.com/golbin/hop/tree/17dcacfae0a01e5b8ce16b035c2fa9cbc4971d89) · [rhwp 엔진](https://github.com/edwardkim/rhwp/tree/981ce66b4183b13c1a3b5907e04a8969c8c42034)
