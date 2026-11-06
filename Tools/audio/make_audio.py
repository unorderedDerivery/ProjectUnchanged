# Synthesizes the v0.1 placeholder sounds with the standard library only, so there is no licence to track.
# Usage: python Tools/audio/make_audio.py   (writes Tools/audio/wav/*.wav, then run import_audio.py in the editor)

import math
import os
import random
import struct
import wave

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wav")


def silence(seconds):
    return [0.0] * int(seconds * RATE)


def mix(base, other, at=0.0, gain=1.0):
    start = int(at * RATE)
    if start + len(other) > len(base):
        base.extend([0.0] * (start + len(other) - len(base)))
    for i, v in enumerate(other):
        base[start + i] += v * gain
    return base


def tone(freq, seconds, decay=6.0, slide=0.0):
    out = []
    phase = 0.0
    for i in range(int(seconds * RATE)):
        t = i / RATE
        phase += 2 * math.pi * (freq + slide * t) / RATE
        out.append(math.sin(phase) * math.exp(-decay * t))
    return out


def noise(seconds, decay=20.0, smooth=0.0):
    out = []
    last = 0.0
    for i in range(int(seconds * RATE)):
        last = last * smooth + random.uniform(-1, 1) * (1 - smooth)
        out.append(last * math.exp(-decay * i / RATE))
    return out


def knock(pitch=1.0):
    out = tone(120 * pitch, 0.18, 28)
    mix(out, tone(260 * pitch, 0.08, 50), 0, 0.5)
    mix(out, noise(0.03, 120, 0.6), 0, 0.5)
    return out


def lowpass(samples, smooth):
    out = []
    last = 0.0
    for v in samples:
        last = last * smooth + v * (1 - smooth)
        out.append(last)
    return out


def drone(seconds, base, wobble=0.15):
    out = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        v = math.sin(2 * math.pi * base * t) + 0.5 * math.sin(2 * math.pi * base * 2.01 * t)
        v *= 0.7 + 0.3 * math.sin(2 * math.pi * wobble * t)
        out.append(v)
    return out


def fade(samples, seconds_in, seconds_out):
    n_in = max(1, int(seconds_in * RATE))
    n_out = max(1, int(seconds_out * RATE))
    for i in range(min(n_in, len(samples))):
        samples[i] *= i / n_in
    for i in range(min(n_out, len(samples))):
        samples[-1 - i] *= i / n_out
    return samples


def save(name, samples, peak=0.85):
    top = max(abs(v) for v in samples) or 1.0
    os.makedirs(OUT, exist_ok=True)
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(b"".join(struct.pack("<h", int(v / top * peak * 32767)) for v in samples))


def main():
    random.seed(7)

    save("SW_Knock", knock())

    # two muffled knocks, repeating until the game stops it; the sound stopping is the information
    reply = silence(5.0)
    for at in (0.2, 0.55, 1.5, 1.85, 2.8, 3.15, 4.1, 4.45):
        mix(reply, lowpass(knock(0.8), 0.8), at)
    save("SW_Reply", reply, 0.7)

    delivered = lowpass(noise(0.22, 18, 0.9), 0.3)
    mix(delivered, tone(90, 0.2, 24), 0, 0.8)
    save("SW_Delivered", delivered, 0.6)

    pickup = noise(0.25, 16, 0.7)
    mix(pickup, noise(0.18, 22, 0.7), 0.16, 0.8)
    save("SW_Pickup", pickup, 0.5)

    shutter = noise(0.03, 100, 0.1)
    mix(shutter, noise(0.04, 90, 0.2), 0.09, 0.8)
    mix(shutter, tone(1800, 0.02, 200), 0.0, 0.3)
    save("SW_Shutter", shutter, 0.6)

    harm = drone(1.6, 55, 3.0)
    harm = [v * math.exp(-1.8 * i / RATE) for i, v in enumerate(harm)]
    mix(harm, noise(0.5, 6, 0.3), 0, 1.3)
    mix(harm, tone(880, 1.0, 5, -500), 0, 0.5)
    mix(harm, tone(932, 1.0, 5, -520), 0, 0.5)
    save("SW_Harm", harm, 0.95)

    failed = drone(4.0, 41, 0.5)
    failed = [v * math.exp(-0.9 * i / RATE) for i, v in enumerate(failed)]
    mix(failed, lowpass(noise(1.2, 3, 0.7), 0.5), 0, 0.9)
    save("SW_Failed", failed, 0.95)

    ding = tone(1046, 1.0, 5)
    mix(ding, tone(784, 1.2, 4), 0.28)
    save("SW_Elevator", ding, 0.45)

    door = lowpass(noise(0.4, 10, 0.8), 0.4)
    mix(door, tone(70, 0.5, 9), 0.25, 1.2)
    save("SW_DayEnd", door, 0.7)

    book = fade(drone(6.0, 49, 0.4), 0.3, 2.5)
    mix(book, fade(tone(392, 6.0, 0.4), 1.5, 2.0), 0, 0.25)
    mix(book, fade(tone(415, 6.0, 0.4), 1.5, 2.0), 0, 0.25)
    save("SW_BookAppear", book, 0.9)

    save("SW_BookPick", lowpass(noise(0.3, 12, 0.8), 0.2), 0.5)

    # a tiny loop: seam is hidden by an exact number of wobble cycles
    ambience = drone(8.0, 50, 0.25)
    mix(ambience, drone(8.0, 100, 0.5), 0, 0.15)
    save("SW_Ambience", [v + random.uniform(-0.02, 0.02) for v in ambience], 0.22)


if __name__ == "__main__":
    main()
