# Joins the clips Tools/Record-PlayVideo.ps1 recorded into one 1080p video, Build/아스트라_UI_플레이영상.mp4, with a title
# card before each part and chapter marks. Prints where each part begins and writes Build/play_video/chapters.json,
# for the notes that go with the video (Docs/기획/아스트라_UI_플레이영상_설명.md). A clip that is missing is left out.
import json
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "Build"
WORK = BUILD / "play_video"
OUT = BUILD / "아스트라_UI_플레이영상.mp4"
CARD_SECONDS = 3.0

# clip name, card title, card line under it, playback speed
PARTS = [
    ("astra-save", "1. 타이틀과 이어 하기", "타이틀 종이 · 근무 메뉴 · 날이 바뀌는 검은 화면", 1.0),
    ("astra-clear", "2. 2~6층 진행 (1~10일차, 엔딩까지)", "수칙대로 배송 · 기록 읽고 찍기 · 태블릿 · 수첩 추론과 판정", 1.0),
    ("astra-lamps", "3. 4층: 등이 다 꺼지면", "실제 속도 · 30초마다 하나 · 다 꺼진 뒤 다치는 장면", 1.0),
    ("astra-shelter", "4. 5층: 복도 한가운데에서 물결 피하기", "물이 모이면 막다른 복도로", 1.0),
    ("astra-surgehit", "4-2. 5층: 물결을 피하지 않으면", "복도 한가운데에 서 있다가 물결에 맞는 장면", 1.0),
    ("astra-mirror6", "5. 6층: 물에 비치는 것과 비치지 않는 것", "반사 확인용 화면", 1.0),
    ("astra-alleys", "6. 10일차 → 11일차, 7·8층", "현관으로 나가 다음 날 · 계단으로 7층까지 · 골목 층 배송 · 수첩", 1.0),
    ("astra-alleys-break", "6-2. 8층: 초록 불 밑을 그냥 지나가면", "일부러 어긴 판 · 꽃 한 송이가 지고 · 수첩이 그 일로 판정", 1.0),
    ("astra-floor9", "7. 13일차 → 14일차, 9층", "현관으로 나가 다음 날 · 엘리베이터 · 예절 수칙과 배송 사진 · 수첩", 1.0),
    ("astra-floor9-break", "7-2. 9층: 사진을 찍지 않고 떠나면", "일부러 어긴 판 · 꽃 한 송이가 지고 · 수첩이 그 일로 판정", 1.0),
    ("astra-fail", "8. 꽃이 다 지면", "한 송이씩 지고, 다 지면 그날 아침으로 돌아감", 1.0),
    ("astra-tablet", "9. 태블릿 화면 모음", "업무 · 기록(고르기·끌어 옮기기·같이 보기) · 수첩 · 수칙집 · 조작", 1.0),
    ("astra-reader", "10. 기록을 읽는 화면", "쪽지 · 게시문 · 찢긴 종이 (0.5배속)", 0.5),
    ("astra-hints", "11. 힌트 창", "경고 · 막힌 곳 목록 · 한 단계씩 (0.5배속)", 0.5),
    ("astra-settings", "12. 설정 창", "소리 · 밝기 · 마우스 · 창 · 수첩 모델 (0.5배속)", 0.5),
    ("astra-ending", "13. 마지막 날과 엔딩", "1층 게시판 · 책 · 회사 명단 · 나가는 문", 1.0),
]


def run(args, cwd=None):
    done = subprocess.run(args, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if done.returncode != 0:
        sys.exit("failed: " + " ".join(str(a) for a in args) + "\n" + done.stderr[-3000:])
    return done.stdout


def duration(path):
    return float(run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(path)]).strip())


COMMON = ["-threads", "8", "-c:v", "libx264", "-preset", "medium", "-crf", "21", "-pix_fmt", "yuv420p", "-r", "30",
          "-c:a", "aac", "-b:a", "160k", "-ar", "48000", "-ac", "2", "-video_track_timescale", "30000"]


def main():
    WORK.mkdir(exist_ok=True)
    shutil.copy(r"C:\Windows\Fonts\malgunbd.ttf", WORK / "bold.ttf")
    shutil.copy(r"C:\Windows\Fonts\malgun.ttf", WORK / "regular.ttf")

    pieces = []
    chapters = []
    clock = 0.0
    for index, (name, title, under, speed) in enumerate(PARTS, 1):
        clip = BUILD / f"clip-{name}.mp4"
        if not clip.exists():
            print(f"skipped (no clip): {name}")
            continue

        card = WORK / f"card_{index:02d}.mp4"
        (WORK / f"title_{index:02d}.txt").write_text(title, encoding="utf-8")
        (WORK / f"under_{index:02d}.txt").write_text(under, encoding="utf-8")
        text = (f"drawtext=fontfile=bold.ttf:textfile=title_{index:02d}.txt:fontcolor=0xECEAE2:fontsize=64:x=(w-text_w)/2:y=h/2-90,"
                f"drawtext=fontfile=regular.ttf:textfile=under_{index:02d}.txt:fontcolor=0x8D9690:fontsize=34:x=(w-text_w)/2:y=h/2+20")
        run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
             "-f", "lavfi", "-t", str(CARD_SECONDS), "-i", "color=c=0x0D100F:s=1920x1080:r=30",
             "-f", "lavfi", "-t", str(CARD_SECONDS), "-i", "anullsrc=r=48000:cl=stereo",
             "-vf", text, *COMMON, "-shortest", card.name], cwd=WORK)

        # by the clip's name, not its place: a part put in between does not hand the later ones another clip's picture
        part = WORK / f"part_{name}.mp4"
        video = "scale=1920:1080:flags=lanczos"
        audio = "aresample=48000"
        if speed != 1.0:
            video += f",setpts=PTS/{speed}"
            audio += f",atempo={speed}"
        if not part.exists() or part.stat().st_mtime < clip.stat().st_mtime:
            run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(clip),
                 "-vf", video, "-af", audio, *COMMON, part.name], cwd=WORK)

        chapters.append({"name": name, "title": title, "under": under, "speed": speed, "card": clock, "start": clock + duration(card)})
        clock += duration(card) + duration(part)
        chapters[-1]["end"] = clock
        pieces += [card.name, part.name]
        print(f"{name}: {chapters[-1]['start']:.1f} - {clock:.1f}", flush=True)

    (WORK / "list.txt").write_text("".join(f"file '{p}'\n" for p in pieces), encoding="utf-8")
    meta = ";FFMETADATA1\n"
    for chapter in chapters:
        meta += f"[CHAPTER]\nTIMEBASE=1/1000\nSTART={int(chapter['card'] * 1000)}\nEND={int(chapter['end'] * 1000)}\ntitle={chapter['title']}\n"
    (WORK / "chapters.txt").write_text(meta, encoding="utf-8")

    run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", "list.txt", "-i", "chapters.txt",
         "-map", "0", "-map_metadata", "1", "-c", "copy", "-movflags", "+faststart", str(OUT)], cwd=WORK)
    (WORK / "chapters.json").write_text(json.dumps(chapters, ensure_ascii=False, indent=1), encoding="utf-8")
    print(f"{OUT}  {OUT.stat().st_size / 1048576:.0f} MB  {duration(OUT):.1f}s")


main()
