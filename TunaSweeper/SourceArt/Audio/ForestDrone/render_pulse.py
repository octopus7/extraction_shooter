"""Render the drone's original analog-style pulse to mono 48 kHz PCM."""

from array import array
from math import exp, sin, tanh, tau
from pathlib import Path
import random
import sys
import wave


def render_pulse():
    rate = 48000
    duration = 0.36
    rng = random.Random(428)
    phase = 0.0
    noise_low = 0.0
    samples = []
    for i in range(round(duration * rate)):
        t = i / rate
        # A short metallic strike opens into a descending oscillator sweep.
        frequency = 184 + 1570 * exp(-t / 0.028) + 275 * exp(-t / 0.11)
        phase += tau * frequency / rate
        modulation = 1.6 * exp(-t / 0.047) * sin(phase * 1.43)
        tone = sin(phase + modulation) + 0.18 * sin(phase * 2.01)
        noise = rng.uniform(-1, 1)
        noise_low += 0.27 * (noise - noise_low)
        strike = 0.20 * (noise - noise_low) * exp(-t / 0.006)
        attack = 1 - exp(-t / 0.0012)
        samples.append(attack * tanh(tone * exp(-t / 0.055) + strike))

    # Two quiet reflections give the tail its short spring-like flutter.
    dry = samples.copy()
    for seconds, gain in ((0.039, 0.17), (0.066, -0.085)):
        delay = round(seconds * rate)
        for i in range(delay, len(samples)):
            samples[i] += gain * dry[i - delay]
    gain = 0.79 * 32767 / max(map(abs, samples))
    fade = round(0.012 * rate)
    pcm = array("h", (round(x * gain * min(1, (len(samples) - 1 - i) / fade))
                      for i, x in enumerate(samples)))
    if sys.byteorder != "little":
        pcm.byteswap()
    with wave.open(str(Path(__file__).with_name("S_ForestDrone_Pulse.wav")), "wb") as output:
        output.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        output.writeframes(pcm.tobytes())


if __name__ == "__main__":
    render_pulse()
