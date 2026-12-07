# 배송 수칙은 변경되지 않았습니다

> 아무도 살지 않는 10층 빌라. 매일 배송할 화물은 도착합니다.
> 게시판과 남겨진 기록을 살펴보고, 수칙을 추리해 무사히 배송하세요.

**1인칭 규칙 괴담 퍼즐** | Windows | Unreal Engine 5.8 · C++ | 개인 프로젝트

[요약 영상](https://youtu.be/zne-waCD55c?si=C5OQtgg-pbjTxsUu) · [전체 플레이 영상](https://youtu.be/TUzEQ4caUGk?si=9L1SunAUHHDyO3O7)

[![게임 요약 영상 보기](https://img.youtube.com/vi/zne-waCD55c/hqdefault.jpg)](https://youtu.be/zne-waCD55c?si=C5OQtgg-pbjTxsUu)

## 게임 소개

플레이어는 배송 회사의 탐사 14조 대원입니다. 16일 동안 빌라의 각 층에 화물을 배송하며 게시판, 이전 대원의 메모, 회사 문서를 통해 층마다 다른 수칙을 알아내야 합니다.

1. 1층 카운터에서 그날의 화물을 수령합니다.
2. 현장을 살피고 게시판과 메모를 촬영해 증거를 모읍니다.
3. 태블릿에서 기록을 비교하고, 추론한 수칙을 수첩에 적습니다.
4. 확인한 수칙을 따라 화물을 배송하고 1층으로 돌아옵니다.

수칙을 어기면 꽃이 시들고, 꽃을 모두 잃으면 그날을 다시 시작합니다. 촬영한 기록과 수첩은 남습니다. 힌트는 단계별로 확인할 수 있습니다.

## 주요 구현

### 자유 문장 추론과 결정적 판정

```text
플레이어의 문장 → 로컬 LLM이 조건을 구조화 → C++이 관찰 기록과 대조 → 결과와 근거 표시
```

LLM은 문장에서 층, 조건과 예상 결과를 추출하는 역할을 맡고, 수칙 판정과 반례 탐색은 C++ 로직이 담당합니다. 로컬 모델을 사용할 수 없을 때는 플레이어가 조건을 직접 선택할 수 있습니다.

동일한 60개 문장으로 비교한 개발 측정에서 기본 E4B는 55/60, LoRA 학습 후 Vulkan 백엔드의 E4B는 59/60을 기록했습니다. 이는 해당 측정 세트의 결과이며 모든 문장에 대한 정확도를 뜻하지 않습니다. 상세 조건과 다른 평가 결과는 [측정 기록](Docs/측정/로컬LLM_평가_진행상태.md)을 참고하세요.

### 기록과 층별 규칙

- 촬영한 메모와 게시판을 태블릿에 보관하고, 두 기록을 나란히 비교하거나 위아래로 읽을 수 있습니다.
- 층별 배송 조건과 플레이어가 관찰한 사건을 기록해 수칙 추론과 피해 판정에 활용합니다.
- 각 층의 복도와 소품은 공통 구조 위에 층별 구성과 연출을 더하는 방식으로 제작했습니다.

### 자동화와 검증

- Unreal Automation Test로 배송, 수칙 판정, 엘리베이터와 기록 관련 동작을 검사합니다.
- 자동 플레이로 실제 입력을 통한 배송 흐름을 검증하고, Jenkins에서 테스트와 패키징을 실행합니다.
- 로컬 LLM은 별도 평가 데이터와 측정 스크립트로 정확도·응답 시간·메모리 사용량을 비교했습니다.

## 조작

| 입력 | 동작 |
|---|---|
| `W A S D` / 마우스 | 이동 / 시점 |
| `Shift` | 달리기 |
| `E` / `R` / `F` | 확인·사용 / 노크 / 화물 수령·두기 |
| `G` | 오늘의 송장 확인 |
| `C` / 마우스 왼쪽 | 카메라 들기 / 촬영 |
| `Tab` | 태블릿 열기·닫기 |
| `1`–`6` | 태블릿의 업무·메시지·증거·추론·규칙집·조작 페이지 |
| `V` | 증거 페이지 확대·원래 크기 |
| `Esc` | 메뉴 |

## 실행과 개발 환경

이 저장소에는 프로젝트 소스와 에셋이 포함되어 있습니다. **게임 실행 파일은 현재 GitHub 릴리스에 게시되어 있지 않습니다.**

개발 환경에서 열려면 Windows, Unreal Engine 5.8, Visual Studio의 C++ 개발 도구와 Git LFS가 필요합니다. `.uproject`에 설정된 에디터 플러그인도 설치되어 있어야 합니다.

```powershell
git lfs install
git clone https://github.com/unorderedDerivery/ProjectUnchanged.git
cd ProjectUnchanged
git lfs pull
```

`ProjectUnchanged.uproject`를 열고 요청에 따라 C++ 모듈을 빌드합니다. 게임 맵은 `Content/Unchanged/Maps/UV_Villa.umap`입니다.

자동 테스트와 Windows 패키징 스크립트:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Run-Tests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Build-Package.ps1 -Version 1.0.0 -Config Shipping
```

스크립트는 기본적으로 `C:\Program Files\Epic Games\UE_5.8`의 엔진을 사용하며 `-EngineDir`로 변경할 수 있습니다. 패키징 시 에디터를 종료해야 하고, 스크립트가 요구하는 `llama-server`와 학습된 GGUF 모델은 Git 저장소에 포함되어 있지 않으므로 별도로 준비해야 합니다. 경로는 `-LlmDir`로 지정할 수 있습니다. 게임 내 수동 조건 입력은 로컬 모델 없이도 사용할 수 있습니다.

## 프로젝트 구성

| 경로 | 내용 |
|---|---|
| `Source/ProjectUnchanged/Unchanged` | 게임 규칙, 태블릿 UI, 레벨 생성, 로컬 LLM 연동과 자동 플레이 |
| `Source/ProjectUnchanged/Unchanged/Tests` | Unreal Automation Test |
| `Content/Unchanged` | 맵, 캐릭터, 소품, 재질과 사운드 |
| `Tools/llm_eval`, `Tools/llm_finetune` | 모델 평가·학습 관련 도구 |
| `Tools/ci`, `Jenkinsfile` | 빌드·자동 플레이 검증 파이프라인 |
| `Docs/측정` | LLM과 메모리 측정 기록 |

## 제작 및 크레딧

기획, 프로그래밍, 레벨 구성, 로컬 LLM 연동, 자동화와 CI를 진행한 개인 프로젝트입니다. 시각 리소스 제작에는 AI 도구를 활용했습니다.

사용한 사운드와 출처는 [사운드 크레딧](Tools/package/CREDITS.txt)에 정리되어 있습니다. 외부 리소스는 각 출처의 이용 조건을 따릅니다. 이 저장소 전체에 적용되는 오픈소스 라이선스는 아직 별도로 지정되어 있지 않습니다.
