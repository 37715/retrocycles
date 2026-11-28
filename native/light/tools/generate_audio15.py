"""Original detached stereo foley, generated offline with NumPy.

Dry pressure pops and broad, damped material noise replace musical oscillators.
The centre carries timing/position; a quiet independent texture supplies width.
No recordings, stock assets, copied delays, reverberation, or external services.
"""
from pathlib import Path
import argparse
import wave

import numpy as np


RATE = 44100
ASSETS = Path(__file__).resolve().parents[1] / 'assets' / 'sound'


def rms(x):
    return float(np.sqrt(np.mean(np.square(x))))


def texture(rng, count, low, high, resonances=()):
    """Smoothly band-limited noise; broad resonances suggest physical material.

    FFT construction is circular, including derivatives, for seamless loops.
    Resonance tuples are centre Hz, bandwidth Hz and gain, never single tones.
    """
    frequencies = np.fft.rfftfreq(count, 1 / RATE)
    lower = 1 - np.exp(-(frequencies / low) ** 4)
    upper = np.exp(-(frequencies / high) ** 8)
    colour = np.ones_like(frequencies)
    for centre, bandwidth, gain in resonances:
        colour += gain * np.exp(-.5 * ((frequencies - centre) / bandwidth) ** 2)
    spectrum = np.fft.rfft(rng.normal(size=count)) * lower * upper * colour
    spectrum[0] = 0
    noise = np.fft.irfft(spectrum, count)
    return noise / max(rms(noise), 1e-12)


def pressure(t, centre, spread):
    """A brief bipolar air-pressure impulse, with no sustained pitched tail."""
    position = (t - centre) / spread
    return position * np.exp(-.5 * position * position)


def envelope(t, decay, attack=.00025):
    return -np.expm1(-t / attack) * np.exp(-t / decay)


def edges(count, fade=.0002):
    window = np.ones(count)
    length = min(round(fade * RATE), count // 4)
    ramp = np.sin(np.linspace(0, np.pi / 2, length)) ** 2
    window[:length], window[-length:] = ramp, ramp[::-1]
    return window


def stereo(mid, detail, width, peak, loop=False):
    """Retain a dry central transient and balance a restrained stereo field."""
    t = np.arange(len(mid)) / RATE
    if loop:
        mid = mid - mid.mean()
        side = detail - detail.mean()
        side -= mid * np.dot(mid, side) / np.dot(mid, mid)
    else:
        boundary = edges(len(mid))
        mid = mid * boundary
        dc_window = envelope(t, len(t) / RATE * .16) * boundary
        mid -= dc_window * mid.sum() / dc_window.sum()
        # Delay only the emergence of independent grain; there is no delayed
        # copy of the attack or Haas widening to pull the source off centre.
        gate = -np.expm1(-np.maximum(t - .002, 0) / .003) * boundary
        side = detail * gate
        # Remove DC and correlation using basis vectors that stay silent during
        # the first 2 ms. This balances channel energy without widening onset.
        dc_basis = gate * np.exp(-t / (len(t) / RATE * .18))
        mid_basis = mid * gate
        matrix = np.array([[dc_basis.sum(), mid_basis.sum()],
                           [np.dot(mid, dc_basis), np.dot(mid, mid_basis)]])
        correction = np.linalg.solve(matrix, [side.sum(), np.dot(mid, side)])
        side -= correction[0] * dc_basis + correction[1] * mid_basis
    side *= width * rms(mid) / max(rms(side), 1e-12)
    result = np.column_stack((mid + side, mid - side))
    result *= peak / max(float(np.abs(result).max()), 1e-12)
    return result


def write_wav(path, samples):
    samples = np.asarray(samples, dtype=np.float64)
    if samples.ndim != 2 or samples.shape[1] != 2 or not np.isfinite(samples).all():
        raise ValueError(f'{path.name}: invalid stereo audio')
    if np.abs(samples).max() >= .9:
        raise ValueError(f'{path.name}: insufficient headroom')
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), 'wb') as wav:
        wav.setnchannels(2)
        wav.setsampwidth(2)
        wav.setframerate(RATE)
        wav.writeframes(np.rint(samples * 32767).astype('<i2').tobytes())


