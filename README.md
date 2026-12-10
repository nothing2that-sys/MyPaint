# MyPaint

**그림판처럼 그리고 편집하는 Windows 앱입니다.** 상단에서 도구와 색을 고르고 한 장의 캔버스에서 작업합니다. 로컬 MCP를 켜면 AI 채팅에서도 같은 캔버스를 조회하고, 확대하거나 직선을 그릴 수 있습니다.

[MyPaint.exe 다운로드](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/MyPaint.exe) · [기본 사용](#기본-사용) · [MCP 사용](#mcp-사용) · [설계와 제작](#설계와-제작)

![MyPaint 작업 화면. 위에는 도구와 색상, 가운데는 편집 중인 그림, 아래에는 이미지 크기와 배율이 표시됩니다.](docs/media/mypaint-editor.png)

**상단**에서 도구·색·굵기를 고르고 **가운데**에서 그리고 편집합니다. **하단**에서 이미지 크기와 배율을 확인합니다. 좁은 창에서는 일부 도구를 **더보기**에서 열 수 있습니다.

## 기본 사용

### 영상 · 도형 그리기부터 자르기까지

https://github.com/user-attachments/assets/7aef71a5-8056-415b-a001-84aee47f707f

[기본 사용 영상 MP4 다운로드](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/mypaint-basic-demo.mp4)

```mermaid
flowchart LR
    A[1. 새 그림 또는 열기] --> B[2. 도구와 색 선택 후 그리기]
    B --> C[3. 보기 조정과 영역 편집]
    C --> D[4. 결과 확인 후 저장]
    C -. 실행 취소 및 다시 실행 .-> B
```

| ① 열고 그리기 | ② 크게 보거나 전체 보기 |
| --- | --- |
| ![사각형 도구로 빈 캔버스에 파란 테두리를 그린 화면](docs/media/basic-01-draw.png) | ![200%로 확대된 그림과 하단 배율 표시](docs/media/basic-02-zoom.png) |
| `Ctrl+N`으로 새 그림을 만들거나 `Ctrl+O`로 이미지를 엽니다. 도구와 색을 고르고 드래그합니다. | 하단에서 확대·축소합니다. **보기 → 화면에 맞추기**로 전체 이미지를 볼 수 있습니다. |

| ③ 영역 수정 | ④ 되돌리고 저장하기 |
| --- | --- |
| ![그림을 둘러싼 점선 선택 영역과 자르기 버튼](docs/media/basic-03-crop.png) | ![실행 취소로 원래 캔버스 영역을 되살린 화면](docs/media/basic-04-undo.png) |
| **선택**으로 범위를 잡고 **이미지 → 자르기**를 누릅니다. 복사·붙여넣기 후에는 드래그로 이동하고 `Enter`나 영역 밖 클릭으로 확정합니다. | `Ctrl+Z`와 `Ctrl+Y`로 결과를 비교합니다. `Ctrl+S`로 BMP·PNG·JPEG 중 하나를 저장합니다. |

연필·브러시·지우개, 직선·사각형·타원, 채우기·스포이드·텍스트를 사용할 수 있습니다. `Shift`를 누른 채 도형을 그리면 45° 직선·정사각형·정원으로 맞춰집니다. 회전·뒤집기·크기 조정은 **이미지** 그룹에서 실행합니다.

## MCP 사용

MyPaint의 차별화 기능은 **AI 채팅에서 현재 열린 그림을 편집하는 로컬 MCP**입니다. 요청과 결과를 **MCP 명령 로그**에서 확인할 수 있고, AI가 그린 선도 `Ctrl+Z`로 되돌릴 수 있습니다.

### 영상 · MCP로 자전거 그리기

https://github.com/user-attachments/assets/dc525882-9929-4780-ab34-ea78794938ca

바퀴 둘레와 스포크를 먼저 그리고, 청록색 프레임과 안장·핸들·페달, 바구니를 더합니다. 로컬 stdio MCP 클라이언트가 `draw_line`을 88번 호출하는 실제 MyPaint 화면입니다.

[자전거 그리기 영상 MP4 다운로드](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/mypaint-mcp-bicycle-demo.mp4)

```mermaid
flowchart TD
    A[1. 상단 물음표로 연결 안내 열기] --> B{지시문 선택}
    B -->|이번 채팅에서 사용| C[바로 사용 지시문 뒤에 요청 작성]
    B -->|다음 채팅에서도 사용| D[mypaint 스킬 등록]
    C --> E[2. 로컬 클라이언트에 MCP 연결]
    D --> E
    E --> F[3. MyPaint에서 MCP 켜기]
    F --> G[4. AI 채팅에서 요청]
    G --> H[5. 캔버스와 명령 로그 확인]
```

| ① 지시문 선택 | ② 연결 후 캔버스 조회 |
| --- | --- |
| ![MCP 연결 안내에서 스킬 없이 바로 사용과 스킬 설치용을 선택하는 화면](docs/media/mcp-01-guide.png) | ![MCP를 켜고 800×600 캔버스 상태를 조회한 화면과 성공 로그](docs/media/mcp-02-state.png) |
| **스킬 없이 바로 사용**은 복사문 끝 `원하는 동작:` 아래에 요청을 적습니다. **스킬 설치용**은 다음 채팅에서도 `mypaint`를 불러오는 방식입니다. | 같은 Windows 로그인 세션에서 AI 클라이언트를 엽니다. 최초 연결에만 `MyPaint.exe --mcp-stdio`를 등록하고, MyPaint에서 **MCP 켜짐**으로 바꿉니다. |

**③ 캔버스에서 그리기** · AI 클라이언트에 아래처럼 요청할 수 있습니다. 선분별 요청과 결과는 MyPaint 명령 로그에 남습니다.

> MyPaint의 캔버스 크기를 확인하고, 중앙에 자전거 옆모습을 크게 그려 줘. 검푸른 바퀴 두 개를 여러 선분으로 만들고, 밝은 스포크와 청록색 프레임을 그려 줘. 안장, 핸들, 페달, 주황색 바구니도 추가해 줘.

| 바퀴와 스포크 | 프레임과 부품을 더한 완성 화면 |
| --- | --- |
| ![MyPaint MCP로 그린 두 바퀴와 스포크](docs/media/mcp-bicycle-wheels.png) | ![MyPaint MCP로 완성한 자전거 옆모습](docs/media/mcp-bicycle-finished.png) |

연결 안내에는 Codex CLI, Claude Code, `agy.exe`, Antigravity 데스크톱 앱의 등록 예시가 들어 있습니다. 처음에는 `get_canvas_state`로 연결을 확인하고, `set_zoom`으로 배율을 바꾸거나 `draw_line`으로 이미지 좌표를 잇습니다. [Codex MCP](https://learn.chatgpt.com/docs/extend/mcp?surface=cli) · [Claude Code MCP](https://code.claude.com/docs/en/mcp) · [Antigravity MCP](https://antigravity.google/docs/mcp/)

## 설계와 제작

```mermaid
flowchart LR
    UI[MFC 화면과 편집 도구] -->|직접 조작| VIEW[캔버스 입력과 렌더링]
    AI[로컬 AI 클라이언트] -->|MCP stdio| BRIDGE[MyPaint.exe 브리지]
    BRIDGE -->|같은 Windows 로그온 세션의 명명된 파이프| GUI[GUI 스레드의 MCP 처리]
    GUI --> VIEW
    GUI --> LOG[명령과 결과 로그]
    VIEW --> DOC[문서 모델과 픽셀]
    DOC <--> HISTORY[Undo와 Redo]
    DOC <--> IMAGE[GDI+ 이미지 입출력]
```

캔버스와 기본 그리기부터 만들고 선택·변환·저장·이력을 연결한 뒤 MCP를 추가했습니다. 직접 조작과 MCP 명령은 같은 문서 모델을 거칩니다. C++14와 MFC로 UI를 만들고, 화면은 GDI의 32비트 DIB와 이중 버퍼로 그립니다. 변경 영역 중심으로 편집 이력을 저장하며, 이력 메모리는 192 MiB로 제한합니다. MCP 브리지는 JSON-RPC를 전달하고 캔버스 변경은 GUI 스레드에서 적용합니다.

### 실행과 빌드

Windows 10/11 x64에서는 [Release의 MyPaint.exe](https://github.com/nothing2that-sys/MyPaint/releases/download/v1.0.0.1/MyPaint.exe)를 바로 실행할 수 있습니다. 소스에서 빌드할 때는 VS 2022의 v143 C++ x64 도구, Windows SDK, C++ MFC x86/x64를 설치합니다. [MyPaint.sln](MyPaint.sln)의 **Release | x64** 구성을 빌드하면 `x64\Release\MyPaint.exe`가 생성됩니다.

```cmd
msbuild MyPaint.sln /t:Build /p:Configuration=Release /p:Platform=x64
```

### 검증 순서

```mermaid
flowchart LR
    A[Debug와 Release x64 빌드] --> B[실제 화면에서 편집과 파일 입출력 확인]
    B --> C[로컬 AI의 MCP 호출 확인]
    C --> D[배포 EXE 의존성과 다운로드 검사]
```

| 확인 대상 | 검증 방법 |
| --- | --- |
| 편집과 화면 | 150% DPI에서 창 너비를 바꿔 도구 배치를 확인했습니다. 자르기 전후 치수, Undo·Redo, 저장 후 다시 열었을 때의 결과를 비교했습니다. |
| MCP | Codex CLI와 Antigravity CLI의 실제 요청을 보내 로그와 배율, 직선의 픽셀 값과 Undo 복원을 확인했습니다. Antigravity 데스크톱 앱에서는 세 도구의 반환값을 확인했습니다. |
| 배포 | Release의 Windows DLL 의존성을 점검하고 공개 다운로드의 SHA-256을 로컬 EXE와 비교했습니다. 개발 도구가 없는 별도 Windows PC에서의 실행은 미검증입니다. |
