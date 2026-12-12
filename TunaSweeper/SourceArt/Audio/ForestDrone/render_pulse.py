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
    rng = random.Random(4281)
    samples = []
    slow = fast = drift = 0.0
    high_pass = 1-exp(-tau*42/rate)
    for i in range(round(duration * rate)):
        t = i / rate
        noise = rng.uniform(-1, 1)
        fast += .51 * (noise-fast)
        slow += .085 * (fast-slow)
        # Capacitor snap and the lower housing thump precede the pitched bolt.
        click = (.66*(fast-slow)+.15*(noise-fast)) * exp(-t/.012)
        thump = sin(tau*(102*t + 1.95*(1-exp(-t/.014))))
        thump *= .41*exp(-t/.043)
        # Two decelerating partials move apart, then meet in the tail.
        q = max(0.0, t-.003)
        phase = tau*(284*q + 31.5*(1-exp(-q/.016)) + 28*(1-exp(-q/.067)))
        mod = .81*exp(-q/.021)*sin(phase*1.49)
        core = .70*sin(phase+mod) + .19*sin(phase*1.023 + 1.18)
        core *= (1-exp(-q/.0011))*exp(-q/.065)
        ring = .13*sin(tau*1512*q+.61*sin(phase))*exp(-q/.025)
        hiss = (fast-slow)*.26*exp(-q/.064)
        pulse = (1-exp(-t/.0007))*tanh(1.53*(click+thump+core+ring+hiss))
        drift += high_pass*(pulse-drift)
        samples.append(pulse-drift)

    # A quiet, dark early reflection and a shorter return keep repeated shots clear.
    dry = samples.copy()
    for seconds, gain in ((.0265, .20), (.047, -.115), (.079, .069), (.118, .036)):
        delay = round(seconds*rate)
        filtered = 0.0
        for i in range(delay, len(samples)):
            filtered += .29*(dry[i-delay]-filtered)
            samples[i] += gain*filtered
    gain = 10**(-3.4/20)*32767/max(map(abs, samples))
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
