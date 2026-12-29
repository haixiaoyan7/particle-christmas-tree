"""Solstice, an original 12-bar miniature in D major. No soundfonts or samples."""
import numpy as np
from scipy import signal
from scipy.io import wavfile

RATE = 48000
LENGTH = 20
BAR = LENGTH / 12  # 6/8, dotted quarter = 72 bpm
STEP = BAR / 6
TAU = 2 * np.pi


def clock(seconds):
    return np.arange(round(RATE * seconds)) / RATE


def hz(note):
    return 440 * 2 ** ((note - 69) / 12)


def chime(note, decay=0.68, harp=False):
    """An impulse exciting decaying metal tines or a plucked string."""
    t = clock(decay * 6)
    w = TAU * hz(note) * t
    partials = ((1, 1, 1), (2.002, .39, .56), (3.005, .20, .36), (4.006, .07, .19)) if harp else (
        (1, 1, 1), (1.002, .29, .80), (2.008, .29, .46), (3.018, .092, .31),
        (5.43, .118, .20), (6.81, .052, .135), (9.16, .023, .075))
    tone = np.zeros_like(t)
    for ratio, level, damp in partials:
        if ratio * hz(note) < 18000:
            tone += level * np.sin(ratio*w) * np.exp(-t / (decay*damp))
    return tone * (1 - np.exp(-t/.0024)) * np.clip((t[-1]-t)*40, 0, 1)


def strings(note, duration, rng):
    t = clock(duration + .76)
    bow = np.clip(t/.33, 0, 1) * np.clip((t[-1]-t)/.8, 0, 1)
    env = np.sin(bow * np.pi/2) ** 2
    vib = .0011 * np.sin(TAU * rng.uniform(4.4, 5.3)*t)
    w = TAU * hz(note) * (t + vib/TAU)
    tone = np.zeros_like(t)
    for detune in (.997, 1.003):
        phase = w * detune + rng.uniform(0, TAU)
        tone += .5*(np.sin(phase) + .26*np.sin(phase*2) + .13*np.sin(phase*3)
                    + .059*np.sin(phase*4) + .027*np.sin(phase*5))
    return env * tone


def compose(path):
    rng = np.random.default_rng(2412)
    audio = np.zeros((RATE * LENGTH, 2))

    def put(at, mono, level, pan=0.):
        start = round(at * RATE)
        stop = min(len(audio), start + len(mono))
        if stop <= start:
            return
        stereo = np.sqrt([.5-.5*pan, .5+.5*pan])
        audio[start:stop] += mono[:stop-start, None] * (level * stereo)

    # Bass, three inner voices, harp voicing. The 4th and 11th downbeats
    # coincide with the two bursts from the star.
    harmony = [
        (38, (50, 57, 66), (50, 57, 62, 66, 69, 64)),
        (31, (50, 59, 62), (43, 55, 59, 62, 69, 66)),
        (33, (52, 57, 61), (45, 52, 57, 61, 64, 69)),
        (38, (50, 57, 66), (50, 57, 62, 66, 69, 62)),
        (37, (52, 57, 64), (49, 57, 61, 64, 69, 61)),
        (35, (50, 54, 62), (47, 54, 59, 62, 66, 59)),
        (31, (50, 55, 59), (43, 55, 59, 62, 69, 59)),
        (30, (50, 57, 62), (42, 54, 57, 62, 66, 57)),
        (28, (52, 55, 62), (40, 52, 59, 62, 67, 59)),
        (33, (49, 55, 64), (45, 52, 57, 61, 64, 69)),
        (38, (50, 57, 66), (50, 57, 62, 66, 69, 76)),
    ]
    melody = [
        [(0, 74), (2, 69), (3, 78), (5, 76)],
        [(0, 74), (2, 71), (3, 79), (4.5, 78)],
        [(0, 76), (2, 73), (3, 76), (4, 81), (5, 85)],
        [(0, 86), (3, 81), (5, 78)],
        [(0, 76), (2, 73), (3, 81), (5, 79)],
        [(0, 78), (1, 76), (2, 74), (3, 71), (5, 74)],
        [(0, 79), (2, 78), (3, 74), (4.5, 71)],
        [(0, 69), (2, 74), (3, 78), (5, 74)],
        [(0, 76), (2, 79), (3, 83), (5, 86)],
        [(0, 85), (2, 81), (3, 79), (4, 76), (5, 81)],
        [(0, 86), (0, 74)],
    ]
    for bar, (bass, chord, arp) in enumerate(harmony):
        start = bar * BAR
        duration = BAR if bar < 10 else 2*BAR
        volume = (.62, .71, .85, 1, .92, .85, .8, .80, .91, 1, .92)[bar]
        put(start, strings(bass, duration, rng), .117 * volume)
        for note, pan in zip(chord, (-.57, .35, .64)):
            put(start, strings(note, duration, rng), .071*volume, pan)
        for beat, note in enumerate(arp):
            gain = (.165, .075, .085, .124, .063, .06)[beat]
            put(start+beat*STEP+.008, chime(note, .46, True), gain*volume, -.28)
        for beat, note in melody[bar]:
            gain = .228 if beat == 0 else .181 if beat == 3 else .146
            put(start+beat*STEP, chime(note), gain, .13)
        if 2 <= bar < 10:
            # Tiny sleigh bells: clusters of short, inharmonic resonances.
            for beat in (0, 2, 3, 5):
                t = clock(.29)
                rattle = sum(np.sin(TAU * t * f) for f in rng.uniform(4600, 9800, 14))
                envelope = (1-np.exp(-t/.009))*np.exp(-t/.043)
                put(start+beat*STEP, rattle*envelope, .008 if beat in (0, 3) else .004, -.47)

    # Swells and a short scattering of high, soft glass bells.
    for impact in (3*BAR, 10*BAR):
        t = clock(2.45)
        for pan in (-.7, .7):
            wind = signal.sosfilt(signal.butter(2, [420, 3200], 'bandpass',
                                                 fs=RATE, output='sos'), rng.normal(size=len(t)))
            put(impact-1.45, wind*np.exp(-((t-1.4)/.43)**2), .046, pan)
        for i, note in enumerate((78, 81, 86, 90, 93, 98, 93, 90, 86)):
            put(impact-.32+.092*i, chime(note, .4), .057, .78*np.sin(i*1.58))
        put(impact, chime(62, 1.45), .115)

    # Generate a different diffuse room response for each ear, with a pre-delay.
    t = clock(3.4)
    dry = audio.copy()
    for channel in range(2):
        ir = rng.normal(size=len(t))*np.exp(-t/.61)*np.clip((t-.026)/.048, 0, 1)
        ir = signal.sosfilt(signal.butter(2, 5100, fs=RATE, output='sos'), ir)
        ir *= .24 / np.linalg.norm(ir)
        wet = signal.fftconvolve(dry[:, channel], ir)
        delay = round(RATE * STEP * (1.5 + .5*channel))
        audio[:, channel] += wet[:len(audio)]
        audio[delay:, channel] += .13 * dry[:-delay, 1-channel]
    fade = np.clip((LENGTH-clock(LENGTH))/1.45, 0, 1)
    audio *= np.sin(fade[:, None]*np.pi/2)**2
    audio = np.tanh(.158 * audio / np.sqrt(np.mean(audio**2)))
    audio *= min(1., .86/np.max(np.abs(audio)))
    wavfile.write(path, RATE, (audio * 32767).astype(np.int16))
