# 캐릭터 언리얼 연결

대상: `C:/Users/c9606/Desktop/unreal/ProjectUnchanged/ProjectUnchanged.uproject`

## 확인 방법

- `Tools/Open-FieldAgent-Game.cmd`: 빌라 맵에서 직접 조작.
- V: 1인칭 → 뒤쪽 3인칭 → 정면 확인 시점. 동일한 캐릭터를 계속 조작한다.
- 정면 확인 시점은 캐릭터 앞에서 뒤를 바라본다. 이동 키는 여전히 캐릭터 방향 기준이므로 화면상 방향이 반대로 느껴질 수 있다. 일반 플레이는 1인칭 또는 뒤쪽 3인칭을 사용한다.
- WASD 이동, 마우스 시점, 기존 C 촬영과 Tab 태블릿 유지.
- `Tools/Open-FieldAgent-Review.cmd`: 세 방향 걷기 비교 장면. 조작용 맵과 별개.
- 에디터에서는 `/Game/Unchanged/Maps/CharacterReview`를 열고 Play.

## 반영 사항

- `/Game/Unchanged/Characters/FieldAgent`: SK_FieldAgent, 공용 스켈레톤, Idle/Walk, 원본 4K 텍스처 4종과 머티리얼.
- 높이 163cm 기준 캡슐 반높이 81.5cm. 눈높이 지면 약154.5cm, 카메라 전방 오프셋18cm.
- 기존 BP_HorrorCharacter에 FieldAgentAppearanceComponent를 추가. 기존 입력·게임모드 유지.
- FieldAgentAnimInstance에서 속도에 따라 대기/걷기 혼합. 걷기 길이 약1.283초, 대기1초.
- 1인칭에서는 머리 뼈 이하를 숨겨 자기 얼굴/머리카락이 시야를 가리지 않게 함. 3인칭은 전체 모델 표시.
- Charakuru의 승인된 원본 `.charakit`와 Blend는 수정하지 않음.

## 현재 한계와 다음 작업

- 머리/코트의 승인된 걷기 움직임을 애니메이션에 구워 넣었다. Chaos Cloth 또는 실시간 머리·코트 충돌이 전환된 것은 아니다.
- 머티리얼은 원본 UV/색상 텍스처를 사용하는 Unreal Default Lit이다. MToon 셰이더와 조명 반응이 동일하지 않다.
- 대기와 전방 걷기만 연결. 옆걸음/뒷걸음/달리기 전용 동작, 태블릿·문 열기 손동작은 후속 작업이다.
- 3인칭은 모델과 애니메이션 확인용. 멀티플레이 복제 및 상호작용 거리 보정은 별도 검증 필요.
- 빌드와 기본 실행, 시점 전환을 확인하되 모든 동작의 관통 해소를 보장하지 않는다.
