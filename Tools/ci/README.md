# 빌드 자동화 (Jenkins)

`main`에 push하면 5분 안에 Jenkins가 감지해 테스트 → 패키징 → 자동 플레이 검증을 돌리고 압축본을 보관한다.

- 주소: http://127.0.0.1:8080 (이 PC에서만 접속), 계정 `admin`, 비밀번호 `%USERPROFILE%\Jenkins\admin-password.txt`
- 설치 위치: `%USERPROFILE%\Jenkins`. 로그인 시 시작 프로그램의 `Start-Jenkins.cmd`가 켠다.
- 파이프라인: 저장소의 `Jenkinsfile`. 잡 설정 원본: `Tools/ci/job-config.xml`.
- GitHub 인증: 같은 Windows 사용자의 `gh auth login`을 그대로 쓴다. Jenkins에 토큰을 넣지 않는다.

## 조건

- PC가 켜져 있고 사용자가 로그인되어 있어야 한다(게임 창을 띄워 검증하므로 서비스로 돌릴 수 없다).
- 빌드는 `Jenkins\ws`의 별도 복사본에서 돌아서, 바탕화면 프로젝트의 에디터는 켜 둬도 된다. 다만 빌드 중에는 PC가 느려진다.
- 압축본은 빌드 페이지의 Artifacts에서 받는다. 최근 3개 빌드 것만 남는다.

## 자동 플레이 검증은 건드린 층만 걷는다

패키지 검증(`Tools/Build-Package.ps1 -SmokeTest`)의 `clear` 봇은 1~10일차를 전부 걸으면 38분쯤 걸린다. 그래서 **마지막으로 통과한 빌드 뒤에 바뀐 파일**을 보고, 그 파일이 깨뜨릴 수 있는 층의 날만 걷는다. 나머지 날은 건너뛰고, 마지막 날의 회수품과 귀환(엔딩)은 언제나 확인한다. `fail` 봇은 늘 그대로 돈다.

- 층과 날짜: 2층 = 1·2일차, 3층 = 3·4일차, 4층 = 5·6일차, 5층 = 7·8일차, 6층 = 9·10일차.
- 층을 고르는 것: `Tools/ci/Select-Floors.ps1 -From <마지막으로 통과한 커밋>`. 결과가 `-UnchangedClearFloors=3,6`처럼 봇에 넘어간다. 고른 층이 없으면 `none`(걷는 날 없이 엔딩만).
- 마지막으로 통과한 커밋: Jenkins가 체크아웃 때 넣어 주는 환경 변수 `GIT_PREVIOUS_SUCCESSFUL_COMMIT`. `Build-Package.ps1`의 `-Since` 기본값이 이것이다.
- 무엇 때문에 어느 층이 골라졌는지는 빌드 로그에 파일마다 한 줄씩 나온다(`  5,6  <- 경로  (까닭)`). 봇의 통과 줄에도 남는다: `AUTOPLAY PASS: clear run reached the ending (walked floors 3,6; skipped 2,4,5)`.

### 공용 파일은 층을 고르지 않는다

모든 층이 쓰는 것(공용 코드와 에셋, 파이프라인, 표에 없는 경로)은 아래 표에서 **공용**이다. 공용 파일은 어느 층도 고르지 않는다. 공용 파일만 바뀐 빌드는 걷는 날 없이 엔딩만 확인하고(1분 안쪽), 층이 정해진 파일이 같이 바뀌었으면 그 층만 걷는다. 전 층을 걷는 데 빌드 시간의 대부분이 들어서 11-18에 이렇게 낮췄다. 공용 코드가 어느 층을 깨뜨려도 자동으로는 잡히지 않으니, 전 층은 아래 "손으로"의 방법으로 돌린다. 빌드 로그에는 `N shared files changed and picked no floor`라고 남는다.

### 전 층을 도는 경우

저절로:

- 마지막으로 통과한 커밋을 모를 때(첫 빌드, 손으로 돌릴 때), 그 커밋이 이 복사본에 없을 때, 스크립트가 실패했을 때.
- Shipping 패키지(날짜를 건너뛰는 `Unchanged.Day` 명령이 없어서 봇이 층 목록을 무시한다).

