"""Synthétise les sons intégrés (aucun échantillon externe). usage: make_sounds.py assets/audio"""
import math, random, struct, sys, wave

RATE = 22050
random.seed(7)


def knock(freq, length=0.09, volume=0.6, noise=0.35):
    out, low = [], 0.0
    for i in range(int(RATE * length)):
        t = i / RATE
        low += 0.25 * (random.uniform(-1, 1) - low)
        body = math.sin(2 * math.pi * freq * t) + 0.4 * math.sin(2 * math.pi * freq * 2.7 * t)
        out.append(volume * (body * math.exp(-t * 55) * 0.6 + low * noise * 3 * math.exp(-t * 120)))
    return out


def tone(freq, length, volume=0.3):
    count = int(RATE * length)
    return [volume * min(1, i / 200) * math.exp(-4 * i / count) *
            (math.sin(2 * math.pi * freq * i / RATE) + 0.25 * math.sin(4 * math.pi * freq * i / RATE))
            for i in range(count)]


def mix(*parts):
    total = [0.0] * max(int(RATE * at) + len(s) for at, s in parts)
    for at, samples in parts:
        for i, value in enumerate(samples):
            total[int(RATE * at) + i] += value
    return total


SOUNDS = {
    "move-self": knock(230),
    "capture": mix((0, knock(330, volume=0.7, noise=0.7)), (0.035, knock(190, volume=0.6))),
    "castle": mix((0, knock(230)), (0.11, knock(205))),
    "move-check": mix((0, knock(260)), (0.02, tone(740, 0.22, 0.25))),
    "promote": mix((0, knock(230)), (0.03, tone(523, 0.2)), (0.12, tone(784, 0.3))),
    "game-start": mix((0, tone(392, 0.25)), (0.12, tone(587, 0.4))),
    "game-end": mix((0, tone(587, 0.3)), (0.15, tone(494, 0.3)), (0.3, tone(392, 0.6))),
    "notify": mix((0, tone(311, 0.18, 0.28)), (0.09, tone(247, 0.25, 0.28))),
}
for name, samples in SOUNDS.items():
    with wave.open(f"{sys.argv[1]}/{name}.wav", "wb") as f:
        f.setparams((1, 2, RATE, 0, "NONE", ""))
        f.writeframes(b"".join(struct.pack("<h", int(32000 * max(-1, min(1, s)))) for s in samples))
