# MyPaint

MyPaint는 Windows용 한국어 그림 편집기입니다. 상단에서 도구와 색을 고르고 한 장의 캔버스에 그리거나 이미지를 편집할 수 있습니다. 로컬 MCP를 켜면 AI 채팅에서 같은 캔버스의 상태를 확인하고, 배율을 바꾸거나 직선을 그릴 수 있습니다.

**[MyPaint.exe 다운로드](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/MyPaint.exe)** · [기본 사용 영상](#기본-사용-영상) · [MCP 사용 영상](#mcp-사용-영상)

![MyPaint에서 상단 도구와 색상 팔레트로 도형을 그린 작업 화면](docs/media/mypaint-editor.png)

## 프로그램 콘셉트와 주요 기능

기본 그림판처럼 열기, 그리기, 일부 영역 수정, 저장을 한 화면에서 처리하는 것이 목표입니다. 도구와 색을 상단에 모으고 창이 좁아지면 일부 도구를 **더보기** 메뉴로 접습니다. 직접 그리던 작업을 그대로 두고 AI에 간단한 편집을 맡길 수 있도록, MCP가 그린 선도 일반 편집 이력에 기록하도록 설계했습니다.

| 영역 | 기능 |
| --- | --- |
| 그리기 | 연필, 브러시, 지우개, 직선, 사각형, 타원, 채우기, 스포이드, 텍스트 |
| 색상과 모양 | 전경색·배경색, 색상 선택, 선 굵기, Shift로 45° 직선·정사각형·정원 |
| 영역 편집 | 사각형 선택, 이동, 복사·붙여넣기, 삭제, 선택 영역 자르기 |
| 이미지와 보기 | 회전·뒤집기·크기 조정, 확대·축소, 스크롤, 화면에 맞추기 |
| 파일과 이력 | BMP·PNG·JPEG 열기와 저장, 실행 취소와 다시 실행 |

## 기본 사용법

1. Windows 10/11 x64에서 `MyPaint.exe`를 실행합니다. `Ctrl+N`으로 새 캔버스를 만들거나 `Ctrl+O`로 이미지를 엽니다.
2. 상단에서 도구와 전경색을 선택하고 캔버스에 그립니다. 직선·사각형·타원 도구에서 `Shift`를 누른 채 드래그하면 각도나 비율을 맞출 수 있습니다. 텍스트는 `Enter`로 확정합니다.
3. **선택**으로 영역을 잡은 뒤 `Ctrl+C`, `Ctrl+V`로 복사해 이동할 수 있습니다. 붙여넣은 영역 밖을 클릭하거나 `Enter`를 누르면 배치가 확정됩니다. 선택 영역만 남기려면 **이미지 → 자르기**를 사용합니다.
4. **보기 → 화면에 맞추기**로 전체 그림을 확인합니다. `Ctrl+Z`와 `Ctrl+Y`로 편집을 되돌리거나 다시 실행하고, `Ctrl+S`로 저장합니다.

### 기본 사용 영상

[![MyPaint 기본 사용 영상 미리보기](docs/media/mypaint-basic-preview.gif)](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/mypaint-basic-demo.mp4)

[기본 사용 영상 MP4](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/mypaint-basic-demo.mp4)

## 나만의 기능 · AI 채팅에서 MyPaint 조작

로컬 MCP는 AI 클라이언트가 실행 중인 MyPaint에 편집 요청을 전달하는 기능입니다. “캔버스를 200%로 확대하고 파란 선을 그려줘”라고 요청하면 MyPaint 창에 결과가 반영됩니다. **MCP 명령 로그**에서 클라이언트, 명령, 결과를 확인할 수 있습니다. 모델 이름은 클라이언트나 등록 인수로 전달된 경우 표시합니다.

![Antigravity가 캔버스 상태 조회, 배율 변경, 직선 그리기에 성공한 MyPaint 명령 로그](docs/media/mypaint-mcp.png)

### 연결과 사용법

1. 상단 **?** 또는 **MCP → 연결 안내**를 엽니다. **스킬 없이 바로 사용**은 지시문을 복사하고 마지막 `원하는 동작:` 아래에 요청을 적습니다. **스킬 설치용**은 `mypaint` 스킬과 서버를 등록해 다음 채팅에서 짧은 요청으로 재사용하는 방식입니다.
2. 같은 Windows 로그인 세션의 로컬 AI 클라이언트에 안내문을 붙여넣습니다. 처음 연결하면 안내문에 표시된 현재 `MyPaint.exe` 경로와 `--mcp-stdio` 인수로 서버를 등록합니다. Codex CLI, Claude Code, `agy.exe`와 Antigravity 데스크톱 앱의 등록 예시가 들어 있습니다. [Codex MCP 설정](https://learn.chatgpt.com/docs/extend/mcp?surface=cli) · [Claude Code MCP 설정](https://code.claude.com/docs/en/mcp) · [Antigravity MCP 설정](https://antigravity.google/docs/mcp/)
3. MyPaint에서 **MCP 꺼짐**을 눌러 켠 뒤, AI 채팅에서 아래처럼 요청합니다. 클라이언트가 도구 호출을 확인하면 필요한 호출을 승인합니다. MyPaint 상단 **로그**에서 결과를 다시 열어 볼 수 있습니다.

> MyPaint 캔버스 상태를 조회해 줘. 화면을 200%로 확대하고, 이미지 좌표 (210, 200)에서 (575, 370)까지 `#0055AA` 색으로 12픽셀 직선을 그려 줘.

| MCP 도구 | 동작 |
| --- | --- |
| `get_canvas_state` | 픽셀 폭·높이, 표시 배율, 미저장 변경 여부를 조회합니다. |
| `set_zoom` | `percent` 25~800으로 표시 배율을 바꿉니다. |
| `draw_line` | 이미지 왼쪽 위를 `(0, 0)`으로 하는 두 픽셀 좌표를 `#RRGGBB` 색과 1~64px 굵기의 선으로 잇습니다. |

### MCP 사용 영상

Antigravity CLI가 실제로 호출한 세 명령과 MyPaint 화면에 반영된 결과를 보여줍니다.

[![캔버스 상태 조회, 200% 확대와 직선 그리기의 MCP 시연 미리보기](docs/media/mypaint-mcp-preview.gif)](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/mypaint-mcp-demo.mp4)

[MCP 사용 영상 MP4](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/mypaint-mcp-demo.mp4)

## 설계와 구현

캔버스와 기본 그리기를 먼저 구현하고 선택·변환·이력·저장을 연결했습니다. 이후 일반 편집과 같은 문서 모델을 쓸 수 있도록 MCP 명령을 추가했습니다. 개발에는 C++14, MFC, Windows SDK의 GDI·GDI+를 사용했습니다.

| 구성 | 구현 방식 |
| --- | --- |
| 화면과 입력 | MFC 대화 상자가 메뉴·도구·단축키를 연결합니다. 캔버스 창은 화면 좌표를 이미지 좌표로 변환하고 32비트 DIB와 이중 버퍼로 캔버스와 미리보기를 그립니다. |
| 문서와 이력 | 문서 모델이 픽셀을 관리합니다. Undo/Redo는 일반 편집의 변경 영역과 치수가 바뀌는 변환을 각각 기록하며, 이력 메모리를 192 MiB로 제한합니다. |
| 이미지 입출력 | GDI+로 BMP·PNG·JPEG를 읽고 씁니다. 저장은 임시 파일에 완성한 뒤 대상 파일을 교체합니다. |
| MCP 통신 | `MyPaint.exe --mcp-stdio`가 JSON-RPC를 받아 같은 Windows 로그온 세션의 명명된 파이프로 전달합니다. 실행 중인 MyPaint가 GUI 스레드에서 요청을 적용하고 결과를 로그에 남깁니다. |

```mermaid
flowchart LR
    Client[로컬 AI 클라이언트] -->|MCP stdio| Bridge[MyPaint.exe 브리지]
    Bridge -->|Windows 명명된 파이프| Dialog[MyPaint GUI]
    Dialog --> Canvas[캔버스와 편집 이력]
    Dialog --> Log[명령 로그]
```

### 소스 빌드

Visual Studio 2022에 **v143 C++ x64 도구**, **Windows SDK**, **C++ MFC x86/x64**를 설치합니다. [MyPaint.sln](MyPaint.sln)을 열고 **Release | x64**로 빌드하거나 VS 2022 x64 개발자 명령 프롬프트에서 아래 명령을 실행합니다.

```cmd
msbuild MyPaint.sln /t:Build /p:Configuration=Release /p:Platform=x64
```

실행 파일은 `x64\Release\MyPaint.exe`입니다. 디버그 빌드는 `/p:Configuration=Debug`를 사용합니다. Release는 MFC와 C++ 런타임을 정적으로 링크합니다.

### 검증 방법

| 항목 | 확인 방법 |
| --- | --- |
| 빌드와 배포 | Debug·Release x64를 빌드했습니다. Release의 PE 헤더와 DLL 의존성을 검사하고, GitHub에서 받은 EXE의 SHA-256을 로컬 빌드와 대조했습니다. |
| 편집과 화면 | 개발 PC에서 150% DPI로 창 너비를 조절해 **더보기** 전환을 확인했습니다. 선택 영역을 자른 뒤 이미지 치수가 바뀌는지 확인하고, Undo·Redo의 복원 결과와 저장 후 다시 연 이미지를 비교했습니다. |
| MCP | Codex CLI와 Antigravity CLI로 캔버스를 조작하고 MyPaint 로그, 선의 픽셀 값, Undo 후 복원까지 확인했습니다. Antigravity 데스크톱 앱에서는 상태 조회·200% 확대·직선 요청의 반환값을 확인했습니다. |

개발 도구가 없는 Windows 10/11 환경에서의 설치 없는 실행은 별도 검증이 필요합니다.
