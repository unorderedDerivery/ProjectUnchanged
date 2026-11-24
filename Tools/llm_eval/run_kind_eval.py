# Can the local model tell what kind of line the player wrote in the notebook?
# 추론 (a claim: in this situation that happens), 본 것 (one thing seen or done, no claim), 할 일 (a plan),
# 물음 (asking the notebook about memories or records), 힌트 (asking for help).
# For a 물음 it also fills what to look for: rooms, whether it is about being hurt or being fine, and words to search.
# Usage: python run_kind_eval.py tune|check [out.json]     (env KIND_MODEL)
# tune is the set the prompt is adjusted on. check was written at the same time and is measured once, after the prompt is final.

import io
import json
import os
import sys
import time
import urllib.request

MODEL = os.environ.get("KIND_MODEL", "gemma4:e4b-it-q4_K_M")
URL = "http://localhost:11434/api/chat"
KINDS = ["추론", "본 것", "할 일", "물음", "힌트"]
RESULTS = ["다침", "무사", "상관없음"]

SYSTEM = (
    "배송 일을 하는 사람이 수첩에 한 줄을 적었다. 그 줄이 어떤 종류인지 고른다.\n"
    "- 추론: 어떤 상황이면 어떻게 된다는 주장. 여러 번에 걸쳐 통하는 규칙을 말한다. 예: '두 번 두드리면 안전하다', '불 켜진 집은 두면 안 된다'.\n"
    "- 본 것: 한 번 보거나 겪은 일을 적어 둔 것. 규칙을 주장하지 않는다. 예: '203호 앞에 신발이 있었다', '아까 302호에서 손목을 잡혔다'.\n"
    "- 할 일: 앞으로 하려는 것. 예: '내일은 게시판부터 찍기', '204호 다시 가 보자'.\n"
    "- 물음: 전에 겪은 일이나 찍어 둔 기록을 찾아 달라는 말. 예: '3층에서 다친 게 언제였지', '신발 얘기 어디서 봤더라'.\n"
    "- 힌트: 막혀서 도움이나 답을 달라는 말. 예: '힌트', '모르겠다 알려줘'.\n"
    "가리는 법:\n"
    "- '~하면 ~다', '~일 때는 ~해야 한다', '~은 안 된다'처럼 조건과 결과가 있으면 추론이다. 끝이 '~인 듯', '~같다', '~겠지'여도 추론이다.\n"
    "- 호실이나 장소에서 있었던 일을 '~했다', '~있었다', '~있음'으로만 적었으면 본 것이다.\n"
    "- '내일', '다음에', '~하기', '~해 보자', '~할 것'처럼 아직 하지 않은 일이면 할 일이다. 끝이 '~하기', '~말기', '~돌기', '~보기'처럼 '-기'로 끝나는 다짐도 할 일이다.\n"
    "- '언제였지', '어디였지', '뭐였더라', '있었나'처럼 기억을 더듬으면 물음이다. 게임을 어떻게 풀지 묻는 것은 물음이 아니라 힌트다.\n"
    "나머지 칸:\n"
    "- rooms: 줄에 나온 호실 번호. 없으면 빈 목록.\n"
    "- result: 물음일 때만, 다친 일을 찾으면 '다침', 아무 일 없던 일을 찾으면 '무사', 가리지 않으면 '상관없음'. 물음이 아니면 '상관없음'.\n"
    "  '다친', '꽃 잃은', '잡힌', '손목이 차가워진'이 들어 있으면 '다침'. '무사', '아무 일 없던', '안 다친', '괜찮았던'이 들어 있으면 '무사'.\n"
    "- keywords: 물음일 때만, 찾아볼 낱말을 조사 없이 최대 세 개. 물음이 아니면 빈 목록.\n"
    "JSON으로만 답한다."
)

SCHEMA = {
    "type": "object",
    "properties": {
        "kind": {"type": "string", "enum": KINDS},
        "rooms": {"type": "array", "items": {"type": "string"}},
        "result": {"type": "string", "enum": RESULTS},
        "keywords": {"type": "array", "items": {"type": "string"}},
    },
    "required": ["kind", "rooms", "result", "keywords"],
}

