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

    # added after the others so the earlier sounds keep the same random sequence
    # pages turned slowly behind a door, about as long as the reading lasts in game
    # bright, dry paper: a quick crinkle, the sheet sliding, a soft snap as it lands. Nothing low, so it never reads as a knock
    def highpass(samples, amount):
        out, last_in, last_out = [], 0.0, 0.0
        for v in samples:
            last_out = amount * (last_out + v - last_in)
            last_in = v
            out.append(last_out)
        return out
    pages = silence(6.0)
    for at in (0.3, 1.6, 2.7, 4.1, 5.2):
        flip = highpass(noise(0.28, 7, 0.0), 0.9)
        for k in range(6):
            mix(flip, highpass(noise(0.02, 90, 0.0), 0.95), 0.02 + k * 0.035 + random.uniform(0, 0.01), 0.8)
        mix(flip, highpass(noise(0.05, 45, 0.0), 0.85), 0.26, 0.9)
        mix(pages, flip, at + random.uniform(-0.1, 0.1))
    save("SW_PageTurn", pages, 0.5)

    # a relay clicks and the hum of the lights drops away
    lights_out = noise(0.02, 150, 0.1)
    mix(lights_out, tone(60, 0.6, 6, -40), 0.0, 0.8)
    mix(lights_out, tone(120, 0.4, 9, -80), 0.0, 0.4)
    save("SW_LightsOut", lights_out, 0.6)

    # floor 4. footsteps on concrete a beat behind the player's; loops for as long as the stairs follow
    follow = silence(4.4)
    for k in range(8):
        step = lowpass(noise(0.09, 45, 0.5), 0.55)
        mix(step, tone(85, 0.12, 30), 0, 0.6)
        mix(follow, step, 0.2 + k * 0.55 + random.uniform(-0.03, 0.03), 0.8 if k % 2 else 1.0)
    save("SW_Follow", follow, 0.5)

    # rubber soles dragged half a turn on a hard floor
    shoes = lowpass(noise(0.35, 7, 0.75), 0.5)
    mix(shoes, lowpass(noise(0.12, 25, 0.6), 0.4), 0.25, 0.7)
    save("SW_Shoes", shoes, 0.45)

    # the panel refuses: a dry buzz
    buzz = []
    for i in range(int(0.45 * RATE)):
        t = i / RATE
        buzz.append((1.0 if math.sin(2 * math.pi * 110 * t) > 0 else -1.0) * 0.5 * math.exp(-2.0 * t))
    save("SW_ElevatorOut", lowpass(buzz, 0.6), 0.4)

    # floor 4. one fluorescent tube giving up: the starter ticks, the glass pings, its hum falls away
    lamp = noise(0.012, 200, 0.05)
    mix(lamp, tone(1900, 0.18, 40), 0.004, 0.35)
    mix(lamp, tone(3100, 0.09, 70), 0.004, 0.2)
    mix(lamp, tone(100, 0.5, 7, -50), 0.01, 0.6)
    save("SW_LampOut", lamp, 0.55)

    # floor 4, lamps out. a latch lets go, then a hinge that nobody oils turns slowly, then the door rests against its stop
    creak = knock(0.8)
    hinge = []
    phase = 0.0
    seconds = 1.3
    for i in range(int(seconds * RATE)):
        t = i / RATE
        # the pitch climbs and catches: a hinge moves in small jumps
        freq = 240 + 170 * t + 25 * math.sin(2 * math.pi * 7 * t)
        phase += 2 * math.pi * freq / RATE
        rough = 0.55 + 0.45 * (1.0 if math.sin(2 * math.pi * 31 * t) > -0.3 else 0.0)
        swell = math.sin(math.pi * t / seconds) ** 0.6
        hinge.append((math.sin(phase) + 0.4 * math.sin(2.7 * phase)) * rough * swell)
    mix(creak, lowpass(hinge, 0.35), 0.16, 0.5)
    mix(creak, lowpass(noise(0.12, 30, 0.7), 0.6), 1.5, 0.9)
    mix(creak, tone(70, 0.2, 22), 1.5, 0.8)
    save("SW_DoorCreak", creak, 0.6)

    # the stair doors unlock: a heavy bolt drawn back somewhere in the wall, then the same again further off, twice
    unlock = silence(1.9)
    for at, gain, muffle in ((0.0, 1.0, 0.45), (0.55, 0.55, 0.75), (1.0, 0.3, 0.88)):
        bolt = noise(0.05, 60, 0.3)
        mix(bolt, tone(140, 0.25, 16), 0.0, 1.0)
        mix(bolt, tone(420, 0.1, 40), 0.0, 0.4)
        mix(bolt, noise(0.03, 90, 0.2), 0.11, 0.7)
        mix(bolt, tone(95, 0.3, 12), 0.11, 0.9)
        mix(unlock, lowpass(bolt, muffle), at, gain)
    save("SW_StairUnlock", unlock, 0.75)

    # a stair door pushed open by hand: the bar gives, the leaf swings on a dry hinge, and it rests
    push = noise(0.04, 70, 0.3)
    mix(push, tone(180, 0.12, 30), 0.0, 0.8)
    swing = []
    phase = 0.0
    seconds = 0.5
    for i in range(int(seconds * RATE)):
        t = i / RATE
        freq = 150 + 90 * t + 10 * math.sin(2 * math.pi * 9 * t)
        phase += 2 * math.pi * freq / RATE
        swing.append((math.sin(phase) + 0.3 * math.sin(3.1 * phase)) * math.sin(math.pi * t / seconds) ** 0.8)
    mix(push, lowpass(swing, 0.6), 0.05, 0.22)
    mix(push, lowpass(noise(0.5, 6, 0.9), 0.7), 0.05, 0.5)
    mix(push, tone(75, 0.18, 24), 0.55, 0.6)
    mix(push, lowpass(noise(0.06, 40, 0.7), 0.6), 0.55, 0.5)
    save("SW_StairDoor", push, 0.55)

    # floor 4, lamps out. what is left when the building's own hum stops: a low beat and something breathing far down the corridor.
    # every frequency fits the loop a whole number of times, so the join makes no click
    seconds = 8.0
    dread = []
    last = 0.0
    for i in range(int(seconds * RATE)):
        t = i / RATE
        low = math.sin(2 * math.pi * 36.0 * t) + 0.6 * math.sin(2 * math.pi * 37.5 * t) + 0.3 * math.sin(2 * math.pi * 54.0 * t)
        breath = max(0.0, math.sin(2 * math.pi * 0.25 * t)) ** 2
        last = last * 0.985 + random.uniform(-1, 1) * 0.015
        dread.append(low * (0.75 + 0.25 * math.sin(2 * math.pi * 0.125 * t)) + last * 9.0 * breath)
    save("SW_Dread", dread, 0.5)

    # floor 5. one slosh of water: filtered noise that swells and falls, with a low body under it
    def slosh(seconds, body=1.0):
        out = []
        last = 0.0
        slow = 0.0
        for i in range(int(seconds * RATE)):
            t = i / seconds / RATE
            last = last * 0.93 + random.uniform(-1, 1) * 0.07
            slow = slow * 0.995 + random.uniform(-1, 1) * 0.005
            swell = math.sin(math.pi * t) ** 1.5 * (1.0 - 0.5 * t)
            out.append((last + slow * 6.0 * body) * swell)
        return out

    # water lapping at the foot of a door: three small waves, each a little weaker
    lap = silence(1.7)
    for k, (at, gain) in enumerate(((0.0, 1.0), (0.55, 0.7), (1.05, 0.45))):
        mix(lap, slosh(0.5, 0.6), at, gain)
    save("SW_Lap", lap, 0.4)

    # the ripples have stopped: one drop into still water, a short falling note with a ring after it
    drip = silence(0.7)
    mix(drip, tone(1250.0, 0.12, 30.0, -500.0), 0.0, 1.0)
    mix(drip, tone(820.0, 0.5, 9.0, 60.0), 0.05, 0.5)
    save("SW_Drip", drip, 0.5)

    # the player's own steps through ankle-deep water; four steps that loop
    seconds = 2.4
    wade = silence(seconds)
    for k in range(4):
        step = slosh(0.42)
        mix(step, lowpass(noise(0.08, 40, 0.3), 0.3), 0.02, 0.35)
        mix(wade, step, 0.05 + k * 0.6, 1.0 if k % 2 else 0.85)
    save("SW_Wade", wade[:int(seconds * RATE)], 0.42)

    # the whole floor's water starting to rise or fall: a long, low movement with no source
    shift = slosh(2.6, 2.2)
    save("SW_WaterShift", lowpass(shift, 0.9), 0.45)

    # floor 5, before a swell: the corridor's water running back to one end. A hiss that grows and thins as the water
    # gets shallower, over a low pull that rises with it; it stops short, and the swell's own sound starts there
    seconds = 5.1
    gather = []
    last = 0.0
    slow = 0.0
    for i in range(int(seconds * RATE)):
        t = i / seconds / RATE
        keep = 0.9 - 0.45 * t
        last = last * keep + random.uniform(-1, 1) * (1 - keep)
        slow = slow * 0.996 + random.uniform(-1, 1) * 0.004
        gather.append((last * (0.25 + 0.75 * t) + slow * 5.0) * t ** 1.6)
    save("SW_SurgeGather", fade(gather, 0.05, 0.12), 0.5)

    # the swell itself: it breaks at once, rolls the length of the corridor and dies away behind
    seconds = 7.0
    surge = []
    last = 0.0
    slow = 0.0
    for i in range(int(seconds * RATE)):
        t = i / seconds / RATE
        last = last * 0.86 + random.uniform(-1, 1) * 0.14
        slow = slow * 0.994 + random.uniform(-1, 1) * 0.006
        swell = min(1.0, t / 0.04) * (1.0 - t) ** 1.3
        roll = 0.8 + 0.2 * math.sin(2 * math.pi * 1.7 * t * seconds)
        surge.append((last * 0.8 + slow * 9.0) * swell * roll)
    for k in range(5):
        mix(surge, slosh(0.9, 1.4), 0.5 + k * 1.1, 0.5 - k * 0.08)
    save("SW_Surge", fade(surge[:int(seconds * RATE)], 0.02, 0.6), 0.7)

    steps()


