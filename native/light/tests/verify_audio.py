"""PCM delivery and perceptual guardrails for detached's original stereo foley.

These are measurable guardrails, not a replacement for a listening review.
They catch duplicated mono, excessive width/phase cancellation, smeared attacks,
clipping, a tonal propulsion loop, and aliasing at the native scrape rate.
"""
from pathlib import Path
import sys
import wave

import numpy as np


RATE = 44100
NAMES = ('focus', 'activate', 'turn', 'crash', 'scrape', 'cyclrun')


def rms(x):
    return float(np.sqrt(np.mean(np.square(x))))


def spectrum(x):
    power = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2
    return np.fft.rfftfreq(len(x), 1 / RATE), power


def verify(name, path):
    with wave.open(str(path)) as wav:
        assert wav.getcomptype() == 'NONE', name + ': compressed PCM'
        assert (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) == (2, 2, RATE), name + ': expected stereo 16-bit 44.1 kHz PCM'
        x = np.frombuffer(wav.readframes(wav.getnframes()), dtype='<i2').astype(float).reshape(-1, 2) / 32768
    assert len(x) >= RATE * .04 and np.isfinite(x).all(), name + ': empty/invalid signal'
    assert .005 < rms(x) < .4, name + ': loudness'
    peak = float(np.abs(x).max())
    assert .02 < peak < .9, name + ': headroom'
    assert np.max(np.abs(x.mean(axis=0))) < .003, name + ': DC offset'

    mid = x.mean(axis=1)
    side = (x[:, 0] - x[:, 1]) / 2
    width = rms(side) / rms(mid)
    correlation = float(np.corrcoef(x.T)[0, 1])
    # A modest, audible difference between channels, with a strong mono anchor.
    assert .06 < width < .42, name + ': stereo detail missing or excessively wide'
    assert .65 < correlation < .995, name + ': stereo phase/decorrelation'
    assert rms(mid) / rms(x) > .92, name + ': mono downmix loses too much energy'
    balance_db = 20 * np.log10(rms(x[:, 0]) / rms(x[:, 1]))
    assert abs(balance_db) < .6, name + ': baked-in directional bias'

    if name == 'cyclrun':
        # Compare each seam against real within-loop sample steps as well as an
        # absolute bound; checking interleaved L/R values would miss a bad seam.
        for channel in x.T:
            steps = np.diff(channel)
            seam = abs(channel[0] - channel[-1])
            # A periodic waveform can wrap at its steepest legitimate point.
            # Allow that normal phase choice, but reject a new edge impulse.
            assert seam < .015 and seam < 1.5 * np.quantile(np.abs(steps), .99) + .0001, name + ': loop discontinuity'
            seam_curve = abs((channel[1] - channel[0]) - (channel[0] - channel[-1]))
            assert seam_curve < 1.5 * np.quantile(np.abs(np.diff(steps)), .995) + .0001, name + ': loop slope discontinuity'
        frequencies, power = spectrum(mid)
        useful = power[(frequencies >= 30) & (frequencies < 4000)]
        # Integrate a small band rather than inspecting one FFT bin: this also
        # catches slightly detuned/saturated periodic motors and ringing tones.
        band_bins = max(1, round(12 * len(mid) / RATE))
        tonal_share = np.convolve(useful, np.ones(band_bins), mode='valid').max() / useful.sum()
        assert tonal_share < .16, name + ': a pitched buzz dominates propulsion'
        print(f'{name}: PASS | peak {peak:.3f}, width {width:.3f}, correlation {correlation:.3f}, strongest 12 Hz band {tonal_share:.1%}')
        return

    assert np.max(np.abs(x[[0, -1], :])) < .0001, name + ': boundary click'
    # Native gCycle::SoundMix uses a fixed 4x playback speed for scrape. Judge
    # its envelope at that speed and reject source content that would alias.
    if name == 'scrape':
        frequencies, power = spectrum(mid)
        assert power[frequencies > RATE / 8].sum() / power.sum() < .0005, name + ': aliases at native 4x playback'
        x, mid, side = x[::4], mid[::4], side[::4]
    head = x[:max(1, len(x) // 4)]
    tail = x[-max(1, len(x) // 4):]
    assert rms(tail) < rms(head) * .2, name + ': tail obscures following events'
    assert np.argmax(np.max(np.abs(x), axis=1)) / RATE < .025, name + ': slow attack'

    if name in ('focus', 'activate', 'turn', 'crash'):
        first = int(.002 * RATE)
        assert rms(side[:first]) / rms(mid[:first]) < .1, name + ': attack is not anchored in the centre'
    if name in ('focus', 'activate', 'turn'):
        onset = mid[:int(.018 * RATE)]
        frequencies, power = spectrum(onset)
        high = power[(frequencies > 2500) & (frequencies < 12000)].sum() / power.sum()
        assert high > .12, name + ': lacks a crisp broadband attack'
        assert power.max() / power.sum() < .25, name + ': attack dominated by a single pitch'
    if name == 'turn':
        # A tall isolated click can meet the peak/attack checks yet disappear
        # under propulsion. Require body across the first 20 ms as well. The
        # preview15 sample measured .121 RMS here; .22 is at least +5.1 dB.
        active_rms = rms(x[:round(.020 * RATE)])
        assert .22 < active_rms < .4, name + ': impact lacks audible short-window body'
        assert len(x) == round(.105 * RATE), name + ': event duration changed'
        assert np.argmax(np.max(np.abs(x), axis=1)) / RATE < .006, name + ': tactile strike is delayed'
        energy = np.cumsum(np.sum(x * x, axis=1))
        energy /= energy[-1]
        decay99 = np.searchsorted(energy, .99) / RATE
        assert decay99 < .045, name + ': ringing tail masks rapid turns'
        # Four coincident sources at the native per-channel .25 gain cap, plus
        # the unchanged propulsion bed (peak .21 at .25 gain), retain margin.
        assert peak + .25 * .21 < .95, name + ': insufficient simultaneous-turn headroom'
        print(f'{name}: impact RMS20 {active_rms:.3f}, 99% energy by {decay99 * 1000:.1f} ms, four-turn+engine bound {peak + .25 * .21:.3f}')
    print(f'{name}: PASS | peak {peak:.3f}, width {width:.3f}, correlation {correlation:.3f}, tail/head {rms(tail) / rms(head):.3f}')


if __name__ == '__main__':
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / 'assets/sound'
    for name in NAMES:
        verify(name, folder / (name + '.wav'))