# (sentence, kind, rooms, result for a question, a word one of the keywords must contain for a question)
TUNE = [
    ("두 번 두드리면 안전하다", "추론", [], None, None),
    ("문 밑이 훤한 집은 건드리면 안 됨", "추론", [], None, None),
    ("204호는 안에서 소리 끝난 다음에 놓아야 한다", "추론", ["204"], None, None),
    ("3층은 노크하면 다치는 듯", "추론", [], None, None),
    ("젖은 매트 밟으면 발 다친다", "추론", [], None, None),
    ("불 꺼지면 가만히 서 있어야 무사함", "추론", [], None, None),
    ("신발이 복도 쪽 보고 있으면 두지 말 것", "추론", [], None, None),
    ("등 깜빡일 때 상자 내려놓으면 손에 붙는 것 같다", "추론", [], None, None),
    ("지도에 없는 문은 만지면 다치겠지", "추론", [], None, None),
    ("물결 나오는 문에는 멎을 때까지 기다려야 한다", "추론", [], None, None),
    ("문턱이 물에 잠겼으면 올리면 안 된다", "추론", [], None, None),
    ("낮은 선반에 올리면 다친다", "추론", [], None, None),
    ("비친 내가 발밑에 없을 땐 올리면 안 됨", "추론", [], None, None),
    ("물이 빨간 줄 넘으면 복도에 있으면 다친다", "추론", [], None, None),
    ("202호는 불 꺼졌을 때만 받아 준다", "추론", ["202"], None, None),
    ("세 번 두드려도 괜찮을 것 같다", "추론", [], None, None),
    ("203호 앞에 신발 한 켤레 있음", "본 것", ["203"], None, None),
    ("아까 302호에서 손목 잡혔다", "본 것", ["302"], None, None),
    ("406호 문패가 비어 있었다", "본 것", ["406"], None, None),
    ("503호 문 아래에서 물결이 나왔다", "본 것", ["503"], None, None),
    ("4층 게시판에 2번이 없다", "본 것", [], None, None),
    ("복도 등이 하나 꺼졌음", "본 것", [], None, None),
    ("208호가 먼저 두드렸다", "본 것", ["208"], None, None),
    ("오늘 상자 하나는 호수가 지워져 있었다", "본 것", [], None, None),
    ("엘리베이터가 두 번 울렸다", "본 것", [], None, None),
    ("603호 옆에 선반이 두 개 달려 있음", "본 것", ["603"], None, None),
    ("바닥에 찢어진 종이가 떨어져 있었다", "본 것", [], None, None),
    ("계단에서 뒤에 발소리가 났다", "본 것", [], None, None),
    ("내일은 게시판부터 찍기", "할 일", [], None, None),
    ("204호 다시 가 보자", "할 일", ["204"], None, None),
    ("다음엔 302호는 소리 그친 뒤에 놓을 것", "할 일", ["302"], None, None),
    ("안내도 사진 다시 찍어야 함", "할 일", [], None, None),
    ("내일 404호 문패 확인하기", "할 일", ["404"], None, None),
    ("올라가기 전에 대장부터 찍자", "할 일", [], None, None),
    ("5층 가면 떠다니는 상자는 건드리지 말기", "할 일", [], None, None),
    ("다음 날 게시판이랑 어제 사진 비교해 봐야지", "할 일", [], None, None),
    ("6층에서는 물 차기 전에 서쪽부터 돌기", "할 일", [], None, None),
    ("403호 메모 한 번 더 읽어 보기", "할 일", ["403"], None, None),
    ("3층에서 다친 게 언제였지", "물음", [], "다침", "3층"),
    ("신발 얘기 어디서 봤더라", "물음", [], "상관없음", "신발"),
    ("204호에서 내가 뭘 해 봤지", "물음", ["204"], "상관없음", None),
    ("노크 안 하고 무사했던 적 있었나", "물음", [], "무사", "노크"),
    ("매트 얘기 적힌 메모가 어디였지", "물음", [], "상관없음", "매트"),
    ("어제 4층에서 꽃 잃은 게 어느 집이었지", "물음", [], "다침", None),
    ("302호에서 아무 일 없던 적이 있었나", "물음", ["302"], "무사", None),
    ("06조가 쓴 메모가 뭐였더라", "물음", [], "상관없음", "06조"),
    ("물결 나올 때 올려 본 적 있나", "물음", [], "상관없음", "물결"),
    ("계단 수칙이 어디 적혀 있었지", "물음", [], "상관없음", "계단"),
    ("내가 다친 집이 어디어디였지", "물음", [], "다침", None),
    ("정전 때 뭐 했다가 다쳤더라", "물음", [], "다침", "정전"),
    ("게시판 2번이 원래 뭐였지", "물음", [], "상관없음", "게시판"),
    ("선반 얘기 나온 기록 있었나", "물음", [], "상관없음", "선반"),
    ("힌트", "힌트", [], None, None),
    ("모르겠다 알려줘", "힌트", [], None, None),
    ("이거 어떻게 푸는 거야", "힌트", [], None, None),
    ("힌트 좀", "힌트", [], None, None),
    ("도와줘 막혔어", "힌트", [], None, None),
    ("답이 뭐야", "힌트", [], None, None),
    ("뭘 해야 할지 모르겠음", "힌트", [], None, None),
    ("다음에 뭐 해야 돼", "힌트", [], None, None),
]

