# MyPaint

MyPaint는 Windows x64용 한국어 그림 편집기입니다. MFC 대화 상자에서 그림을 만들고 편집해 BMP·PNG·JPEG로 저장할 수 있습니다. 로컬 MCP를 켜면 실행 중인 MyPaint의 캔버스 상태를 조회하고, 화면 배율을 바꾸거나 Undo 가능한 직선을 그릴 수 있습니다.

## 빌드와 실행

Visual Studio 2022에서 v143 C++ x64 도구, Windows SDK, C++ MFC x86/x64 구성 요소를 설치합니다. [MyPaint.sln](MyPaint.sln)을 열고 **Release | x64**로 빌드합니다. VS 2022의 x64 개발자 명령 프롬프트에서는 다음 명령으로 같은 구성을 빌드할 수 있습니다.

~~~cmd
msbuild MyPaint.sln /t:Build /p:Configuration=Release /p:Platform=x64
~~~

Debug 빌드는 `/p:Configuration=Debug`를 사용합니다. Release 실행 파일은 `x64\Release\MyPaint.exe`입니다. 일반 편집은 EXE를 바로 실행합니다.

대상은 Windows 10/11 x64입니다. 창의 DPI를 다루는 Win32 API는 Windows 10 버전 1607부터 제공됩니다. Release는 MFC와 C++ 런타임을 정적으로 링크하며 Windows 기본 DLL을 사용합니다. [Windows DPI API](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getdpiforwindow)

## 편집 기능

- **캔버스와 보기** — 새 그림, 초기화, 25~800% 확대·축소, 가로·세로 스크롤을 지원합니다. **보기 → 화면에 맞추기**로 전체 이미지를 현재 창 안에 표시할 수 있습니다. 큰 그림은 이 명령을 통해 25%보다 낮은 배율로도 볼 수 있습니다. 좁은 창에서는 **더보기**에서 전체 도구에 접근할 수 있습니다.
- **도구와 색** — 연필, 브러시, 지우개, 직선, 사각형, 타원, 색 채우기, 스포이드, 텍스트를 사용할 수 있습니다. 직선·사각형·타원을 드래그하면서 Shift를 누르면 45° 간격 직선·정사각형·정원으로 맞춰집니다. 전경색과 배경색을 고르고 선 굵기를 조절합니다. 텍스트는 Enter로 확정하거나 Esc로 취소합니다.
- **선택과 변환** — 사각 영역을 잡은 뒤 이동·복사·자르기를 할 수 있습니다. **이미지 → 자르기**로 선택 영역만 남기면 그림의 픽셀 크기도 바뀝니다. Delete는 선택 영역을 배경색으로 지웁니다. 전체 회전·뒤집기·크기 조정과 자르기·삭제는 Ctrl+Z로 되돌릴 수 있습니다.
- **붙여넣기** — Ctrl+V로 가져온 영역은 파선으로 표시됩니다. 영역 안에서는 이동 커서가 나타나고 드래그로 위치를 조정할 수 있습니다. 영역 밖을 클릭하거나 Enter를 누르면 캔버스 픽셀로 확정됩니다. 미리보기 중 Esc·Delete·Ctrl+Z는 붙여넣기를 취소하고, 확정 뒤 Ctrl+Z는 붙여넣은 픽셀을 되돌립니다.
- **이력과 파일** — Ctrl+Z·Ctrl+Y로 실행 취소·다시 실행, Ctrl+C·Ctrl+V로 복사·붙여넣기, Ctrl+N·Ctrl+O·Ctrl+S로 새로 만들기·열기·저장을 실행합니다. 투명 PNG를 열면 현재 배경색에 합성합니다.

## 로컬 MCP 연결

