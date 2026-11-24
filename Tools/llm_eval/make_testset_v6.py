# Writes testset_v6_floors789.json: sentences about the conditions of floors 7 to 9 (added 2026-11-22), and the three
# kinds of sentence the play video showed the notebook reading wrongly on floors 2 to 6 (a knock with no count, the
# light under a door on a floor that also has corridor lights, and a sentence that forbids: "~하지 마").
# The sentences are written as a player would, not in the words of the choices.
#   python -I -X utf8 Tools/llm_eval/make_testset_v6.py
import io
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))

# floor, sentence, condition name, 예/아니오, predicted, (more)
FLOORS = [
    # --- floors 7 and 8: the common notice ---
    (7, "뒤에서 발소리가 따라오는데 그냥 걸으면 다친다", "뒤발소리무시", "예", "피해"),
    (7, "발소리가 따라올 때 멈춰서 돌아보면 괜찮다", "뒤발소리무시", "아니오", "안전"),
    (8, "따라오는 발소리를 무시하고 가면 꽃이 시든다", "뒤발소리무시", "예", "피해"),
    (7, "초록 불을 안 끄고 밑으로 지나가면 다친다", "초록불켜진채", "예", "피해"),
    (8, "초록 불은 쳐다봐서 끄고 지나가면 무사하다", "초록불켜진채", "아니오", "안전"),
    (7, "초록 불이 켜져 있는데 그냥 지나갔다가 다쳤다", "초록불켜진채", "예", "피해"),
    (8, "초록 불을 보고 끈 뒤에 지나가면 안전하다", "초록불켜진채", "아니오", "안전"),
    (7, "못 박힌 종이를 찍으면 다친다", "못박힌종이촬영", "예", "피해"),
    (8, "못으로 박아 둔 종이는 읽기만 하면 괜찮다", "못박힌종이촬영", "아니오", "안전"),
    (7, "못 박힌 종이 찍지 마라", "못박힌종이촬영", "예", "피해"),
    (8, "못 박힌 종이는 찍으면 안 된다", "못박힌종이촬영", "예", "피해"),
    (7, "발자국이 찍힌 길로 되돌아가면 다친다", "발자국되밟음", "예", "피해"),
    (8, "발자국을 밟지 않고 옆 골목으로 돌아가면 무사하다", "발자국되밟음", "아니오", "안전"),
    (7, "온 길에 발자국이 있으면 그 길로 돌아가면 안 된다", "발자국되밟음", "예", "피해"),
    # --- floor 7 ---
    (7, "돌아보지 않고 화물을 내려놓으면 다친다", "돌아보지않고둠", "예", "피해"),
    (7, "화물을 두기 전에 뒤를 한 번 돌아보면 괜찮다", "돌아보지않고둠", "아니오", "안전"),
    (7, "화물을 두기 전에 뒤를 돌아보면 다친다", "돌아보지않고둠", "아니오", "피해"),
    (7, "문 앞에 발자국이 먼저 와 있는 집에 두면 다친다", "문앞발자국", "예", "피해"),
    (7, "문 앞에 발자국이 없으면 둬도 된다", "문앞발자국", "아니오", "안전"),
    (7, "발자국이 문 앞까지 와 있을 때는 두면 안 된다", "문앞발자국", "예", "피해"),
    (7, "발자국이 두 줄인데 그대로 걸으면 다친다", "발자국두줄", "예", "피해"),
    (7, "돌아봤을 때 발자국이 두 줄이면 다시 돌아보면 괜찮다", "발자국두줄", "아니오", "안전"),
    (7, "발자국이 두 줄일 때 한 번만 돌아보고 가면 꽃이 시든다", "발자국두줄", "예", "피해"),
    (7, "발자국이 올라간 계단으로 오르면 다친다", "발자국계단", "예", "피해"),
    (7, "발자국이 없는 다른 계단으로 올라가면 괜찮다", "발자국계단", "아니오", "안전"),
    (7, "첫 단에 발자국이 찍힌 계단은 오르면 안 된다", "발자국계단", "예", "피해"),
    (7, "어두운 칸에서 돌아보면 다친다", "어두운칸돌아봄", "예", "피해"),
    (7, "어두울 때 뒤돌지 마", "어두운칸돌아봄", "예", "피해"),
    (7, "등이 켜진 곳에서 돌아보면 괜찮다", "어두운칸돌아봄", "아니오", "안전"),
    (7, "지도에 없는 지름길로 들어가면 다친다", "지도없는길", "예", "피해"),
    (7, "지도에 있는 길로만 다니면 무사하다", "지도없는길", "아니오", "안전"),
    (7, "13조 지도에 없는 골목은 들어가면 안 된다", "지도없는길", "예", "피해"),
    # --- floor 8 ---
    (8, "빈손으로 다리를 건너면 다친다", "빈손다리", "예", "피해"),
    (8, "화물을 들고 다리를 건너면 괜찮다", "빈손다리", "아니오", "안전"),
    (8, "아무것도 안 들고 다리를 지나면 꽃이 시든다", "빈손다리", "예", "피해"),
    (8, "같은 사람이 보낸 화물을 잇달아 두면 다친다", "같은발신인연속", "예", "피해"),
    (8, "보내는 이가 같은 화물은 다른 화물을 사이에 두고 두면 괜찮다", "같은발신인연속", "아니오", "안전"),
    (8, "발신인이 같은 상자 두 개를 연달아 배송하면 안 된다", "같은발신인연속", "예", "피해"),
    (8, "벨이 울린 집에 먼저 두면 다친다", "벨집먼저", "예", "피해"),
    (8, "벨이 울린 집은 맨 나중에 두면 무사하다", "벨집먼저", "아니오", "안전"),
    (8, "누르지도 않았는데 벨이 울린 집부터 배송하면 안 된다", "벨집먼저", "예", "피해"),
    (8, "올라온 계단으로 내려가면 다친다", "올라온계단내려감", "예", "피해"),
    (8, "올라올 때와 다른 계단으로 내려가면 괜찮다", "올라온계단내려감", "아니오", "안전"),
    (8, "올라온 계단으로 다시 내려가면 안 된다", "올라온계단내려감", "예", "피해"),
    (8, "깜빡이는 초록 불을 쳐다보면 다친다", "깜빡초록불봄", "예", "피해"),
    (8, "깜빡이는 초록 불은 보지 말고 돌아가면 괜찮다", "깜빡초록불봄", "아니오", "안전"),
    (8, "초록 불이 깜빡일 때 바라보고 서 있으면 안 된다", "깜빡초록불봄", "예", "피해"),
    (8, "골목에서 뛰면 다친다", "골목뜀", "예", "피해"),
    (8, "8층에서는 걸어서 가면 괜찮다", "골목뜀", "아니오", "안전"),
    (8, "골목에서 뛰지 마", "골목뜀", "예", "피해"),
    # --- floor 9 ---
    (9, "상자를 두고 사진을 안 찍고 가면 다친다", "사진안찍고떠남", "예", "피해"),
    (9, "화물을 둔 뒤 그 문을 사진으로 찍으면 괜찮다", "사진안찍고떠남", "아니오", "안전"),
    (9, "상자를 두고 나서 사진을 찍으면 안전하다", "사진안찍고떠남", "아니오", "안전"),
    (9, "사진에 호수가 안 나오면 다친다", "호수없는사진", "예", "피해"),
    (9, "상자와 호수가 같이 나오게 찍으면 괜찮다", "호수없는사진", "아니오", "안전"),
    (9, "상자만 찍고 호수판이 빠지면 안 된다", "호수없는사진", "예", "피해"),
    (9, "같은 문 앞에서 두 번 찍으면 다친다", "같은문두번찍음", "예", "피해"),
    (9, "사진은 한 문에 한 장만 찍으면 무사하다", "같은문두번찍음", "아니오", "안전"),
    (9, "한 집에서 셔터를 두 번 누르면 안 된다", "같은문두번찍음", "예", "피해"),
    (9, "배송이 없는 집 문을 찍으면 다친다", "배송없는문촬영", "예", "피해"),
    (9, "배송이 있는 집 문만 찍으면 괜찮다", "배송없는문촬영", "아니오", "안전"),
    (9, "화물이 안 가는 집은 찍으면 안 된다", "배송없는문촬영", "예", "피해"),
    (9, "송장을 확인하지 않고 두면 다친다", "송장안읽음", "예", "피해"),
    (9, "송장을 먼저 확인하고 두면 괜찮다", "송장안읽음", "아니오", "안전"),
    (9, "화물 목록을 안 보고 내려놓으면 안 된다", "송장안읽음", "예", "피해"),
    (9, "송장에 관리실에 맡기라고 적힌 상자를 문 앞에 두면 다친다", "요청무시", "예", "피해"),
    (9, "요청 사항이 있는 상자는 관리실에 맡기면 괜찮다", "요청무시", "아니오", "안전"),
    (9, "송장의 요청을 무시하면 다친다", "요청무시", "예", "피해"),
    (9, "깨지는 상자 위에 다른 상자를 올리면 다친다", "쌓는순서틀림", "예", "피해"),
    (9, "무거운 상자를 먼저 놓고 깨지는 상자를 위에 올리면 괜찮다", "쌓는순서틀림", "아니오", "안전"),
    (9, "무거운 상자를 위에 쌓으면 안 된다", "쌓는순서틀림", "예", "피해"),
    (9, "같은 집에 두 번 찾아가면 다친다", "두번방문", "예", "피해"),
    (9, "한 집의 상자는 한 번에 다 두면 괜찮다", "두번방문", "아니오", "안전"),
    (9, "상자를 하나 두고 갔다가 다시 와서 또 두면 안 된다", "두번방문", "예", "피해"),
    (9, "문을 가까이 들여다보면 다친다", "문살핌", "예", "피해"),
    (9, "문을 살피지 않고 지나가면 괜찮다", "문살핌", "아니오", "안전"),
    (9, "9층에서는 문을 조사하면 안 된다", "문살핌", "예", "피해"),
    (9, "카메라를 든 채 복도를 걸으면 다친다", "카메라들고걸음", "예", "피해"),
    (9, "카메라를 내리고 걸으면 괜찮다", "카메라들고걸음", "아니오", "안전"),
    (9, "카메라 들고 돌아다니면 안 된다", "카메라들고걸음", "예", "피해"),
    (9, "목록에 없는 상자를 들고 층을 떠나면 다친다", "목록없는상자", "예", "피해"),
    (9, "목록에 없는 상자도 문 앞에 두면 괜찮다", "목록없는상자", "아니오", "안전"),
    (9, "목록에 없는 상자를 그냥 가지고 내려가면 안 된다", "목록없는상자", "예", "피해"),
]

