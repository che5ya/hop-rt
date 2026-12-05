# HOP Studio RT

Surface RT에서 golbin/HOP 0.5.6의 문서 편집기를 실행하기 위한 ARM32 데스크톱 포트입니다. 원본 Studio의 메뉴, 도구 모음, 문서 페이지, 표 편집, 글자·문단 서식 코드를 그대로 빌드합니다. HOP가 지정한 rhwp 0.9.1과 함께 배포합니다. [HOP 소스](https://github.com/golbin/hop/tree/v0.5.6) · [rhwp 소스](https://github.com/edwardkim/rhwp/tree/v0.9.1)

## 설치

| 설치된 운영 체제 | 서명 없는 ARM32 설치 프로그램 |
| --- | --- |
| Surface RT · Windows RT 8.1 | [Windows RT 8.1용 EXE 다운로드](https://github.com/che5ya/hop-rt/releases/download/v0.5.6-rt.3/HOP-Studio-0.5.6-windows-rt81-arm32-Setup.exe) |
| Windows 10 IoT Enterprise ARM32 빌드 15035 | [Windows 10 빌드 15035용 EXE 다운로드](https://github.com/che5ya/hop-rt/releases/download/v0.5.6-rt.3/HOP-Studio-0.5.6-windows-15035-arm32-Setup.exe) |

각 설치 파일은 약 180 MiB이며 현재 사용자의 계정에 설치됩니다. 서명 없는 ARM32 데스크톱 앱을 실행할 수 있는 기기가 필요합니다. 설치 후 **시작 → HOP Studio RT**를 선택하세요. 사진 속 **HOP RT** 미리보기와 함께 설치할 수 있습니다. **HOP Studio RT rt.1 또는 rt.2**를 이미 설치했다면 제어판에서 해당 버전을 제거한 뒤 rt.3을 설치하세요. [릴리스 설명과 체크섬](https://github.com/che5ya/hop-rt/releases/tag/v0.5.6-rt.3)

**문서 열기**로 HWP/HWPX 파일을 열거나 **새 문서**를 선택하면 페이지 위에서 바로 편집할 수 있습니다. 아래는 RT 8.1용 HOP가 2×2 표가 있는 HWP를 열고 두 번째 셀에 한글을 입력한 화면입니다. 첫 번째 셀에는 앞서 저장한 굵게 서식이 남아 있습니다. Windows ARM32용 실행 파일을 ARM32 Wine 진단 모드에서 실행해 촬영했습니다.

![RT 8.1용 HOP에서 한글을 입력한 두 셀과 원본 서식 도구 모음](docs/hop-studio-rt81-table.png)

## 원본 코드와 RT 실행 방식

원본 Windows HOP는 Tauri 2와 WebView2를 사용합니다. RT 포트는 ARM32 Win32 호스트와 Venetium 1.4를 묶어 Studio를 독립 창에서 구동합니다. Windows RT 8.1 설치본에는 Thumb-2 런타임을, Windows 10 설치본에는 15035용 런타임을 담았습니다. 편집기와 엔진, 아이콘, 웹 글꼴은 로컬에 설치되며 문서 작업을 위해 외부 사이트에 접속할 필요가 없습니다. [Venetium의 대상 OS와 릴리스](https://github.com/hamed7ir/venetium/releases/tag/v1.4)

이 포트는 HOP에 이미 있는 WebAssembly 엔진 연결을 사용합니다. 탐색기에서 넘긴 HWP/HWPX는 같은 Studio의 문서 열기 함수에 연결됩니다. **파일 → PDF로 내보내기**는 원본 rhwp의 PDF 인쇄 대화상자를 사용하며 출력 대상에서 **PDF로 저장**을 선택합니다. 문서 열기와 다른 이름으로 저장에는 Windows 공용 대화상자를 사용합니다. 저장은 사용자가 고른 경로의 같은 폴더에 임시 파일을 완성한 뒤 원본을 교체합니다. 시작 화면의 최근 문서 목록은 Tauri 전용이라 비어 있습니다. HOP의 Tauri 자동 업데이트는 지원하지 않습니다.

## 검증 범위

2026년 12월 5일, Windows RT 8.1이 설치된 Surface RT에서 사용자가 HOP Studio RT를 실행해 약 75 KB의 공공기관 문서를 열고 편집했습니다. 문서를 여는 동안 ‘응답 없는 페이지’ 안내가 나타났으며, 계속 기다린 뒤 문서가 열렸습니다. 문서가 열린 뒤에는 편집이 정상적으로 동작했습니다. Surface RT 실기기에서 편집 내용 저장, 터치, 한글 IME 조합 입력, 대용량 문서와 인쇄는 추가 검증이 필요합니다. Windows 10 IoT Enterprise 빌드 15035용 설치 파일은 ARM32 Wine에서 검증했으며 실기기 결과는 아직 없습니다.

- 원본 Studio의 테스트 스위트 25개 파일, 199개 검사가 통과했습니다. 웹 호스트에서 PDF 내보내기를 누를 때 rhwp의 인쇄 명령을 호출하는지 확인하도록 해당 검사도 이식했습니다.
- 배포본과 동일한 Studio에서 표 도구로 2×2 표를 만들고 첫 셀에 한글을 입력해 굵게 적용했습니다. HWP 저장 후 다시 열기와 PDF 출력 대화상자 열기를 데스크톱 Chromium에서 확인했습니다.
- ARMv7 가상 머신의 Linux용 V8에서 배포본의 rhwp Wasm으로 같은 문서를 읽고, 다른 셀도 편집해 HWP와 HWPX로 저장했습니다. 두 파일을 다시 읽어 표 크기, 셀 위치, 한글, 굵게 속성과 페이지 SVG 생성을 확인했습니다.
- ARM32 Wine에서 두 EXE 설치 프로그램이 모두 종료 코드 0으로 완료됐습니다. 각각 설치된 HOP와 OS별 런타임 해시를 확인했고, RT 8.1용 설치 후 탐색기의 연결 명령도 확인했습니다. 두 EXE 모두 ARMNT/PE32 GUI이며 서명이 없습니다.
- rt.3의 두 Windows ARM32용 편집기에서 시작 화면의 **문서 열기**를 누르고 Windows 대화상자로 표가 포함된 HWP를 열었습니다. 문서 위에서 두 번째 셀에 “윈도우 표 편집”을 입력하고 **파일 → 다른 이름으로 저장**했습니다. 디스크에 쓴 HWP를 각각 다시 읽어 2×2 표, 첫 셀의 “서피스 표 편집”과 굵게 서식, 두 번째 셀의 새 한글을 확인했습니다. 원래 연 파일도 바이트 단위로 대조했습니다.
- 두 ARM32 파일 호스트에 같은 경로로 다시 저장해 덮어쓰기를 확인했습니다. 저장 도중 연결을 끊었을 때는 기존 파일이 보존됐습니다.
- ARM32 Wine에서는 기본 설정의 GPU 프로세스 시작이 실패했습니다. RT 8.1용은 rt.2부터 V8의 최적화 WebAssembly 컴파일러를 사용합니다. ARM32 Wine의 단일 프로세스 진단 모드에서 RT 8.1용 및 Windows 10 빌드 15035용 Venetium과 원본 엔진으로 각각 HWP 표를 읽고 페이지의 레이아웃, SVG, 캔버스를 생성했습니다. 두 번째 셀을 편집하고 저장한 HWP를 다시 읽어 셀의 내용을 확인했습니다. [ARM32 Wine 진단 화면](docs/hop-studio-arm32-wine.png)

## 빌드

Linux x86_64에서 Python 3.12 이상, Git, curl, Node.js 24와 Corepack, ARM32 지원 LLVM-MinGW(msvcrt), NSIS 3.11을 사용합니다. 이 저장소의 Debian 13 설정 스크립트가 교차 컴파일러와 NSIS를 설치합니다.

```sh
./scripts/setup-cloud.sh
. /workspace/.hop-rt-tools/activate
git clone --depth 1 --branch v0.5.6 https://github.com/golbin/hop.git /tmp/hop-src
git clone --depth 1 --filter=blob:none --sparse --branch v0.9.1 https://github.com/edwardkim/rhwp.git /tmp/rhwp-src
git -C /tmp/rhwp-src sparse-checkout set rhwp-studio rhwp-shared assets/fonts
python3 studio/build.py --hop /tmp/hop-src --rhwp /tmp/rhwp-src --test
python3 studio/package.py --runtime-cache /tmp/venetium-cache
```

빌드가 HOP 커밋과 그 커밋의 rhwp 하위 모듈 버전을 확인합니다. 원본의 잠금 파일로 Studio를 빌드하고 런타임 ZIP의 SHA-256을 확인한 뒤 `dist/studio/`에 두 설치 파일과 `SHA256SUMS`를 생성합니다.

브라우저 편집 검사를 재현하려면 빌드에 `--web-output /tmp/hop-test-site`를 추가합니다. 새 디렉터리에 복사된 자산을 `python3 -m http.server 18776 --bind 127.0.0.1 --directory /tmp/hop-test-site`로 제공한 뒤, Playwright와 Chromium이 설치된 환경에서 다음을 실행합니다.

```sh
CHROMIUM=/usr/bin/chromium node studio/tests/edit.cjs http://127.0.0.1:18776 /tmp/roundtrip.hwp
CHROMIUM=/usr/bin/chromium node studio/tests/native-files.cjs http://127.0.0.1:18776 /tmp/roundtrip.hwp
core=/tmp/hop-src/apps/studio-host/vendor/rhwp-core
node studio/tests/check-document.mjs "$core/rhwp.js" "$core/rhwp_bg.wasm" /tmp/roundtrip.hwp
```

이전 `v0.1.0-preview.1`의 Win32 문단 편집기와 해당 버전의 빌드·시험 기록은 별도 문서에 있습니다. [이전 배포본 문서](docs/legacy-win32.md)