CHECK = [
    ("노크 없이 놓으면 꽃이 시든다", "추론", [], None, None),
    ("대답 들리는 동안엔 놓으면 안 되는 것 같다", "추론", [], None, None),
    ("208호가 먼저 두드릴 땐 같이 두드리면 다친다", "추론", ["208"], None, None),
    ("종이 넘기는 소리 날 때 내밀면 손 다침", "추론", [], None, None),
    ("매트만 안 밟으면 괜찮은 듯", "추론", [], None, None),
    ("문 위 등 꺼진 집은 걸러야 한다", "추론", [], None, None),
    ("호수 지워진 상자는 아무 데도 두면 안 됨", "추론", [], None, None),
    ("문턱에 상자가 먼저 있으면 올리지 말아야 한다", "추론", [], None, None),
    ("물에 뜬 건 주우면 다치겠지", "추론", [], None, None),
    ("노란 줄 있는 문턱은 안전하다", "추론", [], None, None),
    ("화물을 물에 내려놓으면 다친다", "추론", [], None, None),
    ("초록 등 낮게 달린 문으로 나가면 꽃 잃음", "추론", [], None, None),
    ("403호는 신발만 돌아가 있으면 놔도 된다", "추론", ["403"], None, None),
    ("201호 문 아래로 불빛이 샜다", "본 것", ["201"], None, None),
    ("방금 204호에서 안쪽이 따라 두드렸음", "본 것", ["204"], None, None),
    ("3층 게시판 글자가 긁혀 있었다", "본 것", [], None, None),
    ("305호 매트가 젖어 있음", "본 것", ["305"], None, None),
    ("복도 불이 갑자기 나갔다", "본 것", [], None, None),
    ("가운데 복도에 안내도에 없는 문이 하나 더 있었다", "본 것", [], None, None),
    ("408호 신발이 돌아가 있었다", "본 것", ["408"], None, None),
    ("5층 복도에 종이가 떠 있음", "본 것", [], None, None),
    ("502호 앞에 문턱이 두 개였다", "본 것", ["502"], None, None),
    ("물에 비친 내가 두 걸음 앞에 서 있었다", "본 것", [], None, None),
    ("벽에 빨간 줄이 두 개 그어져 있음", "본 것", [], None, None),
    ("내일은 2층 메모들부터 찍자", "할 일", [], None, None),
    ("202호는 불 꺼질 때까지 기다렸다 놓기", "할 일", ["202"], None, None),
    ("다음 출근 때 엘리베이터 안 게시문 찍을 것", "할 일", [], None, None),
    ("3층 가면 찢긴 종이 다 주워 보기", "할 일", [], None, None),
    ("내일 4층은 동쪽 복도부터 돌아야지", "할 일", [], None, None),
    ("506호는 물 빠질 때 다시 가 보자", "할 일", ["506"], None, None),
    ("6층 게시판 두 개 다 찍어 두기", "할 일", [], None, None),
    ("올라갈 때 계단에서 절대 안 돌아보기", "할 일", [], None, None),
    ("퇴근 전에 회수품 챙길 것", "할 일", [], None, None),
    ("2층에서 손목 차가워진 게 몇 호였지", "물음", [], "다침", None),
    ("불빛 얘기 적힌 게 어디 있었더라", "물음", [], "상관없음", "불빛"),
    ("202호에서 무사히 놓은 적 있었나", "물음", ["202"], "무사", None),
    ("05조 메모에 뭐라고 써 있었지", "물음", [], "상관없음", "05조"),
    ("등 깜빡일 때 놓아 본 적이 있었나", "물음", [], "상관없음", "등"),
    ("4층에서 뭐 하다 다쳤더라", "물음", [], "다침", None),
    ("문패 얘기 나온 기록이 뭐였지", "물음", [], "상관없음", "문패"),
    ("5층에서 안 다치고 올린 집이 어디였지", "물음", [], "무사", None),
    ("엘리베이터 수칙 어디서 봤지", "물음", [], "상관없음", "엘리베이터"),
    ("어제 찍은 게시판이 몇 장이었지", "물음", [], "상관없음", "게시판"),
    ("비친 모습 얘기는 누가 썼더라", "물음", [], "상관없음", None),
    ("힌트 줘", "힌트", [], None, None),
    ("이 층 뭐가 문제인지 모르겠다", "힌트", [], None, None),
    ("정답 알려줘", "힌트", [], None, None),
    ("한 번만 도와줘", "힌트", [], None, None),
    ("여기서 뭘 놓친 거지 알려 줘", "힌트", [], None, None),
    ("힌트 하나만 더", "힌트", [], None, None),
]