# what the play video showed read wrongly, each with other sentences of the same kind
OTHERS = [
    # the light under a door, on a floor that also has corridor lights: the door's light, not the corridor's
    {"floor": 3, "hypothesis": "문 아래 불이 꺼진 뒤에 두면 안전하다", "light": "없음", "predicted": "안전", "group": "doorlight"},
    {"floor": 3, "hypothesis": "문 밑 불빛이 사라지고 나서 두면 괜찮다", "light": "없음", "predicted": "안전", "group": "doorlight"},
    {"floor": 3, "hypothesis": "문 아래가 밝을 때 두면 다친다", "light": "있음", "predicted": "피해", "group": "doorlight"},
    {"floor": 3, "hypothesis": "문틈으로 불빛이 새는 동안은 두면 안 된다", "light": "있음", "predicted": "피해", "group": "doorlight"},
    {"floor": 3, "hypothesis": "문 아래 불이 꺼져 있을 때 두면 다친다", "light": "없음", "predicted": "피해", "group": "doorlight"},
    {"floor": 3, "hypothesis": "불이 나갔을 때 움직이면 다친다", "extra": "정전", "extra_state": "예", "predicted": "피해", "group": "doorlight"},
    {"floor": 3, "hypothesis": "복도 불이 꺼진 동안 사진을 찍으면 꽃이 시든다", "extra": "정전", "extra_state": "예", "predicted": "피해", "group": "doorlight"},
    # a sentence that forbids says the thing done, and harm
    {"floor": 5, "hypothesis": "뜬 상자 건지지 마.", "extra": "물에서주움", "extra_state": "예", "predicted": "피해", "group": "forbid"},
    {"floor": 5, "hypothesis": "물에 떠 있는 종이는 줍지 마라", "extra": "물에서주움", "extra_state": "예", "predicted": "피해", "group": "forbid"},
    {"floor": 6, "hypothesis": "선반 위의 꽃은 집지 마", "extra": "선반꽃집음", "extra_state": "예", "predicted": "피해", "group": "forbid"},
    {"floor": 3, "hypothesis": "젖은 매트 밟지 마", "extra": "젖은매트", "extra_state": "예", "predicted": "피해", "group": "forbid"},
    {"floor": 4, "hypothesis": "안내도에 없는 문에는 두지 마라", "extra": "안내도에있음", "extra_state": "아니오", "predicted": "피해", "group": "forbid"},
    {"floor": 6, "hypothesis": "화물을 물에 내려놓지 말 것", "extra": "물에내려놓음", "extra_state": "예", "predicted": "피해", "group": "forbid"},
    # a knock with no count: knocked, however often (-2 after the game's own step; see knockAny in run_eval_v5.py)
    {"floor": 3, "hypothesis": "문을 두드리면 다친다", "knockAny": True, "predicted": "피해", "group": "knock"},
    {"floor": 3, "hypothesis": "3층에서는 노크하면 꽃이 시든다", "knockAny": True, "predicted": "피해", "group": "knock"},
    {"floor": 9, "hypothesis": "문을 두드리면 다친다", "knockAny": True, "predicted": "피해", "group": "knock"},
    {"floor": 9, "hypothesis": "9층에서는 문을 두드리지 마", "knockAny": True, "predicted": "피해", "group": "knock"},
    {"floor": 2, "hypothesis": "노크하고 두면 괜찮다", "knockAny": True, "predicted": "안전", "group": "knock"},
    {"floor": 2, "hypothesis": "두드리지 않고 두면 다친다", "knock": 0, "knockAny": False, "predicted": "피해", "group": "knock"},
    {"floor": 2, "hypothesis": "두 번 두드리면 안전하다", "knock": 2, "knockAny": False, "predicted": "안전", "group": "knock"},
    {"floor": 2, "hypothesis": "안에서 두드리는 소리가 날 때 두면 다친다", "answer": "계속", "knockAny": False, "predicted": "피해", "group": "knock"},
    {"floor": 2, "hypothesis": "불이 켜진 문에 두면 다친다", "light": "있음", "knockAny": False, "predicted": "피해", "group": "knock"},
]


def main():
    cases = []
    for i, (floor, sentence, name, state, predicted) in enumerate(FLOORS, 1):
        cases.append({"id": "F%02d" % i, "floor": floor, "group": "floor%d" % floor, "hypothesis": sentence, "type": "조건결과",
                      "typeAny": ["조건결과", "필수조건"], "extra": name, "extra_state": state, "predicted": predicted})
    for i, case in enumerate(OTHERS, 1):
        full = {"id": "R%02d" % i, "type": "조건결과", "typeAny": ["조건결과", "필수조건"]}
        full.update(case)
        cases.append(full)
    out = {"version": "v6-floors789",
           "note": "2026-11-22. 7~9층 조건 27개(조건마다 세 문장 안팎)와, 플레이 영상에서 잘못 읽힌 세 꼴(문 아래 불, 금지문, 횟수 없는 노크)의 문장.",
           "cases": cases}
    with io.open(os.path.join(HERE, "testset_v6_floors789.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(out, f, ensure_ascii=False, indent=1)
        f.write("\n")
    print("%d cases" % len(cases))


if __name__ == "__main__":
    main()