def steps():
    """The worker's own footsteps (Docs/기획/발소리_수칙_설계.html). Stand-ins until the recorded ones come.
    `python -c "import make_audio; make_audio.steps()"` writes only these two and leaves the other files as they are."""
    # a work shoe on a hard corridor floor: heel knock, then the sole
    step = tone(95, 0.11, 34)
    mix(step, lowpass(noise(0.05, 70, 0.3), 0.35), 0.0, 0.55)
    mix(step, lowpass(noise(0.07, 45, 0.5), 0.6), 0.045, 0.3)
    save("SW_Step", fade(step, 0.001, 0.02), 0.5)

    # the same stride into dry grass: no knock at all, a brittle crush that takes its time, and a few stalks snapping
    grass = [0.0] * int(0.34 * RATE)
    crush = noise(0.3, 9, 0.15)
    for i in range(len(crush)):
        t = i / RATE
        crush[i] *= min(1.0, t / 0.03)
    mix(grass, crush, 0.0, 0.8)
    for _ in range(9):
        mix(grass, noise(0.012, 260, 0.05), random.uniform(0.02, 0.24), random.uniform(0.4, 0.9))
    # thin it: grass has no body
    thin = []
    last = 0.0
    for v in grass:
        last = last * 0.82 + v * 0.18
        thin.append(v - last)
    save("SW_StepGrass", fade(thin, 0.002, 0.06), 0.55)


if __name__ == "__main__":
    main()
