"""Deterministic pure-Python 48 kHz WAV synthesizer for Ascendant starter SFX and 3-stem music."""

from __future__ import annotations

from array import array
import math
import os
import wave

SAMPLE_RATE = 48000
TWO_PI = 2.0 * math.pi


def _clamp_i16(val: float) -> int:
    scaled = int(round(max(-0.96, min(0.96, val)) * 32767.0))
    return max(-32767, min(32767, scaled))


def _write_mono(path: str, samples: list[float], fade_in_s: float = 0.002, fade_out_s: float = 0.006) -> str:
    n = len(samples)
    fi = max(0, int(SAMPLE_RATE * fade_in_s))
    fo = max(1, int(SAMPLE_RATE * fade_out_s))
    pcm = array("h", [0] * n)
    for i, s in enumerate(samples):
        env = 1.0
        if fi > 0 and i < fi:
            env *= i / fi
        if i >= n - fo:
            env *= max(0.0, (n - 1 - i) / fo)
        pcm[i] = _clamp_i16(s * env)
    with wave.open(path, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(pcm.tobytes())
    return path


def _write_stereo_pcm(path: str, interleaved: array) -> str:
    with wave.open(path, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(interleaved.tobytes())
    return path


def _hash_noise(index: int) -> float:
    x = (index * 1103515245 + 12345) & 0x7FFFFFFF
    return (x / 1073741823.5) - 1.0


def _sweep_burst(
    duration: float,
    f_start: float,
    f_end: float,
    decay: float,
    overtone_ratio: float = 1.5,
    overtone_gain: float = 0.35,
    noise_gain: float = 0.0,
    gain: float = 0.75,
) -> list[float]:
    n = int(SAMPLE_RATE * duration)
    out = [0.0] * n
    phase = 0.0
    phase2 = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        frac = i / max(1, n - 1)
        freq = f_start + (f_end - f_start) * (frac ** 0.65)
        phase += TWO_PI * freq / SAMPLE_RATE
        phase2 += TWO_PI * (freq * overtone_ratio) / SAMPLE_RATE
        amp = math.exp(-decay * t)
        transient = _hash_noise(i) * math.exp(-55.0 * t) * noise_gain
        out[i] = gain * ((math.sin(phase) + overtone_gain * math.sin(phase2)) * amp + transient)
    return out


def _arpeggio(notes_hz: list[float], note_len: float, tail: float, gain: float = 0.68) -> list[float]:
    total_s = len(notes_hz) * note_len + tail
    n = int(SAMPLE_RATE * total_s)
    out = [0.0] * n
    for idx, freq in enumerate(notes_hz):
        start_i = int(idx * note_len * SAMPLE_RATE)
        dur_n = n - start_i
        for j in range(dur_n):
            t = j / SAMPLE_RATE
            env = min(1.0, t / 0.004) * math.exp(-4.8 * t)
            s = math.sin(TWO_PI * freq * t) + 0.4 * math.sin(TWO_PI * freq * 2.0 * t)
            out[start_i + j] += gain * 0.55 * s * env
    return out


def _quantize_bar_freq(freq: float, bar_seconds: float = 2.0) -> float:
    step = 1.0 / bar_seconds
    return max(step, round(freq / step) * step)


def _generate_music_stems(output_dir: str) -> dict[str, str]:
    # 8 bars at 120 BPM (2.0s per 4/4 bar -> 16.0s = 768,000 stereo frames).
    # Synthesize 4 distinct 2.0s chord bars in D Dorian (Dm9, Bbmaj7, Gm7, Asus4) and repeat twice for 8 bars.
    bar_frames = SAMPLE_RATE * 2
    chord_prog = [
        (73.42, [293.66, 349.23, 440.00, 659.25], [587.33, 659.25, 880.00, 783.99]),
        (58.27, [233.08, 293.66, 349.23, 440.00], [587.33, 523.25, 698.46, 659.25]),
        (49.00, [196.00, 293.66, 349.23, 587.33], [783.99, 698.46, 587.33, 523.25]),
        (55.00, [220.00, 293.66, 329.63, 440.00], [659.25, 587.33, 659.25, 880.00]),
    ]

    base_bars: list[array] = []
    strike_bars: list[array] = []
    ascend_bars: list[array] = []

    eighth_frames = SAMPLE_RATE // 4      # 0.25s
    sixteenth_frames = SAMPLE_RATE // 8   # 0.125s
    beat_frames = SAMPLE_RATE // 2        # 0.50s

    for bass_hz, pad_chord, lead_notes in chord_prog:
        q_bass = _quantize_bar_freq(bass_hz)
        q_bass_oct = _quantize_bar_freq(bass_hz * 2.0)
        q_pads = [_quantize_bar_freq(f) for f in pad_chord]
        q_leads = [_quantize_bar_freq(f) for f in lead_notes]

        base_buf = array("h", [0] * (bar_frames * 2))
        strike_buf = array("h", [0] * (bar_frames * 2))
        ascend_buf = array("h", [0] * (bar_frames * 2))

        for i in range(bar_frames):
            t = i / SAMPLE_RATE
            eighth_pos = (i % eighth_frames) / SAMPLE_RATE
            eighth_idx = i // eighth_frames
            sixteenth_pos = (i % sixteenth_frames) / SAMPLE_RATE
            sixteenth_idx = i // sixteenth_frames
            beat_idx = i // beat_frames
            beat_pos = (i % beat_frames) / SAMPLE_RATE

            # Stem 1: Base (driving eighth-note bass + stereo Dorian pad)
            bass_freq = q_bass if (eighth_idx % 2 == 0) else q_bass_oct
            bass_env = min(1.0, eighth_pos / 0.005) * math.exp(-7.5 * eighth_pos)
            bass = 0.34 * bass_env * (math.sin(TWO_PI * bass_freq * t) + 0.35 * math.sin(TWO_PI * bass_freq * 2.0 * t))

            pad_l = 0.0
            pad_r = 0.0
            for p_idx, pf in enumerate(q_pads):
                s = math.sin(TWO_PI * pf * t)
                pan_l = 0.68 if (p_idx % 2 == 0) else 0.38
                pan_r = 0.38 if (p_idx % 2 == 0) else 0.68
                pad_l += s * pan_l
                pad_r += s * pan_r
            base_l = bass + 0.11 * pad_l
            base_r = bass + 0.11 * pad_r
            base_buf[2 * i] = _clamp_i16(base_l)
            base_buf[2 * i + 1] = _clamp_i16(base_r)

            # Stem 2: Strike (syncopated 120 BPM drums + crisp 16th pulse)
            kick = 0.0
            if sixteenth_idx in (0, 4, 6, 8, 12, 14):
                k_freq = 125.0 * math.exp(-28.0 * sixteenth_pos) + 46.0
                kick = 0.42 * math.sin(TWO_PI * k_freq * sixteenth_pos) * math.exp(-16.0 * sixteenth_pos)
            snare = 0.0
            if sixteenth_idx in (4, 12):
                snare = 0.28 * _hash_noise(i) * math.exp(-26.0 * sixteenth_pos)
            hat_decay = 38.0 if (sixteenth_idx % 2 == 1) else 55.0
            hat = 0.12 * _hash_noise(i + 7919) * math.exp(-hat_decay * sixteenth_pos)
            arp_f = q_pads[sixteenth_idx % len(q_pads)] * 2.0
            arp = 0.14 * math.sin(TWO_PI * arp_f * t) * math.exp(-18.0 * sixteenth_pos)
            st_l = kick + snare + hat * 0.85 + arp * (0.8 if (sixteenth_idx % 2 == 0) else 0.4)
            st_r = kick + snare + hat * 1.15 + arp * (0.4 if (sixteenth_idx % 2 == 0) else 0.8)
            strike_buf[2 * i] = _clamp_i16(st_l)
            strike_buf[2 * i + 1] = _clamp_i16(st_r)

            # Stem 3: Ascended (soaring harmonic lead + fifth shimmer)
            lead_f = q_leads[min(3, beat_idx)]
            beat_release = min(1.0, max(0.0, (0.5 - beat_pos) / 0.012))
            lead_env = min(1.0, beat_pos / 0.018) * beat_release * (0.65 + 0.35 * math.exp(-3.2 * beat_pos))
            vib_phase = -(0.0025 * lead_f / 5.0) * (math.cos(TWO_PI * 5.0 * t) - 1.0)
            lead_phase = TWO_PI * lead_f * t + vib_phase
            lead = 0.22 * lead_env * (
                math.sin(lead_phase)
                + 0.45 * math.sin(1.5 * lead_phase)
                + 0.25 * math.sin(2.0 * lead_phase)
            )
            shimmer_l = lead + 0.08 * math.sin(TWO_PI * (q_pads[0] * 4.0) * t)
            shimmer_r = lead + 0.08 * math.sin(TWO_PI * (q_pads[-1] * 2.0) * t)
            ascend_buf[2 * i] = _clamp_i16(shimmer_l)
            ascend_buf[2 * i + 1] = _clamp_i16(shimmer_r)

        base_bars.append(base_buf)
        strike_bars.append(strike_buf)
        ascend_bars.append(ascend_buf)

    full_base = array("h")
    full_strike = array("h")
    full_ascend = array("h")
    for _repeat in range(2):
        for b_idx in range(4):
            full_base.extend(base_bars[b_idx])
            full_strike.extend(strike_bars[b_idx])
            full_ascend.extend(ascend_bars[b_idx])

    return {
        "SW_Music_Base": _write_stereo_pcm(os.path.join(output_dir, "SW_Music_Base.wav"), full_base),
        "SW_Music_Strike": _write_stereo_pcm(os.path.join(output_dir, "SW_Music_Strike.wav"), full_strike),
        "SW_Music_Ascended": _write_stereo_pcm(os.path.join(output_dir, "SW_Music_Ascended.wav"), full_ascend),
    }


def generate_all(output_dir: str) -> dict[str, str]:
    os.makedirs(output_dir, exist_ok=True)
    files: dict[str, str] = {}

    def add_sfx(name: str, samples: list[float], fade_in_s: float = 0.002) -> None:
        files[name] = _write_mono(os.path.join(output_dir, f"{name}.wav"), samples, fade_in_s=fade_in_s)

    add_sfx("SW_BattleStart", _arpeggio([293.66, 440.00, 587.33], 0.09, 0.35, 0.78))
    add_sfx("SW_TurnReady", _arpeggio([587.33, 880.00], 0.055, 0.14, 0.55))
    add_sfx("SW_BeatAnticipation", _sweep_burst(0.13, 310.0, 740.0, 11.0, 2.0, 0.20, 0.12, 0.45), fade_in_s=0.012)
    add_sfx("SW_CounterWarning", _arpeggio([1174.66, 1661.22], 0.065, 0.12, 0.82), fade_in_s=0.001)
    add_sfx("SW_StrikePerfect", _sweep_burst(0.24, 660.0, 587.33, 12.0, 1.5, 0.55, 0.35, 0.85), fade_in_s=0.0005)
    add_sfx("SW_StrikeGood", _sweep_burst(0.18, 360.0, 220.0, 15.0, 1.5, 0.30, 0.25, 0.76), fade_in_s=0.0005)
    add_sfx("SW_StrikeMiss", _sweep_burst(0.18, 195.0, 72.0, 14.0, 1.25, 0.25, 0.10, 0.68))
    add_sfx("SW_CounterAttack", _sweep_burst(0.28, 920.0, 140.0, 10.5, 1.41, 0.50, 0.45, 0.86), fade_in_s=0.0005)
    add_sfx("SW_ChainComplete", _arpeggio([587.33, 739.99, 880.00, 1174.66], 0.065, 0.26, 0.80))
    add_sfx("SW_DialZoneEnter", _sweep_burst(0.05, 1318.5, 1174.66, 42.0, 2.0, 0.25, 0.05, 0.52), fade_in_s=0.0005)
    add_sfx("SW_DialHit", _sweep_burst(0.21, 784.0, 523.25, 13.0, 1.5, 0.48, 0.30, 0.82), fade_in_s=0.0005)
    add_sfx("SW_DialMiss", _sweep_burst(0.17, 240.0, 88.0, 15.0, 1.33, 0.30, 0.08, 0.66))
    add_sfx("SW_EnemyAttack", _sweep_burst(0.22, 260.0, 95.0, 12.0, 1.5, 0.30, 0.22, 0.72))
    add_sfx("SW_EnemyHeavyAttack", _sweep_burst(0.34, 180.0, 52.0, 8.5, 1.5, 0.45, 0.35, 0.88))
    add_sfx("SW_EnemyBuff", _sweep_burst(0.42, 220.0, 587.33, 5.5, 1.5, 0.45, 0.06, 0.72))
    add_sfx("SW_DamageLight", _sweep_burst(0.19, 240.0, 75.0, 15.0, 1.4, 0.28, 0.32, 0.76), fade_in_s=0.0005)
    add_sfx("SW_DamageHeavy", _sweep_burst(0.32, 165.0, 44.0, 9.0, 1.5, 0.42, 0.45, 0.90), fade_in_s=0.0005)
    add_sfx("SW_Defend", _arpeggio([440.00, 659.25], 0.06, 0.20, 0.68))
    add_sfx("SW_Heal", _arpeggio([523.25, 659.25, 783.99, 1046.50], 0.07, 0.28, 0.68))
    add_sfx("SW_AscendTransform", _arpeggio([293.66, 440.00, 587.33, 880.00, 1174.66], 0.11, 0.48, 0.86))
    add_sfx("SW_AscensionEnd", _arpeggio([880.00, 587.33, 440.00, 293.66], 0.08, 0.22, 0.64))
    add_sfx("SW_MasteryUp", _arpeggio([587.33, 880.00, 1174.66, 1479.98], 0.08, 0.35, 0.82))
    add_sfx("SW_CombatantDefeated", _sweep_burst(0.48, 280.0, 46.0, 6.2, 1.2, 0.35, 0.28, 0.82))
    add_sfx("SW_VictoryStinger", _arpeggio([587.33, 739.99, 880.00, 1174.66, 1479.98], 0.14, 0.95, 0.85))
    add_sfx("SW_DefeatStinger", _arpeggio([440.00, 392.00, 349.23, 293.66], 0.24, 0.75, 0.76))
    add_sfx("SW_MenuNavigate", _sweep_burst(0.038, 987.77, 880.00, 55.0, 2.0, 0.18, 0.0, 0.46), fade_in_s=0.0005)
    add_sfx("SW_MenuConfirm", _arpeggio([659.25, 987.77], 0.042, 0.09, 0.60), fade_in_s=0.0005)
    add_sfx("SW_MenuBack", _arpeggio([659.25, 493.88], 0.045, 0.09, 0.56), fade_in_s=0.0005)
    # Zero-fade immediate transient click at sample 0 for sub-ms latency calibration accuracy
    add_sfx("SW_CalibrationPulse", _sweep_burst(0.055, 1567.98, 783.99, 48.0, 2.0, 0.35, 0.25, 0.85), fade_in_s=0.0)

    files.update(_generate_music_stems(output_dir))
    return files


if __name__ == "__main__":
    repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
    out_path = os.path.join(repo_root, "Intermediate", "AudioSeed")
    generated = generate_all(out_path)
    print(f"Generated {len(generated)} WAV files in {out_path}")