손으로:

- Jenkins: 잡의 **Build with Parameters**에서 `ALL_FLOORS`를 켠다. (이 매개변수는 이 Jenkinsfile로 한 번 빌드된 뒤부터 보인다.)
- 직접: `powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Build-Package.ps1 -SmokeTest -AllFloors`. `-Since`를 주지 않고 Jenkins 밖에서 돌려도 전 층이다.
- 봇만: `ProjectUnchanged.exe -UnchangedAutoPlay=clear` (인자가 없으면 전 층). `-UnchangedClearFloors=all`도 같다.

배포할 묶음을 만드는 빌드는 `ALL_FLOORS`를 켜고 돌린다. 공용 코드를 고친 것은 이때에만 전 층에서 확인된다.

### 파일 → 층 표

표의 원본은 `Tools/ci/floor-map.json` 한 곳이다. 위에서부터 먼저 맞는 줄이 정한다(`**`는 폴더 여러 개, `*`는 이름 하나 안의 아무 글자). 여기 적힌 것은 그 파일을 읽기 쉽게 옮긴 것이니, 고칠 때는 json을 고치고 이 표를 맞춘다.

| 경로 | 층 | 까닭 |
|---|---|---|
| `Docs/**`, `**/*.md`, `.claude/**`, `.gitignore`, `.vsconfig`, `.mcp.json` | 없음 | 게임에 안 들어감 |
| `Tools/content_seed/DT_UnchangedEvidence.json` | 바뀐 행의 층 | 아래 "한 파일 안에서 가르기" |
| `Content/Unchanged/Data/DT_UnchangedEvidence.uasset` | 시드를 따름 | 시드 json과 같이 바뀌면 json이 정하고, 혼자 바뀌면 공용 |
| `Tools/Build-Package.ps1`, `Tools/ci/Select-Floors.ps1`, `Tools/ci/floor-map.json` | **공용** | 검증과 층 고르기 그 자체 |
| `Tools/llm_eval/**`, `Tools/shorts/**`, `Tools/art/**`, `Tools/audio/**`, `Tools/map/**`, `Tools/package/**`, `Tools/content_seed/**`(시드 json 빼고), `Tools/ci/**`(위 둘 빼고), `Tools/*.py`, `Tools/*.cmd`, `Record-Clip.ps1`, `Send-Discord.ps1`, `measure_vram.ps1`, `Run-Tests.ps1` | 없음 | 패키지에 안 들어가는 도구. 에셋 원본·에디터 스크립트는 그 결과물인 `Content/` 쪽이 정함 |
| `Source/.../Unchanged/Tests/**` | 없음 | 자동화 테스트. Test 단계가 늘 돌림 |
| `UnchangedDeliveryWater.cpp`, `UnchangedWaterProps.*`, `UnchangedWaterMirror.*`, `UnchangedFloatingBox.*` | 5·6 | 물 |
| `UnchangedDemoContent.cpp` | 바뀐 줄의 층 | 아래 "한 파일 안에서 가르기" |
| `UnchangedHints.cpp` | 없음 | 힌트 문장. `clear` 봇은 힌트 창을 열지 않음 |
| `UnchangedSettings.*` | 없음 | 설정. 시작할 때 적용되는 것은 어느 층을 걷든 거치고, 설정 화면은 봇이 열지 않음 |
| `UnchangedLlm.*`, `UnchangedHypothesisReview.cpp` | 없음 | 수첩 읽기. 모델은 시작할 때 올라가고, `clear` 봇은 수첩에 쓰지 않음 |
| `UnchangedMaze.*` | 없음 | 7·8층. `clear` 봇이 가지 않음 |
| `UnchangedHud.*` | **공용** | 봇이 태블릿을 직접 누르고, 화면 표시는 모든 층에 떠 있음 |
| 그 밖의 `Source/**` | **공용** | 공용 코드: `UnchangedDeliverySubsystem.*`, `UnchangedDeliveryFloors.cpp`, `UnchangedFloorRules.*`, `UnchangedVilla.*`, `UnchangedAutoPlay.*`, `UnchangedPlayerController.*`, `UnchangedInteractables.*`, `UnchangedReactions.*`, `UnchangedFloorMap.*`, `UnchangedFont.*`, `UnchangedTeams.*`, `UnchangedCameraStatic.*`, `UnchangedGameMode.*`, `UnchangedTypes.h`, `UnchangedRuleIds.h`, `UnchangedHints.h`, `UnchangedHypothesisReview.h`, `UnchangedDemoContent.h`, 캐릭터(`FieldAgent*`, `ProjectUnchangedCharacter.*`), `*.Build.cs`, `*.Target.cs` 등 |
| `Content/Unchanged/Art/Materials/M_Water.uasset`, `M_WaterRipple.uasset`, `Content/Unchanged/Audio/SW_Lap`·`SW_Wade`·`SW_WaterShift`·`SW_Drip`·`SW_Surge`·`SW_SurgeGather.uasset` | 5·6 | 물 재질과 물 소리 |
| `Content/Unchanged/Data/Photos/T_EV5N8_Photos.uasset` | 5 | 기록 EV-5-N8의 사진 |
| 그 밖의 `Content/**` | **공용** | 공용 에셋(맵, 재질, 소리, 글꼴, 캐릭터) |
| `Jenkinsfile`, `Config/**`, `*.uproject`, `Plugins/**` | **공용** | 파이프라인과 프로젝트 설정 |
| 표에 없는 경로(`.gitattributes` 등) | **공용** | 모르는 것은 공용으로 친다 |

