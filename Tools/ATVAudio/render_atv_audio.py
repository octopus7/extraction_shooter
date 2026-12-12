"""Deterministic offline gasoline ATV sound design. Requires Python 3.10+ and NumPy.

This is source-audio tooling, not an Unreal Editor asset generator. It neither
launches Unreal nor imports assets. See SourceArt/Audio/ATV for playback notes.
"""
from pathlib import Path
import json
import struct
import wave

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "TunaSweeper/SourceArt/Audio/ATV"
SR = 48000
TAU = 2 * np.pi


def rms(x):
    return np.sqrt(np.mean(x * x))


def shaped_noise(n, seed, low, high):
    """FFT filtering makes the noise periodic across the whole buffer."""
    rng = np.random.default_rng(seed)
    f = np.fft.rfftfreq(n, 1 / SR)
    response = (f / np.sqrt(f * f + low * low)) ** 2
    response *= 1 / np.sqrt(1 + (f / high) ** 8)
    y = np.fft.irfft(np.fft.rfft(rng.normal(size=n)) * response, n=n)
    return y / rms(y)


def resonator(signal, modes):
    """Circular convolution with a short impulse response, including the loop join."""
    t = np.arange(round(.18 * SR)) / SR
    h = sum(gain * np.sin(TAU * freq * t) * np.exp(-t / decay)
            for freq, decay, gain in modes)
    y = np.fft.irfft(np.fft.rfft(signal) * np.fft.rfft(h, n=len(signal)), n=len(signal))
    return y / rms(y)


def engine(rpm, seed, load=0.5, periodic=False):
    """An uneven four-stroke single, with separate cylinder, intake and case sounds."""
    n = len(rpm)
    rng = np.random.default_rng(seed)
    # Small combustion-speed changes and a slower throttle wander. Both wrap.
    slow = shaped_noise(n, seed+1, .45, 2.1)
    flutter = shaped_noise(n, seed+2, 3, 13)
    cycles = np.cumsum(rpm * (1 + (.013 - .009*load)*slow + .004*flutter) / (120*SR))
    count = max(1, round(cycles[-1]))
    if periodic:
        cycles *= count / cycles[-1]
    # Settle through compression, then accelerate on the power stroke.
    cycles += .011 * np.sin(TAU * (cycles - .12))
    p = TAU * cycles
    force = np.clip(rng.normal(1, .18-.09*load, count), .52, 1.4)
    if load < .3:
        force[::9] *= .78
    # Widths stay in milliseconds as RPM rises. Use fractional sample placement
    # for the exhaust pulse and its much quieter return off the muffler.
    exhaust = np.zeros(n)
    valve = np.zeros(n)
    for phase, gain, dest in [(0, 1, exhaust), (.27, .24, valve), (.72, .40, valve)]:
        locations = np.interp(np.arange(count) + phase, cycles, np.arange(n))
        indices = locations.astype(int)
        fract = locations - indices
        energy = gain * force * rng.uniform(.91, 1.09, count)
        np.add.at(dest, indices % n, energy * (1-fract))
        np.add.at(dest, (indices+1) % n, energy * fract)
    pulses = exhaust + .28*np.roll(exhaust, 187) - .18*np.roll(exhaust, 329)
    pipe = resonator(pulses, [(93, .021, 1), (147, .014, .87), (238, .011, .50),
                              (413, .007, .30), (741, .004, .12+.18*load)])
    shell = resonator(valve, [(315, .011, .46), (620, .006, .75),
                              (1140, .004, .35), (2230, .002, .24)])
    combustion = (.5 + .5*np.cos(p - .60))**4
    suction = (.5 + .5*np.cos(p - 3.40))**3
    intake = shaped_noise(n, seed+3, 75, 870+680*load) * (.35 + suction)
    rush = shaped_noise(n, seed+4, 330, 3200+1600*load) * (.20 + combustion)
    ticking = shaped_noise(n, seed+5, 1400, 6800) * (.5+.5*np.cos(2*p-2.4))**14
    shaft = np.sin(2*p+.32) + .45*np.sin(4*p) + .23*np.cos(8*p)
    # The exhaust saturates before the clatter and intake are mixed in.
    dry = np.tanh((.69+.21*load) * (pipe + .16*shaft + .24*intake))
    dry = dry + (.065-.028*load)*shell + (.087+.13*load)*rush + .073*ticking
    dry *= 1 + .034*slow
    # Mild body reflection. The final high pass removes DC from saturation.
    dry += .09*np.roll(dry, 573) + .047*np.roll(dry, 881)
    f = np.fft.rfftfreq(n, 1/SR)
    response = f*f / (f*f+37**2) / np.sqrt(1+(f/6250)**8)
    return np.fft.irfft(np.fft.rfft(dry)*response, n=n)


def level(x, target_db):
    x = x.copy()
    x *= 10 ** (target_db / 20) / rms(x)
    ceiling = 10 ** (-3 / 20)
    if np.max(np.abs(x)) > ceiling:
        x *= ceiling / np.max(np.abs(x))
    return x