def generate_audio(dest=None):
    """Generate six deterministic assets; retain existing event playback timing."""
    dest = Path(dest) if dest is not None else ASSETS
    rng = np.random.default_rng(150026)
    sounds = {}

    # Focus: a tiny keycap snap, with a warm pressure impulse beneath the edge.
    t = np.arange(round(.065 * RATE)) / RATE
    snap = texture(rng, len(t), 1400, 9200) * envelope(t, .0034)
    body = pressure(t, .0020, .00042)
    grain = texture(rng, len(t), 1500, 7400) * envelope(t, .009)
    sounds['focus'] = stereo(.64 * snap + .70 * body, grain, .15, .28)

    # Activation: a denser, softly weighted latch. A small settling contact is
    # only 6 ms behind the main strike, avoiding a synthetic confirmation chime.
    t = np.arange(round(.140 * RATE)) / RATE
    snap = texture(rng, len(t), 1100, 9300) * envelope(t, .0042)
    body = pressure(t, .0033, .00085)
    contact = texture(rng, len(t), 650, 6300, ((1900, 700, .7),))
    contact *= np.exp(-.5 * ((t - .0065) / .0014) ** 2)
    grain = texture(rng, len(t), 1600, 8100) * envelope(t, .014)
    sounds['activate'] = stereo(.58 * snap + 1.0 * body + .12 * contact, grain, .20, .50)

    # Turn: a dense pressure strike with a crisp edge and broad material body.
    # Soft compression fills the first 20 ms instead of only raising an isolated
    # peak. No oscillator or ringing pitch; rapid turns retain a dry stop.
    # Keep the same three random draws so every other sound stays byte-identical.
    t = np.arange(round(.105 * RATE)) / RATE
    snap = texture(rng, len(t), 1100, 9200) * envelope(t, .008, .00018)
    body = pressure(t, .0030, .00095)
    shell = texture(rng, len(t), 180, 3700, ((620, 420, 1.0), (1850, 750, .35))) * envelope(t, .010, .0003)
    grain = texture(rng, len(t), 1700, 8000) * envelope(t, .012)
    impact = np.tanh(.78 * snap + 1.3 * body + .55 * shell)
    sounds['turn'] = stereo(impact, grain, .16, .875)

    # Crash: a solid initial crack, air displacement, and short granular debris.
    # Its low body is filtered noise/pressure, with no descending laser pitch.
    t = np.arange(round(.650 * RATE)) / RATE
    crack = texture(rng, len(t), 900, 11500) * envelope(t, .009, .00015)
    weight = texture(rng, len(t), 45, 670, ((170, 115, 1.2),)) * envelope(t, .042, .0005)
    debris = texture(rng, len(t), 300, 6500) * envelope(t, .055)
    grain = texture(rng, len(t), 1200, 7700) * envelope(t, .042)
    mid = .66 * crack + .36 * weight + .12 * debris + .68 * pressure(t, .004, .0013)
    sounds['crash'] = stereo(mid, grain, .27, .84)

    # Scrape is played at 4x by the unmodified native mixer. Construct it on
    # that audible timeline, while storing four times as many source frames.
    # A low-pass below the 4x Nyquist limit avoids the old sample's aliasing.
    t = np.arange(round(.200 * RATE)) / (RATE * 4)
    friction = texture(rng, len(t), 350, 2400, ((1200, 420, .55),))
    soft_grain = texture(rng, len(t), 500, 2000)
    movement = .82 + .18 * np.cos(2 * np.pi * 82 * t)
    mid = friction * movement * envelope(t, .009, .0005)
    detail = soft_grain * envelope(t, .010, .0008)
    sounds['scrape'] = stereo(mid, detail, .21, .36)

    # Propulsion: a two-second circular bed of airflow and damped machinery.
    # Broad bands track native speed/pitch modulation without a dominant note.
    # Integer-period low-depth modulation preserves value/slope at both ends.
    t = np.arange(2 * RATE) / RATE
    air = texture(rng, len(t), 90, 2200, ((320, 210, 1.3), (1150, 560, .45)))
    movement = 1 + .045 * np.sin(2 * np.pi * 3 * t) + .025 * np.sin(2 * np.pi * 5.5 * t)
    detail = texture(rng, len(t), 300, 2400)
    sounds['cyclrun'] = stereo(air * movement, detail, .19, .21, loop=True)

    for name, samples in sounds.items():
        write_wav(dest / (name + '.wav'), samples)
    return sounds


def audition(path, sounds):
    """Optional stereo reel: focus, activate, turn, crash, native-rate scrape,
    then a six-second propulsion bed. Event order is intentionally unambiguous.
    """
    silence = np.zeros((round(.4 * RATE), 2))
    sections = [silence]
    for name in ('focus', 'activate', 'turn', 'crash', 'scrape'):
        samples = sounds[name][::4] if name == 'scrape' else sounds[name]
        sections.extend((samples, silence))
    engine = np.tile(sounds['cyclrun'], (3, 1))
    fade = round(.12 * RATE)
    engine[:fade] *= np.linspace(0, 1, fade)[:, None]
    engine[-fade:] *= np.linspace(1, 0, fade)[:, None]
    sections.extend((engine, silence))
    write_wav(Path(path), np.concatenate(sections))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ASSETS)
    parser.add_argument('--audition', type=Path)
    args = parser.parse_args()
    generated = generate_audio(args.output)
    if args.audition:
        audition(args.audition, generated)
    print('Generated six original stereo detached sounds (16-bit PCM, 44.1 kHz).')