`UnchangedDeliveryFloors.cpp`는 3·4·5·6층 판정이 한 함수씩 섞여 있어 가르지 않고 공용으로 둔다.

### 한 파일 안에서 가르기

- **기록 시드(`DT_UnchangedEvidence.json`)**: 두 커밋의 json을 행 이름으로 맞대어, 내용이 바뀌었거나 생기거나 없어진 행만 센다. 층은 행의 `AppliesToFloor`(F2~F6), 없으면 이름의 `EV-<층>-`. `DesignNote`만 바뀐 행은 게임에 안 들어가므로 세지 않는다. 1층·건물 전체 행(`EV-L-…`, `AppliesToFloor`가 F1이나 None)이 바뀌면 공용, 행의 순서가 바뀌어도 공용. 7층 위의 행은 봇이 가지 않으므로 층 없음.
- **`UnchangedDemoContent.cpp`**: 바뀐 줄(주석만 있는 줄과 빈 줄은 뺌)마다 층을 가리키는 표시를 찾는다: `F5_…`(문·게시판·뜬 상자 id), `"F5"`, `EV-5-`, `Floor5`, `Door507`, `MIRROR5_`. 2~6층을 가리키는 줄은 그 층들, 표시가 없는 줄이나 1층을 가리키는 줄은 공용이라 층을 고르지 않는다(나머지 줄이 가리키는 층은 걷는다). 7·8층만 가리키는 줄은 층 없음. 표시의 정규식은 `floor-map.json`의 `lineTokens`.

### 봇이 날을 건너뛰는 방식

`BuildClear`는 전체 경로를 날마다 그대로 짠 다음, 걷지 않는 층의 날에 해당하는 걸음을 빼고 그 자리에 콘솔 명령 `Unchanged.Day <n>`을 넣는다(다른 확인용 봇들이 날짜를 뛸 때 쓰는 그 명령: 앞의 날을 배송한 것으로 치고 n일차를 1층 시작 자리에서 연다). 그래서 걷는 날의 걸음은 전 층을 돌 때와 한 걸음도 다르지 않고, 게임 판정에는 봇을 위한 예외가 없다. 마지막 날의 층을 건너뛸 때는 `Unchanged.FinishDay`로 그날 배송을 마친 것으로 치고 책을 집어 현관으로 나간다.