def fade(x, start=0.012, end=0.060):
    x = x.copy()
    a, b = round(start * SR), round(end * SR)
    if a:
        x[:a] *= np.sin(np.linspace(0, np.pi / 2, a)) ** 2
    if b:
        x[-b:] *= np.cos(np.linspace(0, np.pi / 2, b)) ** 2
    return x


def finish_one_shot(x, start=0.012, end=0.060):
    # Changing RPM/envelopes can create subsonic drift. Remove it after all
    # mixing, with zero padding so FFT filtering cannot wrap an event's tail
    # back to its beginning. Mean subtraction alone makes silent tails nonzero.
    padded = np.pad(x, (SR, SR))
    f = np.fft.rfftfreq(len(padded), 1 / SR)
    response = f*f / (f*f + 30**2)
    clean = np.fft.irfft(np.fft.rfft(padded) * response, n=len(padded))[SR:-SR]
    return fade(clean, start, end)


def event(n, when, duration, seed, tone=140, low=90, high=2200):
    count = round(duration * SR)
    t = np.arange(count) / SR
    y = 0.55 * shaped_noise(count, seed, low, high) + np.sin(TAU * tone * t)
    y *= (1 - np.exp(-t / 0.0015)) * np.exp(-t / (duration / 7))
    y = fade(y, 0.002, 0.025)
    out = np.zeros(n)
    start = round(when * SR)
    stop = min(n, start + count)
    out[start:stop] += y[:stop-start]
    return out


def write_wav(path, x, loop=False):
    """PCM24 with triangular dither; loops include a standard RIFF smpl chunk."""
    rng = np.random.default_rng(20260919)
    q = np.rint(x * 8388607 + rng.random(len(x)) - rng.random(len(x))).astype(np.int32)
    # Silence remains exact at one-shot ends.
    q[x == 0] = 0
    data = np.column_stack((q & 255, (q >> 8) & 255, (q >> 16) & 255)).astype(np.uint8).tobytes()
    fmt = struct.pack('<HHIIHH', 1, 1, SR, SR * 3, 3, 24)
    chunks = b'fmt ' + struct.pack('<I', len(fmt)) + fmt
    chunks += b'data' + struct.pack('<I', len(data)) + data
    if len(data) % 2:
        chunks += b'\x00'
    if loop:
        # Inclusive sample-loop end, infinite forward playback.
        smpl = struct.pack('<9I', 0, 0, round(1e9 / SR), 60, 0, 0, 0, 1, 0)
        smpl += struct.pack('<6I', 0, 0, 0, len(x) - 1, 0, 0)
        chunks += b'smpl' + struct.pack('<I', len(smpl)) + smpl
    path.write_bytes(b'RIFF' + struct.pack('<I', len(chunks) + 4) + b'WAVE' + chunks)


def crossfade(a, b, seconds):
    n = round(seconds * SR)
    w = np.linspace(0, 1, n)
    # Equal-power fades for independently phased engine states.
    return np.concatenate((a[:-n], a[-n:] * np.cos(w*np.pi/2)
                           + b[:n] * np.sin(w*np.pi/2), b[n:]))


