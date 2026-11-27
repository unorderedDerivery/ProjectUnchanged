# Floor 10's work lamps: the ballast hum of a halogen lamp on a site cable. Two seconds that loop without a seam
# (every part is a whole number of cycles in two seconds), soft. Writes wav/SW_LampHum.wav; import it with
#   set UNCHANGED_AUDIO_ONLY=SW_LampHum and run import_audio.py in the editor commandlet
import math
import random

from make_audio import RATE, save

SECONDS = 2.0


def main():
    random.seed(10)
    out = []
    for i in range(int(SECONDS * RATE)):
        t = i / RATE
        # mains hum: 120 Hz with its overtones, and a thin buzz at 240 and 360
        v = (0.55 * math.sin(2 * math.pi * 120 * t)
             + 0.22 * math.sin(2 * math.pi * 240 * t + 0.4)
             + 0.10 * math.sin(2 * math.pi * 360 * t + 1.1)
             + 0.05 * math.sin(2 * math.pi * 600 * t + 2.0))
        # the buzz breathes a little, twice a loop
        v *= 0.85 + 0.15 * math.sin(2 * math.pi * 1.0 * t)
        out.append(v + random.uniform(-1, 1) * 0.02)
    save("SW_LampHum", out, 0.35)


if __name__ == "__main__":
    main()
