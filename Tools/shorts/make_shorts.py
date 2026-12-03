# Builds vertical dev-log shorts from Tools/shorts/episodes.json into Build/shorts (needs ffmpeg on PATH).
#   python Tools/shorts/make_shorts.py            all episodes
#   python Tools/shorts/make_shorts.py ep1 ep3    only these
# Without Build/shorts/epN.mp3 it makes a draft timed by estimate, with game sound only.
# With the mp3 it times every line to the voice and mixes the game sound underneath.

import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "Build", "shorts")
SOURCES = {"ep13": "../clip-ep13.mp4", "tour": "../clip-tour.mp4", "main": "../clip-v0.1.0.mp4", "notebook": "../clip-v0.1.0-shorts-notebook.mp4", "model": "../clip-v0.1.0-shorts-model.mp4", "map": "../clip-map.mp4", "notebook2": "../clip-notebook.mp4", "tour2": "../clip-tour2.mp4", "tourpages": "../clip-tourpages.mp4", "tourfloor4": "../clip-tourfloor4.mp4", "qawater2": "../clip-qawater2.mp4", "notebook3": "../clip-notebook3.mp4", "fix5": "../clip-fix-floor5.mp4", "fix6": "../clip-fix-floor6.mp4", "wave": "../clip-wave.mp4", "maze": "../clip-maze.mp4", "pad": "../clip-tablet.mp4", "map78": "../clip-map78.mp4", "floor9": "../clip-floor9-14.mp4", "notebook4": "../clip-notebook4.mp4", "steps": "../clip-steps.mp4", "lobby": "../clip-lobbytour.mp4", "f2": "../clip-floor2look.mp4", "f3": "../clip-floor3look.mp4", "f3before": "../clip-f3before.mp4", "stairs1129": "../clip-stairs1129.mp4", "floor3fin": "../clip-floor3fin.mp4", "tablet1129": "../clip-tablet1129.mp4", "ep19floors": "../clip-ep19-floors.mp4", "ep19maze": "../clip-ep19-maze.mp4", "ep19stairs": "../clip-ep19-stairs.mp4", "ep19built": "../clip-ep19-built.mp4", "ep20alleys": "../clip-ep20alleys.mp4", "ep20f9": "../clip-ep20f9.mp4", "ep20f10": "../clip-ep20f10.mp4"}

CHARS_PER_SECOND = 6.0
LINE_GAP_SECONDS = 0.35
GAME_VOLUME_UNDER_VOICE = 0.45
CAPTION_MAX_CHARS = 14
FPS = 30
# bigger than 1080p on purpose: uploads at this size keep more detail after the platform re-encodes them
WIDTH = 1440
HEIGHT = 2560


def run(args):
    subprocess.run(args, cwd=OUT, check=True, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)


def ffmpeg(*args):
    run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", *args])


def scene_filter(mode):
    # the composition sits above the captions; the bottom of a short is covered by the app's own buttons
    if mode == "crop":
        return f"crop=iw*0.3167:ih:iw*0.3417:0,scale={WIDTH}:{HEIGHT},setsar=1"
    # panel zooms into the notebook; its paper is bright, so the backdrop has to go much darker
    source = {"panel": "crop=iw*0.4479:ih*0.4167:iw*0.276:ih*0.3380,", "tablet": "crop=iw*0.4688:ih*0.5185:iw*0.2656:ih*0.2361,",
              # the pad-shaped tablet takes up most of the frame
              "pad": "crop=iw*0.72:ih*0.97:iw*0.14:ih*0.015,"}.get(mode, "")
    backdrop = -0.62 if mode in ("panel", "tablet", "pad") else -0.28
    return (source + f"split[a][b];[a]scale={WIDTH}:{HEIGHT}:force_original_aspect_ratio=increase,crop={WIDTH}:{HEIGHT},boxblur=32,eq=brightness={backdrop}[bg];"
            f"[b]scale={WIDTH}:-2[fg];[bg][fg]overlay=0:(H-h)/2-{HEIGHT * 260 // 1920},setsar=1")