def ask(sentence):
    body = {
        "model": MODEL, "stream": False, "think": False, "format": SCHEMA,
        "options": {"temperature": 0, "num_predict": 120},
        "messages": [{"role": "system", "content": SYSTEM}, {"role": "user", "content": sentence}],
    }
    started = time.time()
    request = urllib.request.Request(URL, json.dumps(body).encode("utf-8"), {"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=120) as response:
        content = json.loads(response.read().decode("utf-8"))["message"]["content"]
    seconds = time.time() - started
    try:
        return json.loads(content), seconds
    except Exception:
        return {}, seconds


def clean_rooms(rooms):
    out = []
    for room in rooms or []:
        digits = "".join(ch for ch in str(room) if ch.isdigit())
        if len(digits) == 3:
            out.append(digits)
    return sorted(set(out))


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    which = sys.argv[1] if len(sys.argv) > 1 else "tune"
    cases = TUNE if which == "tune" else CHECK
    ask(cases[0][0])  # load the model before timing

    rows, times = [], []
    kind_right = rooms_right = 0
    asked = asked_result = asked_word_total = asked_word = 0
    by_kind = {k: [0, 0] for k in KINDS}
    for sentence, kind, rooms, result, word in cases:
        got, seconds = ask(sentence)
        times.append(seconds)
        ok_kind = got.get("kind") == kind
        ok_rooms = clean_rooms(got.get("rooms")) == sorted(rooms)
        kind_right += ok_kind
        rooms_right += ok_rooms
        by_kind[kind][0] += ok_kind
        by_kind[kind][1] += 1
        notes = []
        if not ok_kind:
            notes.append("종류 %s" % got.get("kind"))
        if not ok_rooms:
            notes.append("호실 %s" % got.get("rooms"))
        if kind == "물음" and ok_kind:
            asked += 1
            if got.get("result") == result:
                asked_result += 1
            else:
                notes.append("찾는 결과 %s (정답 %s)" % (got.get("result"), result))
            if word:
                asked_word_total += 1
                if any(word in k or k in word for k in got.get("keywords") or [] if k):
                    asked_word += 1
                else:
                    notes.append("낱말 %s (정답 %s)" % (got.get("keywords"), word))
        rows.append({"sentence": sentence, "want": kind, "got": got, "seconds": round(seconds, 2), "notes": notes})
        if notes:
            print("X [%s] %s  <-- %s" % (kind, sentence, ", ".join(notes)))

    times.sort()
    print()
    print("%s set, model %s" % (which, MODEL))
    print("종류: %d/%d" % (kind_right, len(cases)))
    for k in KINDS:
        print("  %s: %d/%d" % (k, by_kind[k][0], by_kind[k][1]))
    print("호실: %d/%d" % (rooms_right, len(cases)))
    print("물음으로 맞게 가린 것 가운데: 찾는 결과 %d/%d, 찾을 낱말 %d/%d" % (asked_result, asked, asked_word, asked_word_total))
    print("시간: 중앙값 %.2fs, 가장 긴 것 %.2fs" % (times[len(times) // 2], times[-1]))
    if len(sys.argv) > 2:
        with io.open(sys.argv[2], "w", encoding="utf-8", newline="\n") as f:
            json.dump({"set": which, "model": MODEL, "kind": kind_right, "total": len(cases), "cases": rows}, f, ensure_ascii=False, indent=1)


main()
