"""Offline source-audio synthesis, not an Unreal asset generator. Requires NumPy.

Creates an original short shallow-water footstep from pressure, turbulent spray,
and damped bubble resonances. No recordings or third-party samples are used.
"""
from pathlib import Path
import hashlib
import json
import wave
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "TunaSweeper/SourceArt/Audio/ShallowPuddle"
RATE = 48000
DURATION = 0.42
TAU = 2 * np.pi


def band_noise(length, rng, low, high):
    # Pad before filtering so the event's tail cannot wrap to its onset.
    size = length + 8192
    freq = np.fft.rfftfreq(size, 1 / RATE)
    response = freq ** 2 / (freq ** 2 + low ** 2)
    response /= np.sqrt(1 + (freq / high) ** 8)
    noise = np.fft.irfft(np.fft.rfft(rng.normal(size=size)) * response, n=size)
    noise = noise[4096:4096 + length]
    return noise / np.sqrt(np.mean(noise * noise))


def render():
    rng = np.random.default_rng(121240)
    count = round(DURATION * RATE)
    t = np.arange(count) / RATE

    def burst(onset, rise, decay):
        local = np.maximum(t-onset, 0)
        return (1 - np.exp(-local/rise)) * np.exp(-local/decay)

    # A descending heel thud transfers weight to a second, quieter toe slap.
    sole = np.sin(TAU*(83*t + 2.1*(1-np.exp(-t/.023))))
    x = .54*sole*burst(0,.003,.037)
    x += .29*band_noise(count,rng,72,465)*burst(.011,.003,.042)
    x += .18*band_noise(count,rng,113,760)*burst(.083,.005,.049)
    # Two edges of the displaced sheet, followed by the returning wash.
    sheet = band_noise(count,rng,350,3450)
    spray = band_noise(count,rng,1600,8200)
    x += sheet*(.36*burst(.007,.002,.033) + .20*burst(.032,.006,.040))
    x += spray*(.18*burst(.015,.004,.026) + .08*burst(.079,.003,.032))
    x += .15*band_noise(count,rng,210,1550)*burst(.097,.014,.054)

    # Air pockets chirp upward as they collapse. Small droplets arrive later,
    # with individual impact times so the spray never becomes a steady hiss.
    for onset, spread, amount, low, high, level in [
        (.014,.064,21,340,1570,.175), (.072,.075,16,480,2200,.117),
        (.128,.158,26,720,4250,.065), (.252,.085,7,950,3820,.029)
    ]:
        for _ in range(amount):
            start = round((onset+spread*rng.random())*RATE)
            q = t[:min(round(.075*RATE),count-start)]
            hz = np.exp(rng.uniform(np.log(low),np.log(high)))
            life = rng.uniform(.006,.013)*np.sqrt(750/hz)
            phase = TAU*hz*(q+rng.uniform(.08,.25)*q*q/(q+life))
            env = (1-np.exp(-q/.00045))*np.exp(-q/life)
            splash = np.sin(phase) + .25*rng.standard_normal(len(q))
            x[start:start+len(q)] += level*rng.uniform(.45,1)*splash*env
    x = np.tanh(1.42*x)
    # Remove subsonic drift after mixing, then fade both ends before PCM export.
    padded = np.pad(x, (4096, 4096))
    freq = np.fft.rfftfreq(len(padded), 1 / RATE)
    response = freq ** 2 / (freq ** 2 + 45 ** 2)
    x = np.fft.irfft(np.fft.rfft(padded) * response, n=len(padded))[4096:-4096]
    fade_in, fade_out = round(0.002 * RATE), round(0.055 * RATE)
    x[:fade_in] *= np.sin(np.linspace(0, np.pi / 2, fade_in)) ** 2
    x[-fade_out:] *= np.cos(np.linspace(0, np.pi / 2, fade_out)) ** 2
    x *= 10 ** (-8.5 / 20) / np.max(np.abs(x))
    x[0] = x[-1] = 0
    pcm = np.rint(x * 8388607 + rng.random(count) - rng.random(count)).astype(np.int32)
    pcm[0] = pcm[-1] = 0
    packed = np.column_stack((pcm & 255, (pcm >> 8) & 255, (pcm >> 16) & 255)).astype(np.uint8)
    OUT.mkdir(parents=True, exist_ok=True)
    target = OUT / "SW_ShallowPuddle_Footstep.wav"
    with wave.open(str(target), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(3)
        wav.setframerate(RATE)
        wav.writeframes(packed.tobytes())
    print(target)
    validate()


def validate():
    target = OUT / "SW_ShallowPuddle_Footstep.wav"
    with wave.open(str(target), "rb") as wav:
        assert (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) == (1, 3, RATE)
        count = wav.getnframes()
        assert count == round(DURATION * RATE)
        b = np.frombuffer(wav.readframes(count), dtype=np.uint8).reshape(-1, 3)
    pcm = b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8) | (b[:, 2].astype(np.int32) << 16)
    pcm[pcm >= 8388608] -= 16777216
    x = pcm.astype(np.float64) / 8388608
    peak = np.max(np.abs(x))
    rms = np.sqrt(np.mean(x * x))
    true_peak = np.max(np.abs(np.fft.irfft(np.fft.rfft(x), n=4 * count) * 4))
    assert peak < 10 ** (-3.9 / 20), "Insufficient sample headroom"
    assert true_peak < 10 ** (-2.5 / 20), "Insufficient reconstructed-peak headroom"
    assert -32 < 20 * np.log10(rms) < -13, "Unexpected silent or over-loud source"
    assert abs(x.mean()) < 0.0005, "DC offset"
    assert x[0] == x[-1] == 0, "Click-free endpoint requirement"
    assert np.max(np.abs(x[-480:])) < 0.001, "Tail does not decay to silence"
    report = dict(passed=True, file=target.name, duration_seconds=DURATION,
                  sample_rate=RATE, channels=1, bits_per_sample=24, looping=False,
                  peak_dbfs=float(20 * np.log10(peak)), rms_dbfs=float(20 * np.log10(rms)),
                  estimated_true_peak_dbfs_4x=float(20 * np.log10(true_peak)),
                  clipped_samples=int(np.sum(np.abs(pcm) >= 8388607)),
                  dc_offset=float(abs(x.mean())), sha256=hashlib.sha256(target.read_bytes()).hexdigest(),
                  provenance="Original deterministic synthesis; no sampled recordings.",
                  validation="Signal/file checks only; not a human listening acceptance test.")
    (OUT / "audio_qa.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    import sys
    validate() if "--verify" in sys.argv else render()