1. MyPaint 상단의 **?** 또는 **MCP → 연결 안내**를 엽니다. MCP가 꺼져 있어도 열 수 있습니다.
2. 안내 방식을 선택하고 **지시문 복사**를 누릅니다. **스킬 없이 바로 사용**은 로컬 AI 채팅에 붙여넣고 맨 끝의 `원하는 동작:` 아래에 요청을 적습니다. **스킬 설치용**은 `mypaint/SKILL.md` 본문과 사용자 스킬 경로를 담고 있어 다음 채팅에서도 같은 안내를 사용할 수 있습니다. [Codex 스킬](https://learn.chatgpt.com/docs/build-skills#where-codex-loads-local-skills) · [Claude Code 스킬](https://code.claude.com/docs/en/skills#choose-where-skills-load) · [Antigravity 스킬](https://antigravity.google/docs/skills/)
3. 두 방식 모두 같은 Windows 로그인 세션에서 MCP 연결이 필요합니다. 처음 연결하면 안내문에 나온 현재 EXE 경로로 서버를 등록합니다. MyPaint에서 **MCP 꺼짐**을 눌러 켠 뒤 “MyPaint 캔버스 상태 알려줘”라고 요청합니다. 설치한 스킬을 직접 부르려면 Codex CLI에서 `$mypaint`, Claude Code와 Antigravity에서 `/mypaint`를 사용합니다.

Antigravity 데스크톱 앱에서는 **Customizations → Installed → MCP Servers → Copy Config File Path**에서 설정 파일 위치를 확인합니다. 안내문의 `mypaint` 항목을 해당 JSON 파일의 기존 `mcpServers`에 추가하고 서버를 다시 불러옵니다. [Antigravity 앱 설정](https://antigravity.google/docs/mcp/#antigravity-app)

Codex 설정을 직접 편집할 때는 아래 예시 경로를 실행 중인 EXE의 절대 경로로 바꿉니다. TOML의 작은따옴표는 Windows 경로의 역슬래시를 그대로 읽습니다. [Codex TOML 설정](https://learn.chatgpt.com/docs/extend/mcp?surface=cli#configure-with-config-toml)

~~~toml
[mcp_servers.mypaint]
command = 'C:\Apps\MyPaint\MyPaint.exe'
args = ['--mcp-stdio']
~~~

`--mcp-stdio`는 GUI 창을 새로 열지 않고, 이미 실행 중인 MyPaint 창과 연결하는 모드입니다. 상단 **MCP 꺼짐** 버튼을 눌러 켜면 명령 로그 창이 열립니다. 꺼진 상태에서 요청은 거절됩니다. 로그 창을 닫아도 연결 상태와 기록은 유지되고 상단 **로그**로 다시 열 수 있습니다. 로그는 클라이언트 이름을 표시합니다. 모델 이름을 전달하지 않으면 **미제공**으로 표시됩니다. 등록 인수 뒤에 `'--model-label', '시연 모델 이름'`을 추가하면 사용자가 설정한 이름으로 표시됩니다.

| 도구 | 입력 | 동작 |
| --- | --- | --- |
| `get_canvas_state` | 없음 | 이미지 폭·높이, 화면 배율, 미저장 상태를 조회합니다. |
| `set_zoom` | `percent` 25~800 | 표시 배율을 바꿉니다. |
| `draw_line` | `x1`, `y1`, `x2`, `y2`, `color` (`#RRGGBB`), `width` 1~64 | 이미지 내부의 0부터 시작하는 픽셀 좌표 두 개를 직선으로 잇습니다. |

시연할 때는 도구 호출을 승인할 수 있는 대화형 Codex 세션을 열고, 기본 800×600 캔버스에서 다음과 같이 요청합니다. Codex가 실행 확인을 표시하면 시연에 필요한 MyPaint 도구 호출을 승인합니다.

> MyPaint의 현재 상태를 확인하고 화면을 200%로 확대해 줘. 이미지의 (10, 20)에서 (80, 40)까지 #0055AA, 굵기 4px 직선을 그리고, (12, 24)에서 (88, 48)까지 같은 색과 굵기로 두 번째 직선을 그려 줘. 그다음 화면을 50%로 축소해 줘.

캔버스와 로그에서 좌표가 다른 두 요청을 확인하고 Ctrl+Z·Ctrl+Y로 마지막 획의 실행 취소·다시 실행을 확인합니다. MCP를 끈 뒤에도 일반 편집과 파일 저장을 사용할 수 있습니다.

Antigravity CLI 1.5.27에서도 임시 작업공간으로 캔버스 조회, 200% 확대, 파란 직선 그리기를 실제 호출했습니다. MyPaint 로그에 세 요청이 성공으로 기록됐고, 직선의 픽셀 값과 실행 취소 후 복원까지 확인했습니다.

## 구현과 검증

- **화면** — MFC 대화 상자가 메뉴와 도구를 라우팅하고, 캔버스 창이 32비트 top-down DIB와 이중 버퍼로 편집 결과 및 미리보기를 표시합니다.
- **편집과 저장** — 문서 모델이 편집 확정과 192 MiB 이력 상한을 관리합니다. 작은 편집은 변경 영역을 저장하고, 치수를 바꾸는 변환은 이미지와 치수를 함께 되돌릴 수 있게 기록합니다. GDI+ 입출력은 저장할 파일을 임시 파일에서 완성한 뒤 대상 경로에 교체합니다.
- **MCP** — stdio JSON-RPC 브리지가 같은 로그온 세션의 명명된 파이프로 요청을 전달합니다. GUI 스레드에서 배율과 그리기 요청을 적용하며 직선은 일반 그리기와 같은 실행 취소 이력에 들어갑니다.

개발 PC에서 Debug·Release 빌드, 150% DPI의 GUI 동작과 파일 저장·재열기를 확인했습니다. 독립 stdio 클라이언트와 Codex CLI로 배율 변경과 직선 두 개를 실행하고, 실제 픽셀·개별 Undo·로그 팝업을 확인했습니다. 개발 도구가 설치되지 않은 Windows 10·11 환경에서의 실행은 별도 검증이 필요합니다.