def render_scene(scene, seconds, path):
    if scene["src"] == "card":
        ffmpeg("-f", "lavfi", "-i", f"color=c=0x0b0f0d:s={WIDTH}x{HEIGHT}:r={FPS}:d={seconds:.3f}",
               "-f", "lavfi", "-i", "anullsrc=r=48000:cl=stereo", "-t", f"{seconds:.3f}",
               "-c:v", "libx264", "-preset", "veryfast", "-crf", "14", "-pix_fmt", "yuv420p", "-c:a", "aac", path)
        return

    # short source windows hold their last frame
    video = f"{scene_filter(scene['mode'])},fps={FPS},tpad=stop_mode=clone:stop_duration=30"
    # "listen": the scene is about a quiet sound (footsteps). The building's hum is cut and what is left is raised
    sound = "highpass=f=200,volume=14dB," if scene.get("listen") else ""
    ffmpeg("-ss", str(scene["start"]), "-t", f"{seconds + 30:.3f}", "-i", SOURCES[scene["src"]],
           "-vf", video, "-af", sound + "aresample=48000,aformat=channel_layouts=stereo,apad", "-t", f"{seconds:.3f}",
           "-c:v", "libx264", "-preset", "veryfast", "-crf", "14", "-pix_fmt", "yuv420p", "-c:a", "aac", path)


def voice_length(mp3):
    out = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", mp3],
                         cwd=OUT, capture_output=True, text=True, check=True)
    return float(out.stdout.strip())