def render():
    OUT.mkdir(parents=True, exist_ok=True)
    assets = []
    signals = {}

    def save(name, x, usage, loop=False, rpm=None, **extra):
        write_wav(OUT / (name + '.wav'), x, loop)
        signals[name] = x
        assets.append(dict(file=name + '.wav', duration_seconds=len(x)/SR,
                           sample_rate=SR, channels=1, bits_per_sample=24,
                           loop=loop, loop_start_sample=0 if loop else None,
                           loop_end_sample_inclusive=len(x)-1 if loop else None,
                           nominal_rpm=rpm, intended_playback=usage, **extra))

    for name, rpm, db, load, seed in [
        ('SW_ATV_Idle_Loop', 1560, -22.8, 0.15, 41),
        ('SW_ATV_Drive_Loop', 4200, -19.5, 0.62, 51),
        ('SW_ATV_Boost_Loop', 6840, -17.6, 0.97, 61),
    ]:
        x = level(engine(np.full(SR * 8, rpm), seed, load, periodic=True), db)
        # Rotate the periodic signal to its gentlest zero crossing. This keeps
        # direct first playback quiet without a loop-boundary fade or dropout.
        crossings = np.flatnonzero(x[:-1] * x[1:] < 0) + 1
        cost = np.maximum(np.abs(x[crossings]), np.abs(x[crossings-1]))
        x = np.roll(x, -int(crossings[np.argmin(cost)]))
        save(name, x, 'Continuous engine state; crossfade with adjacent engine loops over 0.25-0.40 seconds.',
             loop=True, rpm=rpm, transition_crossfade_seconds=0.3)

    t = np.arange(round(SR * 3.8)) / SR
    n = len(t)
    # Relay, gear engagement and pulsed cranking before the first ignition.
    crank = np.interp(t, [0, .12, .75, 1.02, 1.4], [120, 194, 307, 376, 0])
    turns = np.cumsum(crank) / (SR*60)
    gear = TAU*(turns*29 + .22*np.sin(TAU*turns/2))
    starter = (.28*np.sin(gear) + .13*np.sin(gear*2.04) + .10*np.sin(gear*3)
               + .36*shaped_noise(n, 72, 380, 2500))
    starter *= (.45 + .55*np.sin(np.pi*turns/2)**2)
    starter *= np.interp(t, [0,.08,.12,.79,.90,1.02], [0,0,.51,.56,.39,0])
    rpm = np.interp(t, [0,.70,.86,1.15,1.42,1.95,2.50,3.8],
                    [360,410,880,2430,2120,1480,1610,1560])
    body = engine(rpm, 71, .42)
    body *= np.interp(t, [0,.64,.73,.78,.84,1.1,1.45,2.2,3.8],
                      [0,0,.25,.12,.72,1,.78,.55,.55])
    start = body + starter + .29*event(n,.023,.12,73,410,700,5300)
    start += .27*event(n,.083,.17,74,148,300,2600)
    start += .47*event(n,.819,.19,75,97,80,900)
    start += .18*event(n,1.016,.14,76,633,800,4100)
    start = level(finish_one_shot(start, .008, .02), -22.6)
    idle = signals['SW_ATV_Idle_Loop']
    # Game switches at the end of the one-shot. Land on the final cycle
    # of the actual idle loop, at the running 0.75 gain, with no silent gap.
    tail_n = round(.83 * SR)
    w = np.linspace(0, np.pi/2, tail_n)
    start[-tail_n:] = start[-tail_n:]*np.cos(w) + .75*idle[-tail_n:]*np.sin(w)
    save('SW_ATV_Mount_Start', start,
         'Relay, starter, ignition and idle settle. Start idle immediately on completion.',
         transition_to='SW_ATV_Idle_Loop.wav', transition_start_seconds=3.8,
         transition_crossfade_seconds=0)

    t = np.arange(round(SR * 2.4)) / SR
    n = len(t)
    rpm = np.interp(t, [0,.18,.46,.80,1.18,1.46,2.4], [1550,1490,1280,810,413,150,20])
    stop = engine(rpm, 81, .19)
    stop *= np.interp(t, [0,.19,.29,.59,.98,1.21,1.41,2.4], [.65,.62,.46,.36,.23,.12,0,0])
    stop += .17*event(n,.18,.115,82,470,1400,5100)
    stop += .22*event(n,1.23,.29,83,112,85,760)
    stop += .15*event(n,1.39,.30,84,167,200,1480)
    stop += .055*event(n,1.68,.26,85,710,850,4600)
    stop += .026*event(n,2.05,.24,86,936,960,4400)
    stop = level(finish_one_shot(stop, .015, .10), -27.3)
    save('SW_ATV_Dismount_Stop', stop,
         'Ignition cut, spin-down, final compression and cooling ticks on dismount.')

    n = round(SR * .95)
    dismount = .28*event(n, .08, .38, 91, 120, 120, 3000)
    dismount += .20*event(n, .32, .36, 92, 75, 60, 1500)
    dismount += .13*event(n, .50, .32, 93, 180, 350, 4200)
    dismount = finish_one_shot(level(dismount, -25), .012, .08)
    save('SW_ATV_Dismount_Mechanical', dismount,
         'Optional engine-on dismount: footrest/seat suspension movement only. Keep Idle running; do not play Dismount_Stop.',
         optional=True)

    preview = np.concatenate((start, .75*idle[:round(3.7*SR)]))
    for name, seconds, blend, gain in [
        ('SW_ATV_Drive_Loop', 5, .4, .8), ('SW_ATV_Boost_Loop', 5, .4, .85),
        ('SW_ATV_Drive_Loop', 2, .4, .8), ('SW_ATV_Idle_Loop', 2, .4, .75),
        ('SW_ATV_Dismount_Stop', 2.4, .18, 1),
    ]:
        preview = crossfade(preview, gain*signals[name][:round(seconds*SR)], blend)
    write_wav(OUT / 'ATV_Audition_Sequence.wav', preview)
    manifest = dict(version=2, origin='Original deterministic procedural synthesis.',
                    engine_design='Single-cylinder four-stroke gasoline ATV with separate valve and exhaust resonances',
                    generator='Tools/ATVAudio/render_atv_audio.py',
                    audible_review='Human audition pending.',
                    assets=assets, preview='ATV_Audition_Sequence.wav')
    (OUT / 'audio_manifest.json').write_text(json.dumps(manifest, indent=2)+'\n', encoding='utf-8')
    print(f'Rendered {len(assets)} assets and audition sequence to {OUT}')


if __name__ == '__main__':
    render()