def voice_gaps(mp3):
    out = subprocess.run(["ffmpeg", "-hide_banner", "-i", mp3, "-af", "silencedetect=noise=-35dB:d=0.18", "-f", "null", "-"],
                         cwd=OUT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    starts = [float(v) for v in re.findall(r"silence_start: ([\d.]+)", out.stderr)]
    ends = [float(v) for v in re.findall(r"silence_end: ([\d.]+)", out.stderr)]
    return [(s + e) / 2 for s, e in zip(starts, ends)]


def voice_durations(mp3, lines):
    """Starts from each line's share of the characters, then snaps every boundary to the nearest pause in the voice."""
    total = voice_length(mp3)
    gaps = voice_gaps(mp3)
    weights = [len(line.replace(" ", "")) for line in lines]
    sum_weights = sum(weights)

    bounds = [0.0]
    used = 0
    for weight in weights[:-1]:
        used += weight
        expected = total * used / sum_weights
        near = min(gaps, key=lambda g: abs(g - expected)) if gaps else expected
        bounds.append(near if abs(near - expected) < 2.0 and near > bounds[-1] + 0.4 else expected)
    bounds.append(total + 0.5)
    return [b - a for a, b in zip(bounds, bounds[1:])]


def estimated_durations(lines):
    return [len(line.replace(" ", "")) / CHARS_PER_SECOND + LINE_GAP_SECONDS for line in lines]


def split_caption(line):
    """Short chunks at word boundaries, sentence ends first."""
    chunks = []
    for sentence in re.findall(r"[^.?!,]+[.?!,]?", line):
        current = ""
        for word in sentence.split():
            if current and len(current) + 1 + len(word) > CAPTION_MAX_CHARS:
                chunks.append(current)
                current = word
            else:
                current = f"{current} {word}".strip()
        if current:
            chunks.append(current)

    # a lone word is hard to read; pull it back onto the chunk before it
    merged = []
    for chunk in chunks:
        if merged and len(chunk) <= 5 and len(merged[-1]) + 1 + len(chunk) <= CAPTION_MAX_CHARS + 4:
            merged[-1] += " " + chunk
        else:
            merged.append(chunk)
    return [c.rstrip(",") for c in merged]


def ass_time(seconds):
    cs = int(round(seconds * 100))
    return f"{cs // 360000}:{cs // 6000 % 60:02}:{cs // 100 % 60:02}.{cs % 100:02}"


def write_ass(path, episode, number, scenes, durations):
    header = f"""[Script Info]
ScriptType: v4.00+
PlayResX: 1080
PlayResY: 1920
WrapStyle: 2

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Caption,Malgun Gothic,84,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,1,0,0,0,100,100,0,0,1,7,0,2,70,70,560,1
Style: Tag,Malgun Gothic,44,&H00A8D6C8,&H00FFFFFF,&H00000000,&H00000000,1,0,0,0,100,100,0,0,1,4,0,8,70,70,200,1
Style: Card,Consolas,72,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,1,0,0,0,100,100,0,0,1,3,0,5,70,70,0,1
Style: Fail,Consolas,72,&H005A5AE6,&H00FFFFFF,&H00000000,&H00000000,1,0,0,0,100,100,0,0,1,3,0,5,70,70,0,1
Style: Pass,Consolas,72,&H0078DC78,&H00FFFFFF,&H00000000,&H00000000,1,0,0,0,100,100,0,0,1,3,0,5,70,70,0,1
Style: Closing,Malgun Gothic,62,&H00FFFFFF,&H00FFFFFF,&H00000000,&H00000000,1,0,0,0,100,100,0,0,1,3,0,5,90,90,0,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
"""
    events = []
    total = sum(durations)
    events.append(f"Dialogue: 0,{ass_time(0)},{ass_time(total)},Tag,,0,0,0,,개발일지 #{number}  ·  ProjectUnchanged")

    at = 0.0
    for scene, seconds in zip(scenes, durations):
        if scene["src"] == "card":
            for i, text in enumerate(scene.get("card", [])):
                style = "Fail" if "FAIL" in text else "Pass" if ("SUCCESS" in text or "PASS" in text or "0 failed" in text) else "Card"
                y = 640 + i * 110
                events.append(f"Dialogue: 0,{ass_time(at)},{ass_time(at + seconds)},{style},,0,0,0,,{{\\pos(540,{y})}}{text}")

        if scene.get("closing"):
            body = scene["line"].replace(". ", ".\\N\\N").replace("내용이 있으면 ", "내용이 있으면\\N")
            events.append(f"Dialogue: 0,{ass_time(at)},{ass_time(at + seconds)},Closing,,0,0,0,,{{\\pos(540,880)}}{body}")
        else:
            chunks = split_caption(scene["line"])
            weights = [len(c.replace(" ", "")) for c in chunks]
            start = at
            for chunk, weight in zip(chunks, weights):
                length = seconds * weight / sum(weights)
                events.append(f"Dialogue: 0,{ass_time(start)},{ass_time(start + length)},Caption,,0,0,0,,{chunk}")
                start += length
        at += seconds

    with open(os.path.join(OUT, path), "w", encoding="utf-8-sig", newline="\n") as f:
        f.write(header + "\n".join(events) + "\n")


def build(episode, number, closing):
    name = episode["id"]
    scenes = episode["scenes"] + [{"src": "card", "closing": True, "line": closing}]
    lines = [s["line"] for s in scenes]
    mp3 = f"{name}.mp3"
    has_voice = os.path.exists(os.path.join(OUT, mp3))
    durations = voice_durations(mp3, lines) if has_voice else estimated_durations(lines)

    parts = []
    for i, (scene, seconds) in enumerate(zip(scenes, durations)):
        part = f"_{name}_{i:02}.mp4"
        render_scene(scene, seconds, part)
        parts.append(part)

    with open(os.path.join(OUT, f"_{name}.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.writelines(f"file '{p}'\n" for p in parts)
    ffmpeg("-f", "concat", "-safe", "0", "-i", f"_{name}.txt", "-c", "copy", f"_{name}_joined.mp4")

    write_ass(f"_{name}.ass", episode, number, scenes, durations)
    video = f"ass=_{name}.ass:fontsdir=C\\\\:/Windows/Fonts"
    target = f"{name}_final.mp4" if has_voice else f"{name}_draft.mp4"

    if has_voice:
        mix = f"[0:a]volume={GAME_VOLUME_UNDER_VOICE}[game];[1:a]aresample=48000[voice];[game][voice]amix=inputs=2:duration=first:normalize=0,alimiter=limit=0.95[a]"
        ffmpeg("-i", f"_{name}_joined.mp4", "-i", mp3, "-filter_complex", mix, "-vf", video, "-map", "0:v", "-map", "[a]",
               "-c:v", "libx264", "-preset", "medium", "-crf", "16", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", target)
    else:
        ffmpeg("-i", f"_{name}_joined.mp4", "-vf", video, "-c:v", "libx264", "-preset", "medium", "-crf", "16", "-pix_fmt", "yuv420p",
               "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", target)

    for part in parts + [f"_{name}.txt", f"_{name}_joined.mp4"]:
        os.remove(os.path.join(OUT, part))

    print(f"{target}  {sum(durations):.1f}s  {'timed to voice' if has_voice else 'estimated timing'}")


def write_scripts(data):
    with open(os.path.join(OUT, "대본.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# 쇼츠 대본\n\n일레븐랩스에 편별로 붙여넣고 `ep1.mp3` 이름으로 이 폴더에 저장한다. 한 줄이 장면 하나다. 줄 사이 쉼이 있으면 장면이 더 정확히 맞는다.\n")
        for episode in data["episodes"]:
            f.write(f"\n## {episode['id']} — {episode['title']}\n\n")
            for scene in episode["scenes"]:
                f.write(scene["line"] + "\n\n")
            f.write(data["closing"] + "\n")


def main():
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "episodes.json"), encoding="utf-8") as f:
        data = json.load(f)
    write_scripts(data)

    wanted = sys.argv[1:]
    for number, episode in enumerate(data["episodes"], 1):
        if not wanted or episode["id"] in wanted:
            try:
                build(episode, number, data["closing"])
            except subprocess.CalledProcessError as error:
                sys.exit(f"{episode['id']}: {error.stderr.decode('utf-8', 'replace')[-600:]}")


if __name__ == "__main__":
    main()
