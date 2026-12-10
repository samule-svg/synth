# Single source of truth for the #07654 presets. Generates Source/Presets.h:
#
#     python tools/presets.py Source/Presets.h
#
# A preset only lists what differs from the default sound ("Init"); every parameter it does not
# mention goes back to its default when the preset loads. So a preset always sounds the same,
# and adding a new parameter to the plugin never breaks an old preset.
#
# Values are in the units the knobs show: Hz, seconds, cents, dB, and 0..1 for percentages.
# Choices are written by name ("Saw", "LP 24", "Mono"), never by position.
# The test program (tests/) checks every id, range and choice name against the real plugin.
import sys

# parameter ids (see createLayout in Source/PluginProcessor.cpp); choice parameters list their names
CHOICES = {
    'osc1_wave': ['Sine', 'Triangle', 'Saw', 'Square'],
    'osc2_wave': ['Sine', 'Triangle', 'Saw', 'Square'],
    'flt_type': ['LP 24', 'LP 12', 'HP 12', 'BP 12'],
    'lfo_wave': ['Sine', 'Triangle', 'Saw', 'Square', 'S&H'],
    'voice_mode': ['Poly', 'Mono', 'Legato'],
    'smp_loop': ['Off', 'Forward', 'Ping-Pong'],
    'dist_type': ['Soft', 'Hard', 'Tube', 'Fold'],
    'god_tone': ['432 Hz', '174 Hz', '285 Hz', '396 Hz', '417 Hz', '528 Hz', '639 Hz', '741 Hz', '852 Hz', '963 Hz'],
}
IDS = set(CHOICES) | {
    'osc1_on', 'osc1_octave', 'osc1_semi', 'osc1_fine', 'osc1_pw', 'osc1_level',
    'osc2_on', 'osc2_octave', 'osc2_semi', 'osc2_fine', 'osc2_pw', 'osc2_level',
    'uni_voices', 'uni_detune', 'uni_spread', 'sub_level', 'noise_level',
    'flt_cutoff', 'flt_res', 'flt_drive', 'flt_env', 'flt_key', 'flt_vel',
    'fenv_attack', 'fenv_decay', 'fenv_sustain', 'fenv_release',
    'amp_attack', 'amp_decay', 'amp_sustain', 'amp_release', 'amp_vel',
    'lfo_rate', 'lfo_pitch', 'lfo_cutoff', 'lfo_amp', 'lfo_wheel',
    'voice_count', 'glide', 'bend_range', 'master_volume', 'eq_on',
    'smp_on', 'smp_level', 'smp_root', 'smp_tune', 'smp_fine', 'smp_start',
    'smp_loop_start', 'smp_loop_end', 'smp_xfade', 'smp_keytrack',
    're_on', 're_number', 're_depth', 're_speed',
    'lz_on', 'lz_beta', 'lz_angle', 'lz_time',
    'god_a4', 'god_level',
    'st_on', 'st_radius', 'st_dims', 'st_tension', 'st_coupling', 'st_decay', 'st_mix',
    'dist_on', 'dist_inferno', 'dist_drive', 'dist_aggro', 'dist_grit', 'dist_tone', 'dist_mix', 'dist_output',
} | {f'eq{b}_{k}' for b in range(1, 11) for k in ('freq', 'gain', 'q')}
# EQ bands: 1 low shelf (40 Hz), 2-9 bells (90, 180, 350, 700, 1400, 2800, 5000, 8500 Hz), 10 high shelf (14 kHz)

# short names for the dicts below
SAW, SQR, TRI, SIN = 'Saw', 'Square', 'Triangle', 'Sine'

PRESETS = [
 ("INIT", [
  ("Init", {}),
 ]),

 ("BASS", [
  ("Sub Floor",     dict(osc1_wave=SIN, osc1_octave=-1, osc1_level=.9, osc2_on=0, sub_level=.5, flt_cutoff=400, flt_res=.05, flt_env=.1,
                         amp_attack=.002, amp_decay=.5, amp_sustain=1, amp_release=.12, voice_mode='Mono', glide=.03)),
  ("Acid Line",     dict(osc1_octave=-1, osc2_on=0, flt_cutoff=300, flt_res=.78, flt_drive=.35, flt_env=.55, flt_key=.3, flt_vel=.5,
                         fenv_attack=.001, fenv_decay=.22, fenv_sustain=0, fenv_release=.1,
                         amp_attack=.001, amp_decay=.3, amp_sustain=.9, amp_release=.08, amp_vel=.6, voice_mode='Legato', glide=.08)),
  ("Reese",         dict(osc1_octave=-1, osc2_octave=-1, osc2_fine=18, osc2_level=.8, uni_voices=3, uni_detune=.35, uni_spread=.2,
                         sub_level=.3, flt_cutoff=700, flt_res=.2, flt_env=.1, lfo_cutoff=.1, lfo_rate=.3, voice_mode='Mono', glide=.02)),
  ("Pluck Bass",    dict(osc1_wave=SQR, osc1_octave=-1, osc1_pw=.35, osc2_octave=-1, osc2_fine=-5, osc2_level=.4,
                         flt_cutoff=180, flt_res=.3, flt_env=.6, fenv_decay=.18, fenv_sustain=0, fenv_release=.1,
                         amp_decay=.5, amp_sustain=0, amp_release=.12)),
  ("Wobble",        dict(osc1_octave=-1, osc2_wave=SQR, osc2_octave=-1, osc2_level=.6, sub_level=.4,
                         flt_cutoff=300, flt_res=.55, flt_drive=.3, flt_env=0, lfo_cutoff=.55, lfo_rate=3, voice_mode='Mono')),
  ("Square Thump",  dict(osc1_wave=SQR, osc1_octave=-1, osc2_wave=TRI, osc2_octave=-2, osc2_fine=0, osc2_level=.5, sub_level=.6,
                         flt_type='LP 12', flt_cutoff=500, flt_res=.25, flt_env=.4, fenv_decay=.12, fenv_sustain=.1,
                         amp_decay=.4, amp_sustain=.7, amp_release=.1)),
  ("Fat Low",       dict(osc1_octave=-1, osc2_octave=-1, osc2_fine=6, osc2_level=.8, sub_level=.3,
                         flt_cutoff=450, flt_res=.35, flt_drive=.25, flt_env=.3, fenv_decay=.3, fenv_sustain=.2,
                         voice_mode='Mono', glide=.05)),
  ("Dirt Bass",     dict(osc1_octave=-1, osc2_on=0, uni_voices=2, uni_detune=.2, uni_spread=.3, flt_drive=.8,
                         flt_cutoff=1200, flt_res=.2, flt_env=.2, voice_mode='Mono', eq1_freq=80, eq1_gain=3)),
 ]),

 ("LEAD", [
  ("Supersaw Lead", dict(uni_voices=7, uni_detune=.45, uni_spread=.8, osc2_octave=1, osc2_level=.3, osc2_fine=0,
                         flt_cutoff=6000, flt_res=.1, flt_env=.1, amp_attack=.005, amp_decay=.3, amp_sustain=.9, amp_release=.3,
                         voice_count=8, lfo_wheel=.4)),
  ("Square Lead",   dict(osc1_wave=SQR, osc1_pw=.45, osc2_wave=SQR, osc2_fine=8, osc2_level=.5, flt_type='LP 12', flt_cutoff=3500,
                         flt_res=.2, voice_mode='Legato', glide=.06, lfo_rate=5.5, lfo_wheel=.6)),
  ("Scream",        dict(osc2_semi=7, osc2_fine=0, osc2_level=.6, flt_drive=.6, flt_cutoff=2500, flt_res=.55, flt_env=.35,
                         voice_mode='Mono', glide=.04)),
  ("Sine Whistle",  dict(osc1_wave=SIN, osc1_octave=1, osc1_level=.9, osc2_wave=TRI, osc2_octave=1, osc2_fine=4, osc2_level=.3,
                         flt_type='LP 12', flt_cutoff=9000, flt_env=0, voice_mode='Legato', glide=.12,
                         lfo_pitch=.08, lfo_rate=5.5, amp_attack=.02, amp_release=.25)),
  ("Brass Lead",    dict(osc2_fine=5, osc2_level=.7, flt_cutoff=900, flt_res=.15, flt_env=.45, flt_vel=.6,
                         fenv_attack=.06, fenv_decay=.5, fenv_sustain=.4, fenv_release=.3,
                         amp_attack=.03, amp_decay=.4, amp_sustain=.85, amp_release=.2)),
  ("Chip Lead",     dict(osc1_wave=SQR, osc1_pw=.25, osc2_on=0, flt_type='LP 12', flt_cutoff=20000, flt_res=0, flt_env=0, flt_key=0,
                         amp_attack=.001, amp_decay=.1, amp_sustain=.8, amp_release=.05, voice_mode='Mono', lfo_wheel=.5)),
  ("Twin Lead",     dict(osc1_fine=-12, osc2_fine=12, osc2_level=.8, uni_voices=2, uni_detune=.2, uni_spread=.5,
                         flt_cutoff=4000, flt_res=.3, flt_env=.2, voice_mode='Legato', glide=.03)),
  ("Mono Saw Lead", dict(osc2_on=0, sub_level=.3, flt_cutoff=2000, flt_res=.4, flt_env=.3, flt_drive=.2,
                         voice_mode='Mono', glide=.07)),
 ]),

 ("PAD", [
  ("Warm Pad",      dict(osc2_fine=9, uni_voices=3, uni_detune=.3, uni_spread=.7, flt_cutoff=1200, flt_res=.15, flt_env=.15,
                         fenv_attack=.8, fenv_decay=2, fenv_sustain=.6, fenv_release=2,
                         amp_attack=.8, amp_decay=1.5, amp_sustain=.85, amp_release=2.2, lfo_cutoff=.08, lfo_rate=.25)),
  ("Glass Pad",     dict(osc1_wave=TRI, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.4, uni_voices=4, uni_detune=.25,
                         flt_type='LP 12', flt_cutoff=5000, flt_res=.25, flt_env=0,
                         amp_attack=1.2, amp_decay=2, amp_sustain=.8, amp_release=3, lfo_amp=.1, lfo_rate=4,
                         eq10_freq=12000, eq10_gain=3)),
  ("Dark Choir",    dict(osc1_wave=SQR, osc1_pw=.3, uni_voices=5, uni_detune=.35, uni_spread=.9, noise_level=.05,
                         flt_cutoff=700, flt_res=.3, flt_env=.1, amp_attack=1.5, amp_sustain=.9, amp_release=3,
                         lfo_cutoff=.1, lfo_rate=.15)),
  ("String Ensemble", dict(osc2_fine=-8, uni_voices=6, uni_detune=.4, uni_spread=1, flt_type='LP 12', flt_cutoff=3500,
                         flt_res=.05, flt_env=0, amp_attack=.35, amp_decay=1, amp_sustain=.9, amp_release=.8, lfo_wheel=.4)),
  ("Evolving",      dict(osc2_wave=SQR, osc2_octave=1, osc2_pw=.2, osc2_level=.4, uni_voices=3, flt_cutoff=500, flt_res=.5,
                         flt_env=.25, fenv_attack=4, fenv_decay=6, fenv_sustain=.5, fenv_release=4,
                         amp_attack=2, amp_release=4, lfo_wave='Triangle', lfo_cutoff=.2, lfo_rate=.08)),
  ("Air Pad",       dict(osc1_wave=SIN, osc1_level=.4, osc2_on=0, noise_level=.4, flt_type='BP 12', flt_cutoff=2500, flt_res=.6,
                         flt_env=0, lfo_cutoff=.3, lfo_rate=.1, amp_attack=2, amp_sustain=1, amp_release=4)),
  ("Brass Pad",     dict(osc2_fine=6, osc2_level=.8, flt_cutoff=600, flt_env=.4, fenv_attack=.4, fenv_decay=1.5, fenv_sustain=.5,
                         amp_attack=.3, amp_release=1.2, uni_voices=2, uni_detune=.15)),
  ("Frozen Lake",   dict(osc1_wave=TRI, osc1_octave=1, osc2_wave=SIN, osc2_octave=2, osc2_fine=0, osc2_level=.3,
                         uni_voices=4, uni_detune=.15, uni_spread=1, flt_type='HP 12', flt_cutoff=200, flt_res=0, flt_env=0, flt_key=0,
                         amp_attack=3, amp_sustain=1, amp_release=5, lfo_amp=.15, lfo_rate=6)),
 ]),

 ("KEYS", [
  ("Electric Keys", dict(osc1_wave=SIN, osc2_wave=TRI, osc2_octave=1, osc2_fine=0, osc2_level=.25, flt_type='LP 12', flt_cutoff=3000,
                         flt_env=.2, fenv_decay=.8, fenv_sustain=0, amp_attack=.002, amp_decay=2.5, amp_sustain=0, amp_release=.4,
                         amp_vel=.8, lfo_amp=.12, lfo_rate=4.5)),
  ("Organ",         dict(osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.5, sub_level=.4,
                         flt_type='LP 12', flt_cutoff=8000, flt_env=0, flt_key=0, amp_attack=.004, amp_decay=.1, amp_sustain=1,
                         amp_release=.05, amp_vel=0)),
  ("Clav",          dict(osc1_wave=SQR, osc1_pw=.2, osc2_fine=3, osc2_level=.3, flt_type='LP 12', flt_cutoff=1500, flt_res=.35,
                         flt_env=.5, fenv_decay=.25, fenv_sustain=.05, amp_decay=.6, amp_sustain=0, amp_release=.08, amp_vel=.7)),
  ("Soft Keys",     dict(osc1_wave=TRI, osc2_fine=5, osc2_level=.2, flt_cutoff=1800, flt_env=.3, fenv_decay=1.2, fenv_sustain=.1,
                         amp_decay=3, amp_sustain=.2, amp_release=.6)),
  ("Bell Keys",     dict(osc1_wave=SIN, osc2_wave=SIN, osc2_octave=2, osc2_semi=7, osc2_fine=0, osc2_level=.3,
                         flt_type='LP 12', flt_cutoff=12000, flt_env=0, amp_decay=3, amp_sustain=0, amp_release=1.5,
                         eq8_freq=4500, eq8_gain=2)),
  ("Funky Keys",    dict(osc1_wave=SQR, osc1_pw=.4, osc2_on=0, flt_type='LP 12', flt_cutoff=900, flt_res=.5, flt_env=.55,
                         fenv_decay=.15, fenv_sustain=.1, amp_decay=.5, amp_sustain=.5, amp_release=.15)),
  ("Toy Piano",     dict(osc1_wave=TRI, osc1_octave=1, osc2_wave=SQR, osc2_octave=2, osc2_fine=0, osc2_level=.2,
                         flt_type='LP 12', flt_cutoff=6000, flt_env=0, amp_decay=.7, amp_sustain=0, amp_release=.3)),
  ("Vintage Poly",  dict(osc2_wave=SQR, osc2_fine=4, osc2_level=.6, flt_cutoff=1500, flt_res=.2, flt_env=.25,
                         fenv_decay=.6, fenv_sustain=.3, amp_attack=.01, amp_decay=1, amp_sustain=.7, amp_release=.5,
                         lfo_pitch=.03, lfo_rate=.5)),
 ]),

 ("PIANO", [
  # Pianos and electric pianos built from the synth: a hammer-fast attack, a long decay to silence, a filter
  # envelope that makes each note start bright and mellow as it fades, brightness that follows velocity and pitch.
  ("Concert Grand",       dict(osc1_level=.55, osc2_wave=TRI, osc2_fine=2, osc2_level=.6, uni_voices=2, uni_detune=.03, uni_spread=.5,
                               flt_cutoff=900, flt_res=.05, flt_env=.45, flt_key=.8, flt_vel=.65,
                               fenv_attack=.001, fenv_decay=1.6, fenv_sustain=.05, fenv_release=.5,
                               amp_attack=.001, amp_decay=5.5, amp_sustain=0, amp_release=.45, amp_vel=.7, eq9_gain=2)),
  ("Bright Studio Grand", dict(osc1_level=.6, osc2_wave=TRI, osc2_fine=3, osc2_level=.5, uni_voices=2, uni_detune=.04, uni_spread=.6,
                               flt_cutoff=1600, flt_res=.08, flt_env=.4, flt_key=.8, flt_vel=.6,
                               fenv_attack=.001, fenv_decay=1.2, fenv_sustain=.08, fenv_release=.4,
                               amp_attack=.001, amp_decay=4.5, amp_sustain=0, amp_release=.4, amp_vel=.65, eq8_gain=2)),
  ("Upright",             dict(osc1_level=.5, osc2_fine=5, osc2_level=.4, flt_cutoff=700, flt_res=.1, flt_env=.4, flt_key=.8, flt_vel=.6,
                               fenv_attack=.001, fenv_decay=.9, fenv_sustain=.05, fenv_release=.3,
                               amp_attack=.001, amp_decay=3.5, amp_sustain=0, amp_release=.35, amp_vel=.7, eq3_gain=2, eq10_gain=-2)),
  ("Honky-Tonk",          dict(master_volume=-8, osc1_fine=-14, osc2_fine=14, osc2_level=.7, flt_cutoff=1200, flt_res=.05, flt_env=.35, flt_key=.7, flt_vel=.5,
                               fenv_attack=.001, fenv_decay=.8, fenv_sustain=.1, fenv_release=.3,
                               amp_attack=.001, amp_decay=3, amp_sustain=0, amp_release=.3, amp_vel=.6, eq6_gain=2)),
  ("Electric Grand",      dict(master_volume=0, osc1_level=.5, osc2_wave=SQR, osc2_octave=1, osc2_fine=4, osc2_level=.2, uni_voices=2, uni_detune=.08, uni_spread=.7,
                               flt_cutoff=1500, flt_res=.15, flt_env=.35, flt_key=.7, flt_vel=.6,
                               fenv_attack=.001, fenv_decay=.6, fenv_sustain=.1, fenv_release=.3,
                               amp_attack=.001, amp_decay=3, amp_sustain=0, amp_release=.3, amp_vel=.65, eq7_gain=3)),
  ("Tine Electric Piano", dict(master_volume=-3, osc1_wave=SIN, osc1_level=.9, osc2_wave=TRI, osc2_octave=1, osc2_fine=0, osc2_level=.35,
                               flt_type='LP 12', flt_cutoff=600, flt_res=.2, flt_drive=.15, flt_env=.5, flt_key=.6, flt_vel=.8,
                               fenv_attack=.001, fenv_decay=.35, fenv_sustain=.15, fenv_release=.3,
                               amp_attack=.001, amp_decay=4, amp_sustain=.15, amp_release=.35, amp_vel=.75,
                               lfo_amp=.25, lfo_rate=4.2)),
  ("Reed Electric Piano", dict(master_volume=0, osc1_wave=SQR, osc1_pw=.42, osc1_level=.5, osc2_fine=3, osc2_level=.35,
                               flt_type='LP 12', flt_cutoff=700, flt_res=.15, flt_drive=.35, flt_env=.45, flt_key=.6, flt_vel=.8,
                               fenv_attack=.001, fenv_decay=.5, fenv_sustain=.2, fenv_release=.25,
                               amp_attack=.001, amp_decay=2.5, amp_sustain=.25, amp_release=.2, amp_vel=.7,
                               lfo_amp=.12, lfo_rate=5.5)),
  ("House Piano",         dict(master_volume=-1, osc1_level=.6, osc2_wave=SQR, osc2_octave=1, osc2_pw=.3, osc2_fine=0, osc2_level=.35,
                               uni_voices=2, uni_detune=.1, uni_spread=.6, flt_cutoff=1800, flt_res=.1, flt_env=.45, flt_key=.6, flt_vel=.5,
                               fenv_attack=.001, fenv_decay=.35, fenv_sustain=.15, fenv_release=.25,
                               amp_attack=.001, amp_decay=1.2, amp_sustain=.2, amp_release=.25, amp_vel=.5, eq8_gain=3, eq2_gain=-2)),
  ("Felt Piano",          dict(osc1_wave=TRI, osc1_level=.9, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.2, noise_level=.02,
                               flt_type='LP 12', flt_cutoff=900, flt_env=.2, flt_key=.7, flt_vel=.5,
                               fenv_attack=.002, fenv_decay=1, fenv_sustain=.1, fenv_release=.5,
                               amp_attack=.006, amp_decay=4, amp_sustain=0, amp_release=.6, amp_vel=.6, eq9_gain=-3, eq10_gain=-4)),
  ("Lo-Fi Piano",         dict(osc1_wave=TRI, osc2_fine=6, osc2_level=.25, noise_level=.04, flt_cutoff=1100, flt_env=.3, flt_key=.7, flt_vel=.5,
                               fenv_attack=.001, fenv_decay=.7, fenv_sustain=.1, fenv_release=.3,
                               amp_attack=.001, amp_decay=2.5, amp_sustain=.1, amp_release=.4, amp_vel=.6,
                               lfo_wave='Triangle', lfo_pitch=.07, lfo_rate=.7, eq3_gain=2, eq10_freq=9000, eq10_gain=-8)),
 ]),

 ("PIPE ORGAN", [
  # Pipe organs: steady tone while the key is held, no velocity (like the real instrument), a short "chiff"
  # (a burst of brightness from the filter envelope) as each pipe speaks, and a release like the church dying away.
  # Names follow the stops: 8' is the written pitch, 16' an octave below, 4' an octave above.
  ("Principal 8'",        dict(osc1_wave=TRI, osc1_level=.7, osc2_wave=SQR, osc2_fine=0, osc2_level=.15, noise_level=.03,
                               flt_type='LP 12', flt_cutoff=2200, flt_env=.15, flt_key=1, flt_vel=0,
                               fenv_attack=.001, fenv_decay=.08, fenv_sustain=0, fenv_release=.2,
                               amp_attack=.04, amp_decay=.1, amp_sustain=1, amp_release=.35, amp_vel=0)),
  ("Flute 8'",            dict(master_volume=-8, osc1_wave=SIN, osc1_level=.8, osc2_wave=TRI, osc2_octave=1, osc2_fine=0, osc2_level=.12, noise_level=.05,
                               flt_type='LP 12', flt_cutoff=2500, flt_env=.2, flt_key=1, flt_vel=0,
                               fenv_attack=.001, fenv_decay=.06, fenv_sustain=0, fenv_release=.2,
                               amp_attack=.06, amp_decay=.1, amp_sustain=1, amp_release=.3, amp_vel=0)),
  ("Bourdon 16'",         dict(master_volume=-8, osc1_wave=SIN, osc1_octave=-1, osc1_level=.8, osc2_wave=TRI, osc2_fine=0, osc2_level=.3, noise_level=.02,
                               flt_type='LP 12', flt_cutoff=1500, flt_env=.1, flt_key=1, flt_vel=0,
                               fenv_attack=.001, fenv_decay=.1, fenv_sustain=0, fenv_release=.2,
                               amp_attack=.08, amp_decay=.1, amp_sustain=1, amp_release=.4, amp_vel=0)),
  ("Diapason Chorus",     dict(master_volume=-8, osc1_wave=TRI, osc1_level=.6, osc2_wave=TRI, osc2_octave=1, osc2_fine=0, osc2_level=.4, sub_level=.2,
                               uni_voices=2, uni_detune=.02, uni_spread=.6, noise_level=.02,
                               flt_type='LP 12', flt_cutoff=3000, flt_env=.12, flt_key=1, flt_vel=0,
                               fenv_attack=.001, fenv_decay=.08, fenv_sustain=0, fenv_release=.2,
                               amp_attack=.05, amp_decay=.1, amp_sustain=1, amp_release=.45, amp_vel=0)),
  ("Full Plenum",         dict(osc1_level=.5, osc2_wave=SQR, osc2_octave=1, osc2_fine=0, osc2_level=.35, sub_level=.35,
                               uni_voices=3, uni_detune=.04, uni_spread=.8, flt_cutoff=3500, flt_env=.1, flt_key=1, flt_vel=0,
                               fenv_attack=.001, fenv_decay=.1, fenv_sustain=0, fenv_release=.2,
                               amp_attack=.05, amp_decay=.1, amp_sustain=1, amp_release=.6, amp_vel=0, eq1_gain=3, eq9_gain=2)),
  ("Mixture",             dict(master_volume=-8, osc1_wave=SQR, osc1_level=.5, osc2_wave=TRI, osc2_octave=1, osc2_semi=7, osc2_fine=0, osc2_level=.35,
                               uni_voices=2, uni_detune=.03, uni_spread=.7, flt_type='LP 12', flt_cutoff=5000, flt_env=.1, flt_key=1, flt_vel=0,
                               fenv_attack=.001, fenv_decay=.06, fenv_sustain=0, fenv_release=.2,
                               amp_attack=.04, amp_decay=.1, amp_sustain=1, amp_release=.5, amp_vel=0, eq8_gain=2)),
  ("Trumpet 8'",          dict(osc1_level=.7, osc2_fine=3, osc2_level=.4, flt_cutoff=1400, flt_res=.2, flt_drive=.15, flt_env=.25, flt_key=1, flt_vel=0,
                               fenv_attack=.02, fenv_decay=.15, fenv_sustain=.6, fenv_release=.2,
                               amp_attack=.05, amp_decay=.1, amp_sustain=1, amp_release=.35, amp_vel=0)),
  ("Vox Humana",          dict(master_volume=2, osc1_level=.5, osc2_wave=SQR, osc2_pw=.3, osc2_fine=0, osc2_level=.3,
                               flt_type='LP 12', flt_cutoff=900, flt_res=.3, flt_env=0, flt_key=1, flt_vel=0,
                               amp_attack=.08, amp_decay=.1, amp_sustain=1, amp_release=.4, amp_vel=0,
                               lfo_amp=.25, lfo_pitch=.03, lfo_rate=6.5)),
  ("Cathedral Tutti",     dict(master_volume=-8, osc1_level=.5, osc2_octave=1, osc2_fine=0, osc2_level=.35, sub_level=.5,
                               uni_voices=4, uni_detune=.05, uni_spread=1, flt_cutoff=4500, flt_env=.08, flt_key=1, flt_vel=0,
                               fenv_attack=.001, fenv_decay=.12, fenv_sustain=0, fenv_release=.3,
                               amp_attack=.08, amp_decay=.1, amp_sustain=1, amp_release=1.2, amp_vel=0,
                               eq1_freq=50, eq1_gain=4, eq10_gain=2)),
  ("Voix Celeste",        dict(master_volume=-8, osc1_wave=TRI, osc1_level=.7, osc2_wave=TRI, osc2_fine=6, osc2_level=.7,
                               flt_type='LP 12', flt_cutoff=2500, flt_env=.08, flt_key=1, flt_vel=0,
                               fenv_attack=.001, fenv_decay=.08, fenv_sustain=0, fenv_release=.2,
                               amp_attack=.1, amp_decay=.1, amp_sustain=1, amp_release=.5, amp_vel=0)),
 ]),

 ("DRIVE", [
  # The DRIVE section on (INFERNO off): saturation, crunch, fuzz, folding and bit-crushing.
  # Basses
  ("Tape Bass",          dict(master_volume=-7.0, osc1_octave=-1, osc2_on=0, sub_level=.4, flt_cutoff=600, flt_res=.1, flt_env=.25, voice_mode='Mono', glide=.02,
                              dist_on=1, dist_type='Soft', dist_drive=.45, dist_aggro=0, dist_tone=6000)),
  ("Growl Bass",         dict(master_volume=-7.0, osc1_octave=-1, osc2_wave=SQR, osc2_octave=-1, osc2_level=.6, flt_cutoff=500, flt_res=.35, flt_env=.35,
                              fenv_decay=.25, fenv_sustain=.2, voice_mode='Mono', dist_on=1, dist_type='Tube', dist_drive=.6, dist_aggro=.5, dist_tone=5000)),
  ("Fuzz Bass",          dict(master_volume=-7.5, osc1_wave=SQR, osc1_octave=-1, osc2_on=0, sub_level=.3, flt_cutoff=900, flt_env=.2, voice_mode='Mono',
                              dist_on=1, dist_type='Hard', dist_drive=.7, dist_aggro=.2, dist_tone=4000)),
  ("Fold Bass",          dict(master_volume=-8.5, osc1_wave=SIN, osc1_octave=-1, osc2_on=0, flt_cutoff=8000, flt_env=0, voice_mode='Mono', glide=.03,
                              dist_on=1, dist_type='Fold', dist_drive=.55, dist_aggro=0, dist_tone=7000, lfo_wave='Triangle', lfo_cutoff=0)),
  ("Grit Sub",           dict(master_volume=-7.5, osc1_wave=SIN, osc1_octave=-1, osc2_on=0, sub_level=.5, flt_cutoff=2000, flt_env=0, voice_mode='Mono',
                              dist_on=1, dist_type='Soft', dist_drive=.5, dist_grit=.45, dist_tone=3000)),
  ("Overdrive Reese",    dict(master_volume=-6.5, osc1_octave=-1, osc2_octave=-1, osc2_fine=18, osc2_level=.8, uni_voices=3, uni_detune=.35, uni_spread=.3,
                              flt_cutoff=900, flt_res=.2, voice_mode='Mono', glide=.02, dist_on=1, dist_type='Tube', dist_drive=.5, dist_aggro=.3, dist_tone=5000)),
  ("Crunch Pluck Bass",  dict(master_volume=-7.5, osc1_wave=SQR, osc1_octave=-1, osc1_pw=.35, osc2_octave=-1, osc2_level=.4, flt_cutoff=250, flt_res=.3, flt_env=.6,
                              fenv_decay=.18, fenv_sustain=0, amp_decay=.5, amp_sustain=0, amp_release=.12,
                              dist_on=1, dist_type='Hard', dist_drive=.5, dist_aggro=.4, dist_tone=6000)),
  ("Driven Acid",        dict(master_volume=-5.0, osc1_octave=-1, osc2_on=0, flt_cutoff=350, flt_res=.75, flt_env=.55, flt_key=.3, flt_vel=.5,
                              fenv_attack=.001, fenv_decay=.22, fenv_sustain=0, fenv_release=.1, amp_attack=.001, amp_decay=.3, amp_sustain=.9,
                              amp_release=.08, voice_mode='Legato', glide=.08, dist_on=1, dist_type='Tube', dist_drive=.55, dist_aggro=.35)),
  # Leads
  ("Tube Lead",          dict(master_volume=-6.5, osc2_fine=7, osc2_level=.6, flt_cutoff=2500, flt_res=.2, flt_env=.2, voice_mode='Legato', glide=.05,
                              dist_on=1, dist_type='Tube', dist_drive=.5, dist_aggro=.3, dist_tone=7000, lfo_wheel=.5)),
  ("Crunch Lead",        dict(master_volume=-10.0, osc1_wave=SQR, osc1_pw=.4, osc2_fine=-6, osc2_level=.5, flt_cutoff=3000, flt_res=.15, voice_mode='Mono', glide=.04,
                              dist_on=1, dist_type='Hard', dist_drive=.55, dist_aggro=.4, dist_tone=6000)),
  ("Fold Lead",          dict(master_volume=-7.0, osc1_wave=TRI, osc2_on=0, flt_cutoff=12000, flt_env=0, voice_mode='Legato', glide=.06,
                              dist_on=1, dist_type='Fold', dist_drive=.6, dist_aggro=.2, dist_tone=8000, lfo_wheel=.5)),
  ("Bitcrush Lead",      dict(master_volume=-8.0, osc1_wave=SQR, osc1_pw=.3, osc2_on=0, flt_type='LP 12', flt_cutoff=8000, flt_env=0, voice_mode='Mono',
                              dist_on=1, dist_type='Soft', dist_drive=.3, dist_grit=.6, dist_tone=9000)),
  ("Overdrive Square",   dict(master_volume=-7.5, osc1_wave=SQR, osc2_wave=SQR, osc2_octave=-1, osc2_level=.4, flt_cutoff=2200, flt_res=.25, flt_env=.15,
                              voice_mode='Legato', glide=.05, dist_on=1, dist_type='Soft', dist_drive=.65, dist_aggro=.25, dist_tone=6000)),
  ("Saturated Fifths",   dict(master_volume=-5.5, osc2_semi=7, osc2_fine=0, osc2_level=.7, flt_cutoff=2800, flt_res=.2, flt_env=.25, voice_mode='Mono', glide=.04,
                              dist_on=1, dist_type='Tube', dist_drive=.6, dist_aggro=.2, dist_tone=6500)),
  ("Hot Whistle",        dict(master_volume=-8.5, osc1_wave=SIN, osc1_octave=1, osc2_on=0, flt_cutoff=10000, flt_env=0, voice_mode='Legato', glide=.1,
                              lfo_pitch=.08, lfo_rate=5.5, dist_on=1, dist_type='Soft', dist_drive=.6, dist_aggro=.6, dist_tone=8000)),
  ("Driven Supersaw",    dict(master_volume=-9.5, uni_voices=7, uni_detune=.45, uni_spread=.8, osc2_octave=1, osc2_level=.3, osc2_fine=0, flt_cutoff=7000, flt_env=.1,
                              voice_count=8, dist_on=1, dist_type='Soft', dist_drive=.4, dist_aggro=.2, dist_tone=9000)),
  # Keys
  ("Driven Tine EP",     dict(master_volume=-7.5, osc1_wave=SIN, osc1_level=.9, osc2_wave=TRI, osc2_octave=1, osc2_fine=0, osc2_level=.35, flt_type='LP 12',
                              flt_cutoff=700, flt_res=.2, flt_env=.5, flt_key=.6, flt_vel=.8, fenv_decay=.35, fenv_sustain=.15,
                              amp_attack=.001, amp_decay=4, amp_sustain=.15, amp_release=.35, amp_vel=.75, lfo_amp=.2, lfo_rate=4.2,
                              dist_on=1, dist_type='Tube', dist_drive=.45, dist_aggro=.3, dist_tone=6000)),
  ("Crunchy Reed EP",    dict(master_volume=-8.5, osc1_wave=SQR, osc1_pw=.42, osc1_level=.5, osc2_fine=3, osc2_level=.35, flt_type='LP 12', flt_cutoff=800, flt_res=.15,
                              flt_env=.45, flt_vel=.8, fenv_decay=.5, fenv_sustain=.2, amp_decay=2.5, amp_sustain=.25, amp_release=.2, amp_vel=.7,
                              dist_on=1, dist_type='Hard', dist_drive=.4, dist_aggro=.3, dist_tone=5000)),
  ("Overdrive Organ",    dict(master_volume=-7.5, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.5, sub_level=.4, flt_type='LP 12',
                              flt_cutoff=8000, flt_env=0, flt_key=0, amp_attack=.004, amp_sustain=1, amp_release=.05, amp_vel=0,
                              lfo_amp=.1, lfo_rate=6.5, dist_on=1, dist_type='Tube', dist_drive=.55, dist_aggro=.2, dist_tone=5000)),
  ("Distorted Clav",     dict(master_volume=-7.5, osc1_wave=SQR, osc1_pw=.2, osc2_fine=3, osc2_level=.3, flt_type='LP 12', flt_cutoff=1500, flt_res=.35, flt_env=.5,
                              fenv_decay=.25, fenv_sustain=.05, amp_decay=.6, amp_sustain=0, amp_release=.08, amp_vel=.7,
                              dist_on=1, dist_type='Hard', dist_drive=.5, dist_aggro=.5, dist_tone=7000)),
  ("Lo-Fi Crush Keys",   dict(master_volume=-7.5, osc1_wave=TRI, osc2_fine=6, osc2_level=.25, flt_cutoff=1500, flt_env=.3, fenv_decay=.7, fenv_sustain=.1,
                              amp_decay=2.5, amp_sustain=.1, amp_release=.4, amp_vel=.6, lfo_wave='Triangle', lfo_pitch=.07, lfo_rate=.7,
                              dist_on=1, dist_type='Soft', dist_drive=.3, dist_grit=.5, dist_tone=4500)),
  # Pads
  ("Saturated Pad",      dict(master_volume=-9.0, osc2_fine=9, uni_voices=3, uni_detune=.3, uni_spread=.7, flt_cutoff=1500, flt_env=.15, fenv_attack=.8, fenv_decay=2,
                              fenv_sustain=.6, amp_attack=.8, amp_decay=1.5, amp_sustain=.85, amp_release=2.2,
                              dist_on=1, dist_type='Soft', dist_drive=.5, dist_tone=6000)),
  ("Tape Strings",       dict(master_volume=-9.0, osc2_fine=-8, uni_voices=6, uni_detune=.4, uni_spread=1, flt_type='LP 12', flt_cutoff=4000, flt_env=0,
                              amp_attack=.35, amp_decay=1, amp_sustain=.9, amp_release=.8, lfo_wave='Triangle', lfo_pitch=.05, lfo_rate=.5,
                              dist_on=1, dist_type='Tube', dist_drive=.35, dist_tone=7000)),
  ("Crushed Choir",      dict(master_volume=-10.0, osc1_wave=SQR, osc1_pw=.3, uni_voices=5, uni_detune=.35, uni_spread=.9, flt_cutoff=900, flt_res=.3, flt_env=.1,
                              amp_attack=1.2, amp_sustain=.9, amp_release=2.5, dist_on=1, dist_type='Soft', dist_drive=.35, dist_grit=.55, dist_tone=5000)),
  ("Folded Glass",       dict(master_volume=-9.5, osc1_wave=TRI, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.4, uni_voices=4, uni_detune=.2, uni_spread=.8,
                              flt_type='LP 12', flt_cutoff=6000, flt_env=0, amp_attack=1, amp_sustain=.8, amp_release=3,
                              lfo_wave='Triangle', lfo_amp=.1, lfo_rate=.3, dist_on=1, dist_type='Fold', dist_drive=.35, dist_tone=9000, dist_mix=.7)),
  # Plucks and effects
  ("Bit Pluck",          dict(master_volume=-7.5, osc1_wave=SQR, osc2_on=0, flt_cutoff=1500, flt_res=.3, flt_env=.5, fenv_decay=.2, fenv_sustain=0,
                              amp_decay=.4, amp_sustain=0, amp_release=.2, dist_on=1, dist_type='Soft', dist_drive=.3, dist_grit=.65, dist_tone=8000)),
  ("Tube Pluck",         dict(master_volume=-6.5, osc2_fine=8, osc2_level=.6, flt_cutoff=500, flt_res=.25, flt_env=.6, fenv_decay=.25, fenv_sustain=0,
                              amp_decay=.5, amp_sustain=0, amp_release=.3, dist_on=1, dist_type='Tube', dist_drive=.55, dist_aggro=.3, dist_tone=7000)),
  ("Fold Bells",         dict(master_volume=-9.0, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=2, osc2_semi=7, osc2_fine=0, osc2_level=.3, flt_type='LP 12', flt_cutoff=12000,
                              flt_env=0, amp_decay=2.5, amp_sustain=0, amp_release=1.2, dist_on=1, dist_type='Fold', dist_drive=.45, dist_tone=10000)),
  ("Grit Sweep",         dict(master_volume=-1.0, osc1_on=0, osc2_on=0, noise_level=.8, flt_type='BP 12', flt_cutoff=600, flt_res=.6, flt_env=0, flt_key=0,
                              lfo_wave='Triangle', lfo_cutoff=.5, lfo_rate=.15, amp_attack=.5, amp_sustain=1, amp_release=1.5,
                              dist_on=1, dist_type='Hard', dist_drive=.4, dist_grit=.5, dist_tone=7000)),
  ("Crushed Arp",        dict(master_volume=-4.5, osc1_wave=SQR, osc1_pw=.3, osc2_on=0, flt_type='LP 12', flt_cutoff=900, flt_res=.55, flt_env=.5, fenv_decay=.09,
                              fenv_sustain=0, amp_decay=.15, amp_sustain=0, amp_release=.08, dist_on=1, dist_type='Hard', dist_drive=.35, dist_grit=.4)),
 ]),

 ("INFERNO", [
  # The DRIVE section with INFERNO: a second, rectifying stage. High gain, octave-up fuzz, tight lows.
  # Basses
  ("Hellfire Bass",      dict(master_volume=-8.5, osc1_octave=-1, osc2_wave=SQR, osc2_octave=-1, osc2_level=.6, sub_level=.3, flt_cutoff=700, flt_res=.3, flt_env=.3,
                              voice_mode='Mono', glide=.02, dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.5, dist_aggro=.4, dist_tone=5000)),
  ("Brimstone",          dict(master_volume=-8.0, osc1_octave=-1, osc2_on=0, sub_level=.5, flt_cutoff=500, flt_res=.2, flt_env=.25, voice_mode='Mono',
                              dist_on=1, dist_inferno=1, dist_type='Hard', dist_drive=.45, dist_aggro=.3, dist_tone=4000)),
  ("Magma Reese",        dict(master_volume=-8.0, osc1_octave=-1, osc2_octave=-1, osc2_fine=20, osc2_level=.8, uni_voices=3, uni_detune=.4, uni_spread=.3,
                              flt_cutoff=800, flt_res=.25, voice_mode='Mono', glide=.02, lfo_cutoff=.12, lfo_rate=.25,
                              dist_on=1, dist_inferno=1, dist_type='Soft', dist_drive=.5, dist_aggro=.3, dist_tone=5000)),
  ("Lava Sub",           dict(master_volume=-7.5, osc1_wave=SIN, osc1_octave=-1, osc2_on=0, sub_level=.6, flt_cutoff=3000, flt_env=0, voice_mode='Mono', glide=.03,
                              dist_on=1, dist_inferno=1, dist_type='Soft', dist_drive=.55, dist_aggro=.2, dist_tone=3000)),
  ("Molten Acid",        dict(master_volume=-7.5, osc1_octave=-1, osc2_on=0, flt_cutoff=300, flt_res=.8, flt_env=.6, flt_key=.3, flt_vel=.5,
                              fenv_attack=.001, fenv_decay=.2, fenv_sustain=0, fenv_release=.1, amp_attack=.001, amp_decay=.3, amp_sustain=.9,
                              amp_release=.08, voice_mode='Legato', glide=.08, dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.45, dist_aggro=.4)),
  ("Hellhound Growl",    dict(master_volume=-8.5, osc1_octave=-1, osc2_wave=SQR, osc2_octave=-1, osc2_level=.6, flt_cutoff=400, flt_res=.5, flt_env=0, voice_mode='Mono',
                              lfo_cutoff=.45, lfo_rate=3, dist_on=1, dist_inferno=1, dist_type='Hard', dist_drive=.5, dist_aggro=.5, dist_tone=5000)),
  ("Kiln Bass",          dict(master_volume=-6.0, osc1_wave=SQR, osc1_octave=-1, osc1_pw=.3, osc2_octave=-1, osc2_level=.4, flt_cutoff=220, flt_res=.35, flt_env=.6,
                              fenv_decay=.2, fenv_sustain=.05, amp_decay=.6, amp_sustain=0, amp_release=.12,
                              dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.45, dist_aggro=.3, dist_tone=6000)),
  ("Volcano",            dict(master_volume=-8.0, osc1_octave=-2, osc2_octave=-1, osc2_fine=4, osc2_level=.7, sub_level=.3, flt_cutoff=600, flt_res=.3, flt_env=.4,
                              fenv_attack=.3, fenv_decay=1.5, fenv_sustain=.4, voice_mode='Mono',
                              dist_on=1, dist_inferno=1, dist_type='Fold', dist_drive=.4, dist_aggro=.2, dist_tone=4500)),
  # Leads
  ("Inferno Lead",       dict(master_volume=-8.0, osc2_fine=7, osc2_level=.6, flt_cutoff=3000, flt_res=.2, flt_env=.2, voice_mode='Legato', glide=.05, lfo_wheel=.5,
                              dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.5, dist_aggro=.3, dist_tone=6500)),
  ("Pyre Lead",          dict(master_volume=-8.5, osc1_wave=SQR, osc1_pw=.4, osc2_fine=-6, osc2_level=.5, flt_cutoff=2800, flt_res=.2, voice_mode='Mono', glide=.04,
                              dist_on=1, dist_inferno=1, dist_type='Hard', dist_drive=.5, dist_aggro=.4, dist_tone=6000)),
  ("Dragon Breath",      dict(master_volume=-7.5, osc2_semi=7, osc2_fine=0, osc2_level=.6, noise_level=.1, flt_cutoff=2500, flt_res=.3, flt_env=.3,
                              fenv_attack=.05, fenv_decay=.6, fenv_sustain=.4, voice_mode='Mono', glide=.06,
                              dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.55, dist_aggro=.5, dist_tone=5500)),
  ("Blaze Saw",          dict(master_volume=-8.5, osc2_fine=10, osc2_level=.8, uni_voices=2, uni_detune=.15, uni_spread=.5, flt_cutoff=4000, flt_res=.15, flt_env=.15,
                              voice_mode='Legato', glide=.03, dist_on=1, dist_inferno=1, dist_type='Soft', dist_drive=.55, dist_aggro=.3, dist_tone=7000)),
  ("Firestorm Supersaw", dict(master_volume=-8.5, uni_voices=7, uni_detune=.45, uni_spread=.8, osc2_octave=1, osc2_level=.3, osc2_fine=0, flt_cutoff=7000, flt_env=.1,
                              voice_count=8, dist_on=1, dist_inferno=1, dist_type='Soft', dist_drive=.4, dist_aggro=.2, dist_tone=8000)),
  ("Torch Fuzz",         dict(master_volume=-8.5, osc1_wave=SQR, osc2_wave=SQR, osc2_octave=-1, osc2_level=.4, flt_cutoff=2500, flt_res=.2, voice_mode='Legato', glide=.04,
                              lfo_wheel=.6, dist_on=1, dist_inferno=1, dist_type='Hard', dist_drive=.6, dist_aggro=.3, dist_tone=5000)),
  ("Solar Flare",        dict(master_volume=-8.5, osc1_wave=SIN, osc1_octave=1, osc2_wave=TRI, osc2_octave=1, osc2_fine=5, osc2_level=.4, flt_cutoff=10000, flt_env=0,
                              voice_mode='Legato', glide=.1, lfo_pitch=.08, lfo_rate=5.5,
                              dist_on=1, dist_inferno=1, dist_type='Fold', dist_drive=.45, dist_aggro=.3, dist_tone=7500)),
  ("Flamethrower",       dict(master_volume=-7.0, osc1_wave=SQR, osc1_pw=.25, osc2_semi=12, osc2_fine=0, osc2_level=.4, flt_cutoff=3500, flt_res=.4, flt_env=.3,
                              voice_mode='Mono', glide=.03, dist_on=1, dist_inferno=1, dist_type='Hard', dist_drive=.55, dist_aggro=.6, dist_tone=6000)),
  # Keys
  ("Ash Keys",           dict(master_volume=-7.0, osc1_wave=TRI, osc2_fine=5, osc2_level=.3, flt_cutoff=1500, flt_env=.3, fenv_decay=1, fenv_sustain=.1,
                              amp_decay=3, amp_sustain=.15, amp_release=.5, amp_vel=.6,
                              dist_on=1, dist_inferno=1, dist_type='Soft', dist_drive=.35, dist_aggro=.2, dist_tone=5000)),
  ("Burning Organ",      dict(master_volume=-8.0, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.5, sub_level=.4, flt_type='LP 12',
                              flt_cutoff=7000, flt_env=0, flt_key=0, amp_attack=.004, amp_sustain=1, amp_release=.05, amp_vel=0,
                              lfo_amp=.12, lfo_rate=6.5, dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.5, dist_aggro=.3, dist_tone=5000)),
  ("Charred Clav",       dict(master_volume=-7.0, osc1_wave=SQR, osc1_pw=.2, osc2_fine=3, osc2_level=.3, flt_type='LP 12', flt_cutoff=1400, flt_res=.35, flt_env=.5,
                              fenv_decay=.25, fenv_sustain=.05, amp_decay=.6, amp_sustain=0, amp_release=.08, amp_vel=.7,
                              dist_on=1, dist_inferno=1, dist_type='Hard', dist_drive=.45, dist_aggro=.4, dist_tone=6000)),
  ("Scorched EP",        dict(master_volume=-8.0, osc1_wave=SIN, osc1_level=.9, osc2_wave=TRI, osc2_octave=1, osc2_fine=0, osc2_level=.35, flt_type='LP 12',
                              flt_cutoff=700, flt_res=.2, flt_env=.5, flt_vel=.8, fenv_decay=.35, fenv_sustain=.15,
                              amp_decay=4, amp_sustain=.15, amp_release=.35, amp_vel=.75, lfo_amp=.2, lfo_rate=4.2,
                              dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.4, dist_aggro=.3, dist_tone=5000)),
  # Pads and drones
  ("Wildfire Pad",       dict(master_volume=-8.0, osc2_fine=9, uni_voices=3, uni_detune=.3, uni_spread=.8, flt_cutoff=1500, flt_env=.15, fenv_attack=.8, fenv_decay=2,
                              fenv_sustain=.6, amp_attack=.8, amp_decay=1.5, amp_sustain=.85, amp_release=2.2,
                              dist_on=1, dist_inferno=1, dist_type='Soft', dist_drive=.4, dist_tone=5500, dist_mix=.8)),
  ("Cinder Choir",       dict(master_volume=-8.0, osc1_wave=SQR, osc1_pw=.3, uni_voices=5, uni_detune=.35, uni_spread=.9, flt_cutoff=900, flt_res=.3, flt_env=.1,
                              amp_attack=1.2, amp_sustain=.9, amp_release=2.5, lfo_cutoff=.1, lfo_rate=.15,
                              dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.35, dist_tone=4500)),
  ("Furnace Drone",      dict(master_volume=-7.5, osc1_octave=-2, osc2_octave=-1, osc2_fine=3, osc2_level=.7, uni_voices=3, flt_cutoff=400, flt_res=.6, flt_env=0,
                              lfo_cutoff=.3, lfo_rate=.05, amp_attack=2, amp_sustain=1, amp_release=5, voice_mode='Mono',
                              dist_on=1, dist_inferno=1, dist_type='Soft', dist_drive=.5, dist_aggro=.3, dist_tone=4000)),
  ("Smoke Signal",       dict(master_volume=-7.0, osc1_wave=TRI, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.3, noise_level=.1, flt_type='LP 12', flt_cutoff=3000,
                              flt_env=0, amp_attack=1.5, amp_sustain=.9, amp_release=3, lfo_wave='Triangle', lfo_amp=.15, lfo_rate=.2,
                              dist_on=1, dist_inferno=1, dist_type='Fold', dist_drive=.3, dist_grit=.3, dist_tone=6000, dist_mix=.7)),
  # Plucks, stabs and effects
  ("Ember Pluck",        dict(master_volume=-7.5, osc2_fine=8, osc2_level=.6, flt_cutoff=500, flt_res=.25, flt_env=.6, fenv_decay=.25, fenv_sustain=0,
                              amp_decay=.5, amp_sustain=0, amp_release=.3, dist_on=1, dist_inferno=1, dist_type='Tube', dist_drive=.45, dist_tone=6000)),
  ("Napalm Stab",        dict(master_volume=-7.0, uni_voices=5, uni_detune=.4, uni_spread=.8, flt_cutoff=1400, flt_res=.2, flt_env=.4, fenv_decay=.2, fenv_sustain=0,
                              amp_decay=.3, amp_sustain=0, amp_release=.15, dist_on=1, dist_inferno=1, dist_type='Hard', dist_drive=.5, dist_aggro=.3, dist_tone=6500)),
  ("Sulfur Bells",       dict(master_volume=-8.0, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=2, osc2_semi=7, osc2_fine=0, osc2_level=.3, flt_type='LP 12', flt_cutoff=10000,
                              flt_env=0, amp_decay=2.5, amp_sustain=0, amp_release=1.2,
                              dist_on=1, dist_inferno=1, dist_type='Fold', dist_drive=.4, dist_tone=7000)),
  ("Phoenix Rise",       dict(master_volume=-7.5, uni_voices=6, uni_detune=.6, uni_spread=1, noise_level=.2, flt_cutoff=200, flt_env=.9, fenv_attack=6, fenv_decay=1,
                              fenv_sustain=1, fenv_release=1, amp_attack=4, amp_sustain=1, amp_release=1,
                              dist_on=1, dist_inferno=1, dist_type='Soft', dist_drive=.45, dist_aggro=.3, dist_tone=7000)),
  ("Fire Alarm",         dict(master_volume=-9.5, osc1_wave=SQR, osc2_on=0, flt_cutoff=4000, flt_env=0, voice_mode='Mono', lfo_wave='Square', lfo_pitch=.35, lfo_rate=3,
                              dist_on=1, dist_inferno=1, dist_type='Hard', dist_drive=.4, dist_tone=5000)),
  ("Pyroclast",          dict(master_volume=-5.0, osc1_on=0, osc2_on=0, noise_level=.9, flt_type='BP 12', flt_cutoff=500, flt_res=.5, flt_env=.4, flt_key=0,
                              fenv_attack=.001, fenv_decay=.6, fenv_sustain=.1, amp_decay=.8, amp_sustain=0, amp_release=.5,
                              dist_on=1, dist_inferno=1, dist_type='Fold', dist_drive=.5, dist_grit=.3, dist_tone=6000)),
 ]),

 ("PLUCK", [
  ("Pluck",         dict(osc2_fine=8, osc2_level=.6, flt_cutoff=400, flt_res=.25, flt_env=.6, fenv_decay=.25, fenv_sustain=0,
                         fenv_release=.2, amp_decay=.5, amp_sustain=0, amp_release=.3)),
  ("Harp",          dict(osc1_wave=TRI, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.3, flt_type='LP 12', flt_cutoff=2000,
                         flt_env=.4, fenv_decay=.4, fenv_sustain=0, amp_decay=1.8, amp_sustain=0, amp_release=1.2)),
  ("Marimba",       dict(osc1_wave=SIN, osc2_wave=TRI, osc2_octave=2, osc2_fine=0, osc2_level=.15, flt_type='LP 12',
                         flt_cutoff=4000, flt_env=0, amp_decay=.45, amp_sustain=0, amp_release=.3)),
  ("Stab",          dict(uni_voices=5, uni_detune=.4, uni_spread=.8, flt_cutoff=1200, flt_res=.2, flt_env=.4,
                         fenv_decay=.18, fenv_sustain=0, amp_decay=.25, amp_sustain=0, amp_release=.15)),
  ("Kalimba",       dict(osc1_wave=SIN, osc2_wave=SQR, osc2_octave=2, osc2_pw=.1, osc2_fine=0, osc2_level=.08,
                         flt_type='LP 12', flt_cutoff=3000, flt_env=.3, fenv_decay=.05, fenv_sustain=0,
                         amp_decay=.9, amp_sustain=0, amp_release=.5)),
  ("Arp Blip",      dict(osc1_wave=SQR, osc1_pw=.3, osc2_on=0, flt_type='LP 12', flt_cutoff=800, flt_res=.6, flt_env=.5,
                         fenv_decay=.09, fenv_sustain=0, amp_decay=.15, amp_sustain=0, amp_release=.08)),
  ("Nylon",         dict(osc2_wave=TRI, osc2_fine=0, osc2_level=.6, flt_cutoff=600, flt_res=.1, flt_env=.5, flt_key=.7,
                         fenv_decay=.3, fenv_sustain=0, amp_decay=1.5, amp_sustain=0, amp_release=.4)),
  ("Water Drop",    dict(osc1_wave=TRI, osc1_octave=1, osc2_on=0, flt_type='LP 12', flt_cutoff=3000, flt_res=.8, flt_env=.6,
                         fenv_decay=.07, fenv_sustain=0, amp_decay=.3, amp_sustain=0, amp_release=.2)),
 ]),

 ("FX", [
  ("Siren",         dict(osc2_on=0, lfo_wave='Triangle', lfo_pitch=.5, lfo_rate=.5, flt_cutoff=5000, flt_env=0, voice_mode='Mono')),
  ("Wind",          dict(osc1_on=0, osc2_on=0, noise_level=.9, flt_type='BP 12', flt_cutoff=800, flt_res=.5, flt_env=0, flt_key=0,
                         lfo_cutoff=.35, lfo_rate=.12, amp_attack=1.5, amp_sustain=1, amp_release=2)),
  ("Laser",         dict(osc2_wave=SQR, osc2_fine=0, flt_cutoff=200, flt_res=.85, flt_env=.9,
                         fenv_attack=.001, fenv_decay=.3, fenv_sustain=0, fenv_release=.2, amp_release=.2)),
  ("S&H Bleeps",    dict(osc1_wave=SQR, osc2_on=0, flt_type='LP 12', flt_cutoff=1500, flt_res=.7, flt_env=0,
                         lfo_wave='S&H', lfo_cutoff=.5, lfo_rate=8)),
  ("Riser",         dict(uni_voices=6, uni_detune=.6, uni_spread=1, noise_level=.2, flt_cutoff=200, flt_env=.9,
                         fenv_attack=6, fenv_decay=1, fenv_sustain=1, fenv_release=1, amp_attack=4, amp_sustain=1, amp_release=1)),
  ("Robot",         dict(osc1_wave=SQR, osc1_pw=.1, osc2_on=0, flt_type='LP 12', flt_cutoff=2000, flt_res=.4, flt_env=0,
                         lfo_wave='Square', lfo_amp=.9, lfo_rate=12)),
  ("Drone",         dict(osc1_octave=-2, osc2_octave=-1, osc2_fine=3, osc2_level=.7, uni_voices=3, flt_cutoff=300, flt_res=.6,
                         flt_env=0, lfo_cutoff=.3, lfo_rate=.05, amp_attack=2, amp_sustain=1, amp_release=5, voice_mode='Mono')),
  ("Noise Hit",     dict(osc1_on=0, osc2_on=0, noise_level=1, flt_type='HP 12', flt_cutoff=1200, flt_res=.2, flt_env=0, flt_key=0,
                         amp_decay=.3, amp_sustain=0, amp_release=.2)),
 ]),

 ("REYNOLDS", [
  # The REYNOLDS section on: the pitch flows. 10 laminar (smooth drift), 10 transitional (calm with bursts), 10 turbulent (chaos).
  # Laminar
  ("Still Water",        dict(master_volume=-6.2, osc2_fine=5, flt_cutoff=2500, flt_env=.15, amp_attack=.4, amp_sustain=.9, amp_release=1.5,
                              re_on=1, re_number=600, re_depth=12, re_speed=.6)),
  ("Tape Drift Keys",    dict(master_volume=-4.2, osc1_wave=TRI, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.3, flt_type='LP 12', flt_cutoff=1800, flt_env=.3,
                              fenv_decay=.6, fenv_sustain=.2, amp_decay=2.5, amp_sustain=.2, amp_release=.5, amp_vel=.6,
                              re_on=1, re_number=1200, re_depth=15, re_speed=.8)),
  ("Laminar Pad",        dict(master_volume=-6.3, uni_voices=4, uni_detune=.25, uni_spread=.8, flt_cutoff=1600, flt_env=.1, amp_attack=1.2, amp_sustain=.9, amp_release=2.5,
                              re_on=1, re_number=900, re_depth=25, re_speed=.4)),
  ("Glass Lake",         dict(master_volume=-5.7, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_semi=7, osc2_fine=0, osc2_level=.25, flt_cutoff=9000, flt_env=0,
                              amp_attack=.01, amp_decay=3, amp_sustain=0, amp_release=1.8, re_on=1, re_number=400, re_depth=10, re_speed=.5)),
  ("Slow Current",       dict(master_volume=-0.6, osc1_octave=-1, osc2_fine=-7, uni_voices=2, uni_detune=.2, flt_cutoff=900, flt_res=.2, flt_env=.1, voice_mode='Mono', glide=.05,
                              re_on=1, re_number=1800, re_depth=30, re_speed=.3)),
  ("Warm Flow Strings",  dict(master_volume=-6.6, osc2_fine=-9, uni_voices=6, uni_detune=.35, uni_spread=1, flt_type='LP 12', flt_cutoff=3500, flt_env=0,
                              amp_attack=.4, amp_sustain=.9, amp_release=1, re_on=1, re_number=1500, re_depth=20, re_speed=.7)),
  ("Honey Lead",         dict(master_volume=1.3, osc1_wave=TRI, osc2_on=0, flt_cutoff=4000, flt_env=.1, voice_mode='Legato', glide=.06,
                              re_on=1, re_number=2000, re_depth=35, re_speed=1.2)),
  ("Smooth Stream Bass", dict(master_volume=-1.5, osc1_wave=SIN, osc1_octave=-1, osc2_on=0, sub_level=.4, flt_cutoff=600, flt_env=.1, voice_mode='Mono',
                              re_on=1, re_number=1000, re_depth=18, re_speed=.9)),
  ("Viscous Choir",      dict(master_volume=-9.1, osc1_wave=SQR, osc1_pw=.35, uni_voices=5, uni_detune=.3, uni_spread=.9, flt_cutoff=1100, flt_res=.25, flt_env=.1,
                              amp_attack=1, amp_sustain=.9, amp_release=2.2, re_on=1, re_number=700, re_depth=22, re_speed=.35)),
  ("Pipe Flow Organ",    dict(master_volume=-11.0, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.5, sub_level=.3, flt_cutoff=7000, flt_env=0,
                              amp_attack=.01, amp_sustain=1, amp_release=.1, amp_vel=0, re_on=1, re_number=2200, re_depth=12, re_speed=1.5)),
  # Transitional
  ("First Eddies",       dict(master_volume=-7.4, osc2_fine=6, flt_cutoff=2800, flt_env=.2, amp_attack=.2, amp_sustain=.9, amp_release=1,
                              re_on=1, re_number=2600, re_depth=40, re_speed=1)),
  ("Puff Pad",           dict(master_volume=-6.3, uni_voices=4, uni_detune=.3, uni_spread=.9, flt_cutoff=1400, flt_env=.15, amp_attack=.9, amp_sustain=.9, amp_release=2.5,
                              re_on=1, re_number=3000, re_depth=45, re_speed=.7)),
  ("Intermittent Lead",  dict(master_volume=-3.9, osc1_wave=SQR, osc1_pw=.4, osc2_fine=7, osc2_level=.4, flt_type='LP 12', flt_cutoff=3200, flt_res=.2,
                              voice_mode='Legato', glide=.05, re_on=1, re_number=3200, re_depth=60, re_speed=1.3)),
  ("Gusty Keys",         dict(master_volume=-3.5, osc1_wave=TRI, osc2_fine=4, osc2_level=.3, flt_type='LP 12', flt_cutoff=1500, flt_env=.35, fenv_decay=.5, fenv_sustain=.15,
                              amp_decay=2, amp_sustain=.2, amp_release=.4, amp_vel=.6, re_on=1, re_number=2900, re_depth=35, re_speed=1)),
  ("Wavering Bass",      dict(master_volume=-2.6, osc1_octave=-1, osc2_wave=SQR, osc2_octave=-1, osc2_level=.5, flt_cutoff=500, flt_res=.3, flt_env=.25, voice_mode='Mono',
                              re_on=1, re_number=3300, re_depth=30, re_speed=1.2)),
  ("Breaking Wave",      dict(master_volume=6, osc1_on=0, osc2_on=0, noise_level=.8, flt_type='BP 12', flt_cutoff=900, flt_res=.5, flt_env=0, flt_key=0,
                              lfo_wave='Triangle', lfo_cutoff=.4, lfo_rate=.1, amp_attack=1, amp_sustain=1, amp_release=2,
                              re_on=1, re_number=3500, re_depth=80, re_speed=.8)),
  ("Unsteady Strings",   dict(master_volume=-6.7, osc2_fine=-8, uni_voices=6, uni_detune=.4, uni_spread=1, flt_type='LP 12', flt_cutoff=3000, flt_env=0,
                              amp_attack=.35, amp_sustain=.9, amp_release=.9, re_on=1, re_number=2700, re_depth=30, re_speed=.9)),
  ("Flicker Bells",      dict(master_volume=-5.7, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=2, osc2_fine=0, osc2_level=.3, flt_cutoff=10000, flt_env=0,
                              amp_decay=2.2, amp_sustain=0, amp_release=1.2, re_on=1, re_number=3100, re_depth=25, re_speed=1.5)),
  ("Critical Point",     dict(master_volume=1.0, osc2_semi=7, osc2_fine=0, osc2_level=.5, flt_cutoff=2200, flt_res=.3, flt_env=.25, voice_mode='Mono', glide=.04,
                              re_on=1, re_number=3900, re_depth=55, re_speed=1.1)),
  ("Onset Arp",          dict(master_volume=-0.1, osc1_wave=SQR, osc1_pw=.3, osc2_on=0, flt_type='LP 12', flt_cutoff=1000, flt_res=.5, flt_env=.5, fenv_decay=.12, fenv_sustain=0,
                              amp_decay=.2, amp_sustain=0, amp_release=.1, re_on=1, re_number=3400, re_depth=40, re_speed=2)),
  # Turbulent
  ("Turbulent Lead",     dict(master_volume=-1.0, osc2_fine=7, osc2_level=.5, flt_cutoff=3000, flt_res=.2, flt_env=.2, voice_mode='Legato', glide=.04,
                              re_on=1, re_number=8000, re_depth=50, re_speed=1)),
  ("Storm Pad",          dict(master_volume=-5.9, uni_voices=5, uni_detune=.35, uni_spread=1, noise_level=.1, flt_cutoff=1500, flt_res=.2, flt_env=.1,
                              amp_attack=1, amp_sustain=.9, amp_release=3, re_on=1, re_number=20000, re_depth=70, re_speed=.6)),
  ("Kolmogorov Cascade", dict(master_volume=-7.4, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.4, flt_cutoff=8000, flt_env=0,
                              amp_attack=.05, amp_sustain=.9, amp_release=1, re_on=1, re_number=50000, re_depth=40, re_speed=1.5)),
  ("Lorenz Attractor",   dict(master_volume=1.3, osc1_wave=TRI, osc2_on=0, flt_cutoff=5000, flt_env=0, voice_mode='Mono', glide=.08,
                              re_on=1, re_number=12000, re_depth=200, re_speed=.5)),
  ("Vortex Street",      dict(master_volume=-10.5, osc1_wave=SQR, osc1_pw=.45, osc2_wave=SQR, osc2_fine=-6, osc2_level=.5, flt_type='LP 12', flt_cutoff=2000, flt_res=.35,
                              flt_env=.2, re_on=1, re_number=6000, re_depth=45, re_speed=2)),
  ("Rapids Bass",        dict(master_volume=-1.7, osc1_octave=-1, osc2_octave=-1, osc2_fine=12, osc2_level=.7, sub_level=.3, flt_cutoff=700, flt_res=.25, flt_env=.2,
                              voice_mode='Mono', re_on=1, re_number=9000, re_depth=35, re_speed=1.4)),
  ("Jet Wash",           dict(master_volume=4.7, osc1_on=0, osc2_on=0, noise_level=.9, flt_type='BP 12', flt_cutoff=1500, flt_res=.65, flt_env=0, flt_key=1,
                              amp_attack=.3, amp_sustain=1, amp_release=1.5, re_on=1, re_number=100000, re_depth=200, re_speed=3)),
  ("Chaos Bells",        dict(master_volume=-6.0, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_semi=6, osc2_fine=0, osc2_level=.35, flt_cutoff=12000, flt_env=0,
                              amp_decay=2.5, amp_sustain=0, amp_release=1.5, re_on=1, re_number=15000, re_depth=60, re_speed=1)),
  ("Hurricane",          dict(master_volume=-5.0, uni_voices=7, uni_detune=.5, uni_spread=1, osc2_octave=-1, osc2_level=.4, flt_cutoff=2500, flt_res=.3, flt_env=.15,
                              amp_attack=.5, amp_sustain=1, amp_release=2, voice_count=8, re_on=1, re_number=100000, re_depth=120, re_speed=1.8)),
  ("Seasick Organ",      dict(master_volume=-10.4, osc1_wave=SIN, osc2_wave=SQR, osc2_octave=1, osc2_fine=0, osc2_level=.25, sub_level=.3, flt_type='LP 12', flt_cutoff=4000, flt_env=0,
                              amp_attack=.01, amp_sustain=1, amp_release=.1, amp_vel=0, re_on=1, re_number=5000, re_depth=40, re_speed=.4)),
 ]),

 ("LORENTZ", [
  # The γ section on: the instrument as a source moving near the speed of light. Musical shifts are made exact:
  # D = 2 at 0.6 c head-on (an octave up), 1.5 at 0.3846 c (a fifth), 4/3 at 0.28 c (a fourth), 5/4 at 0.2195 c (a third).
  # Blueshift (coming at you)
  ("Octave Approach",    dict(master_volume=-8.0, osc1_octave=-1, osc2_octave=-1, osc2_fine=6, flt_cutoff=1500, flt_env=.3, lz_on=1, lz_beta=.6, lz_angle=0, lz_time=100)),
  ("Fifth Flyby",        dict(master_volume=0.5, osc2_fine=0, osc2_semi=7, osc2_level=.4, flt_cutoff=2500, flt_env=.2, voice_mode='Legato', glide=.05,
                              lz_on=1, lz_beta=.3846, lz_angle=0, lz_time=0)),
  ("Blueshift Lead",     dict(master_volume=-4.3, osc1_wave=SQR, osc1_pw=.4, osc2_fine=7, osc2_level=.4, flt_type='LP 12', flt_cutoff=2800, flt_res=.2, voice_mode='Legato', glide=.05,
                              lz_on=1, lz_beta=.28, lz_angle=0, lz_time=50)),
  ("Incoming Bells",     dict(master_volume=-5.9, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_semi=7, osc2_fine=0, osc2_level=.3, flt_cutoff=9000, flt_env=0,
                              amp_decay=3, amp_sustain=0, amp_release=1.5, lz_on=1, lz_beta=.2195, lz_angle=0, lz_time=100)),
  ("Head-On Pluck",      dict(master_volume=-4.0, osc1_octave=-1, osc2_fine=8, osc2_level=.6, flt_cutoff=500, flt_res=.25, flt_env=.6, fenv_decay=.4, fenv_sustain=0,
                              amp_decay=.8, amp_sustain=0, amp_release=.4, lz_on=1, lz_beta=.6, lz_angle=0, lz_time=100)),
  ("Relativistic Arp",   dict(master_volume=1.0, osc1_wave=SQR, osc1_pw=.3, osc1_octave=-2, osc2_on=0, flt_type='LP 12', flt_cutoff=400, flt_res=.5, flt_env=.5,
                              fenv_decay=.3, fenv_sustain=0, amp_decay=.5, amp_sustain=0, amp_release=.2, lz_on=1, lz_beta=.882, lz_angle=0, lz_time=100)),
  ("Quasar",             dict(master_volume=-5.6, uni_voices=5, uni_detune=.3, uni_spread=1, osc1_octave=-2, osc2_octave=-2, flt_cutoff=500, flt_env=.2,
                              amp_attack=2.5, amp_sustain=.9, amp_release=6, lz_on=1, lz_beta=.882, lz_angle=10, lz_time=100)),
  ("Third Approach Pad", dict(master_volume=-6.1, osc2_fine=-8, uni_voices=4, uni_detune=.3, uni_spread=.9, flt_cutoff=1800, flt_env=.1, amp_attack=.9, amp_sustain=.9, amp_release=2.5,
                              lz_on=1, lz_beta=.2195, lz_angle=0, lz_time=0)),
  ("Blue Organ",         dict(master_volume=-11.0, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.5, sub_level=.3, flt_cutoff=6000, flt_env=0,
                              amp_attack=.01, amp_sustain=1, amp_release=.1, amp_vel=0, lz_on=1, lz_beta=.1, lz_angle=30, lz_time=0)),
  ("Angled Approach",    dict(master_volume=-6.2, osc2_semi=5, osc2_fine=0, osc2_level=.4, flt_cutoff=2000, flt_env=.25, lz_on=1, lz_beta=.5, lz_angle=45, lz_time=60)),
  # Redshift (going away)
  ("Octave Recession",   dict(master_volume=-8.5, osc1_octave=1, osc2_octave=1, osc2_fine=6, flt_cutoff=3000, flt_env=.25, lz_on=1, lz_beta=.6, lz_angle=180, lz_time=100)),
  ("Redshift Bass",      dict(master_volume=-4.3, osc2_wave=SQR, osc2_level=.6, sub_level=.4, flt_cutoff=1400, flt_res=.25, flt_env=.3, voice_mode='Mono', glide=.03,
                              lz_on=1, lz_beta=.6, lz_angle=180, lz_time=0)),
  ("Departing Choir",    dict(master_volume=-9.9, osc1_wave=SQR, osc1_pw=.35, uni_voices=5, uni_detune=.3, uni_spread=1, flt_cutoff=1400, flt_res=.25, flt_env=.1,
                              amp_attack=.6, amp_sustain=.9, amp_release=1.5, lz_on=1, lz_beta=.3846, lz_angle=180, lz_time=100)),
  ("Fading Probe",       dict(master_volume=-7.2, osc1_wave=SIN, osc1_octave=1, osc2_wave=SQR, osc2_octave=1, osc2_fine=0, osc2_level=.15, flt_cutoff=8000, flt_env=0,
                              lfo_wave='Square', lfo_amp=.6, lfo_rate=4, lz_on=1, lz_beta=.75, lz_angle=170, lz_time=100)),
  ("Event Horizon",      dict(master_volume=-0.3, uni_voices=6, uni_detune=.4, uni_spread=1, osc1_octave=1, osc2_octave=1, flt_cutoff=2500, flt_env=.1,
                              amp_attack=.5, amp_sustain=.9, amp_release=1.5, lz_on=1, lz_beta=.99, lz_angle=180, lz_time=100)),
  ("Slow Motion Keys",   dict(master_volume=-3.9, osc1_wave=TRI, osc1_octave=1, osc2_fine=4, osc2_level=.3, flt_type='LP 12', flt_cutoff=2500, flt_env=.35, fenv_decay=.5, fenv_sustain=.15,
                              amp_decay=1.5, amp_sustain=.2, amp_release=.4, amp_vel=.6, lz_on=1, lz_beta=.6, lz_angle=180, lz_time=100)),
  ("Red Giant Pad",      dict(master_volume=-6.1, osc2_fine=9, uni_voices=4, uni_detune=.3, uni_spread=.9, flt_cutoff=2200, flt_env=.1, amp_attack=.6, amp_sustain=.9, amp_release=2,
                              lz_on=1, lz_beta=.28, lz_angle=180, lz_time=100)),
  ("Receding Siren",     dict(master_volume=1.2, osc2_on=0, lfo_wave='Triangle', lfo_pitch=.4, lfo_rate=1, flt_cutoff=5000, flt_env=0, voice_mode='Mono',
                              lz_on=1, lz_beta=.5, lz_angle=150, lz_time=100)),
  ("Fourth Down Lead",   dict(master_volume=-4.1, osc1_wave=SQR, osc1_pw=.45, osc2_fine=6, osc2_level=.4, flt_type='LP 12', flt_cutoff=3500, flt_res=.2, voice_mode='Legato', glide=.06,
                              lz_on=1, lz_beta=.28, lz_angle=180, lz_time=0)),
  ("Cosmic Background",  dict(master_volume=4.7, osc1_on=0, osc2_on=0, noise_level=1, flt_type='LP 12', flt_cutoff=12000, flt_res=.3, flt_env=0, flt_key=0,
                              amp_attack=.3, amp_sustain=1, amp_release=1, lz_on=1, lz_beta=.8, lz_angle=180, lz_time=100)),
  # Across the line of sight: time dilation
  ("Time Dilation Pad",  dict(master_volume=-5.6, osc2_fine=-6, uni_voices=4, uni_detune=.25, uni_spread=.9, flt_cutoff=1800, flt_env=.15, amp_attack=.8, amp_sustain=.9,
                              amp_release=2, lfo_amp=.15, lfo_rate=3, lz_on=1, lz_beta=.866, lz_angle=90, lz_time=100)),
  ("Transverse Bells",   dict(master_volume=-5.8, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=2, osc2_fine=0, osc2_level=.3, flt_cutoff=12000, flt_env=0,
                              amp_decay=2.5, amp_sustain=0, amp_release=1.2, lz_on=1, lz_beta=.6, lz_angle=90, lz_time=100)),
  ("Twin Paradox",       dict(master_volume=-9.1, osc2_fine=0, osc2_level=.6, flt_cutoff=2500, flt_env=.2, lfo_pitch=.1, lfo_rate=5, lz_on=1, lz_beta=.8, lz_angle=90, lz_time=50)),
  ("Muon Shower",        dict(master_volume=-7.0, osc1_wave=SQR, osc1_pw=.2, osc2_on=0, flt_type='LP 12', flt_cutoff=1800, flt_res=.6, flt_env=0, lfo_wave='S&H', lfo_cutoff=.5, lfo_rate=10,
                              lz_on=1, lz_beta=.95, lz_angle=90, lz_time=100)),
  ("Passing Train",      dict(master_volume=-13.2, osc1_wave=SQR, osc2_wave=SQR, osc2_semi=4, osc2_fine=0, osc2_level=.7, flt_type='LP 12', flt_cutoff=2000, flt_env=0,
                              amp_attack=.05, amp_sustain=1, amp_release=.5, lz_on=1, lz_beta=.4, lz_angle=95, lz_time=0)),
  ("Light Clock",        dict(master_volume=-4.0, osc1_wave=TRI, osc2_on=0, flt_cutoff=6000, flt_env=0, lfo_wave='Square', lfo_amp=.8, lfo_rate=8,
                              lz_on=1, lz_beta=.9, lz_angle=90, lz_time=100)),
  ("No Shift Angle",     dict(master_volume=-8.4, osc2_fine=5, flt_cutoff=2500, flt_env=.25, lz_on=1, lz_beta=.6, lz_angle=70.5, lz_time=100)),
  ("Lorentz Strings",    dict(master_volume=-6.9, osc2_fine=-9, uni_voices=6, uni_detune=.4, uni_spread=1, flt_type='LP 12', flt_cutoff=3500, flt_env=0,
                              amp_attack=.3, amp_sustain=.9, amp_release=1, lz_on=1, lz_beta=.5, lz_angle=110, lz_time=100)),
  ("Warp Drive",         dict(master_volume=-2.1, osc1_octave=-2, osc2_octave=-2, osc2_fine=10, uni_voices=3, uni_detune=.3, noise_level=.1, flt_cutoff=400, flt_res=.4, flt_env=.3,
                              amp_attack=.5, amp_sustain=1, amp_release=2, voice_mode='Mono', lz_on=1, lz_beta=.97, lz_angle=20, lz_time=100)),
  ("Relativistic Reese", dict(master_volume=-2.6, osc1_octave=-1, osc2_octave=-1, osc2_fine=18, osc2_level=.8, uni_voices=3, uni_detune=.35, uni_spread=.3, flt_cutoff=700,
                              flt_res=.2, voice_mode='Mono', lz_on=1, lz_beta=.3, lz_angle=60, lz_time=100)),
 ]),

 ("FOURIER", [
  # Sounds to watch in the FOURIER panel: each shows a clear shape in the spectrum and the spectrogram.
  ("Pure Sine",          dict(master_volume=-6.6, osc1_wave=SIN, osc2_on=0, flt_cutoff=20000, flt_env=0, flt_key=0, amp_vel=0)),
  ("Harmonic Series",    dict(master_volume=-4.6, osc2_on=0, flt_cutoff=20000, flt_env=0, flt_key=0)),
  ("Odd Harmonics",      dict(master_volume=-8.1, osc1_wave=SQR, osc2_on=0, flt_cutoff=20000, flt_env=0, flt_key=0)),
  ("Triangle Fade",      dict(master_volume=-3.4, osc1_wave=TRI, osc2_on=0, flt_cutoff=20000, flt_env=0, flt_key=0)),
  ("Pulse Thirds",       dict(master_volume=-8.1, osc1_wave=SQR, osc1_pw=.333, osc2_on=0, flt_cutoff=20000, flt_env=0, flt_key=0)),   # every third harmonic missing
  ("Pulse Fifths",       dict(master_volume=-7.2, osc1_wave=SQR, osc1_pw=.2, osc2_on=0, flt_cutoff=20000, flt_env=0, flt_key=0)),     # every fifth harmonic missing
  ("Two Sines Beating",  dict(master_volume=-11.2, osc1_wave=SIN, osc2_wave=SIN, osc2_fine=3, osc2_level=.8, flt_cutoff=20000, flt_env=0, flt_key=0)),
  ("Octave Stack",       dict(master_volume=-9.6, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.6, sub_level=.6, flt_cutoff=20000, flt_env=0)),
  ("Fifth Partials",     dict(master_volume=-9.0, osc1_wave=SIN, osc2_wave=SIN, osc2_semi=7, osc2_fine=0, osc2_level=.8, flt_cutoff=20000, flt_env=0)),
  ("Filter Sweep Up",    dict(master_volume=-4.9, osc2_fine=0, osc2_level=0, flt_cutoff=100, flt_res=.6, flt_env=.85, fenv_attack=3, fenv_decay=1, fenv_sustain=1,
                              amp_sustain=1, amp_release=.5)),
  ("Filter Sweep Down",  dict(master_volume=-3.7, osc2_on=0, flt_cutoff=150, flt_res=.65, flt_env=.85, fenv_attack=.001, fenv_decay=3, fenv_sustain=0, fenv_release=1)),
  ("Resonant Comb",      dict(master_volume=-12.9, osc2_on=0, flt_type='BP 12', flt_cutoff=1200, flt_res=.85, flt_env=0, flt_key=1, lfo_wave='Triangle', lfo_cutoff=.35, lfo_rate=.2)),
  ("Formant Ah",         dict(master_volume=-9.5, osc2_fine=4, osc2_level=.4, flt_type='LP 12', flt_cutoff=5000, flt_env=0,
                              eq4_gain=9, eq4_q=4, eq4_freq=700, eq6_gain=7, eq6_q=4, eq6_freq=1150, eq8_gain=5, eq8_q=5, eq8_freq=2800, eq10_gain=-12)),
  ("Formant Ee",         dict(master_volume=-10.2, osc2_fine=4, osc2_level=.4, flt_type='LP 12', flt_cutoff=5000, flt_env=0,
                              eq3_gain=9, eq3_q=4, eq3_freq=300, eq7_gain=8, eq7_q=5, eq7_freq=2300, eq8_gain=6, eq8_q=5, eq8_freq=3000, eq10_gain=-12)),
  ("White Noise",        dict(master_volume=0.9, osc1_on=0, osc2_on=0, noise_level=1, flt_cutoff=20000, flt_env=0, flt_key=0, amp_vel=0)),
  ("Noise Band",         dict(master_volume=5.7, osc1_on=0, osc2_on=0, noise_level=1, flt_type='BP 12', flt_cutoff=1000, flt_res=.75, flt_env=0, flt_key=1)),
  ("Pink Slope",         dict(master_volume=6, osc1_on=0, osc2_on=0, noise_level=1, flt_type='LP 12', flt_cutoff=2500, flt_res=0, flt_env=0, flt_key=0)),
  ("S&H Spectral Steps", dict(master_volume=-5.2, osc2_on=0, flt_type='LP 12', flt_cutoff=1500, flt_res=.75, flt_env=0, lfo_wave='S&H', lfo_cutoff=.6, lfo_rate=6)),
  ("Vibrato Lines",      dict(master_volume=-7.4, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.5, flt_cutoff=20000, flt_env=0,
                              lfo_pitch=.2, lfo_rate=5)),
  ("Siren Chirp",        dict(master_volume=1.3, osc1_wave=TRI, osc2_on=0, flt_cutoff=20000, flt_env=0, lfo_wave='Saw', lfo_pitch=.6, lfo_rate=.5, voice_mode='Mono')),
  ("Folded Sidebands",   dict(master_volume=-7.4, osc1_wave=SIN, osc2_on=0, flt_cutoff=20000, flt_env=0, dist_on=1, dist_type='Fold', dist_drive=.55, dist_tone=20000)),
  ("Clipped Odd",        dict(master_volume=-7.4, osc1_wave=SIN, osc2_on=0, flt_cutoff=20000, flt_env=0, dist_on=1, dist_type='Hard', dist_drive=.6, dist_tone=20000)),
  ("Tube Even",          dict(master_volume=-5.9, osc1_wave=SIN, osc2_on=0, flt_cutoff=20000, flt_env=0, dist_on=1, dist_type='Tube', dist_drive=.55, dist_aggro=.6, dist_tone=20000)),
  ("Inharmonic Bell",    dict(master_volume=-9.4, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_semi=6, osc2_fine=14, osc2_level=.5, flt_cutoff=20000, flt_env=0,
                              amp_decay=3, amp_sustain=0, amp_release=1.5, dist_on=1, dist_type='Fold', dist_drive=.3, dist_tone=20000)),
  ("Supersaw Smear",     dict(master_volume=-4.5, uni_voices=8, uni_detune=.6, uni_spread=1, osc2_on=0, flt_cutoff=20000, flt_env=0)),
  ("Sub and Air",        dict(master_volume=-9.3, osc1_wave=SIN, osc1_octave=-1, osc2_on=0, sub_level=.7, noise_level=.15, flt_cutoff=20000, flt_env=0,
                              eq10_gain=8, eq1_gain=3)),
  ("Bitcrush Aliases",   dict(master_volume=-6.1, osc1_wave=SIN, osc2_on=0, flt_cutoff=20000, flt_env=0, dist_on=1, dist_type='Soft', dist_drive=.1, dist_grit=.8, dist_tone=20000)),
  ("Spectral Pluck",     dict(master_volume=-4.1, osc2_fine=0, osc2_semi=12, osc2_level=.4, flt_cutoff=300, flt_res=.5, flt_env=.8, fenv_decay=.6, fenv_sustain=0,
                              amp_decay=1.2, amp_sustain=0, amp_release=.5)),
  ("Turbulent Spectrum", dict(master_volume=-7.4, osc2_fine=0, osc2_octave=1, osc2_level=.4, flt_cutoff=20000, flt_env=0, re_on=1, re_number=20000, re_depth=80, re_speed=1)),
  ("Doppler Spectrum",   dict(master_volume=-8.6, osc1_wave=SQR, osc2_on=0, flt_cutoff=20000, flt_env=0, lz_on=1, lz_beta=.6, lz_angle=180, lz_time=100)),
 ]),
 ("GOD FREQUENCY", [
  # The GOD FREQUENCY section: tuned to A = 432 Hz; most add a drone at 432 Hz or a Solfeggio frequency.
  ("432 Grand Pad", dict(master_volume=-6.1, god_a4=432, osc2_fine=6, uni_voices=4, uni_detune=.25, uni_spread=.9, flt_cutoff=1800, flt_env=.15, amp_attack=.9, amp_sustain=.9, amp_release=2.5)),
  ("432 Warm Keys", dict(master_volume=-4.3, god_a4=432, osc1_wave=TRI, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.3, flt_type='LP 12', flt_cutoff=1800, flt_env=.3, fenv_decay=.6, fenv_sustain=.2, amp_decay=2.5, amp_sustain=.2, amp_release=.5, amp_vel=.6)),
  ("432 Choir", dict(master_volume=-9.0, god_a4=432, osc1_wave=SQR, osc1_pw=.35, uni_voices=5, uni_detune=.3, uni_spread=.9, flt_cutoff=1100, flt_res=.25, flt_env=.1, amp_attack=1, amp_sustain=.9, amp_release=2.2)),
  ("432 Strings", dict(master_volume=-6.7, god_a4=432, osc2_fine=-8, uni_voices=6, uni_detune=.4, uni_spread=1, flt_type='LP 12', flt_cutoff=3500, flt_env=0, amp_attack=.35, amp_sustain=.9, amp_release=1)),
  ("432 Sine Organ", dict(master_volume=-11.1, god_a4=432, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.5, sub_level=.3, flt_cutoff=7000, flt_env=0, amp_attack=.01, amp_sustain=1, amp_release=.1, amp_vel=0)),
  ("432 Harp", dict(master_volume=-4.6, god_a4=432, osc1_wave=TRI, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.35, flt_cutoff=5000, flt_env=.2, fenv_decay=.4, fenv_sustain=0, amp_decay=2.2, amp_sustain=0, amp_release=1.2)),
  ("Verdi's A", dict(master_volume=-6.3, god_a4=432, god_tone='432 Hz', god_level=.35, osc1_wave=SIN, osc2_wave=TRI, osc2_octave=1, osc2_fine=0, osc2_level=.25, flt_cutoff=6000, flt_env=0, amp_attack=.3, amp_sustain=.9, amp_release=1.5)),
  ("Golden Hum", dict(master_volume=-5.6, god_a4=432, god_tone='432 Hz', god_level=.5, osc2_fine=4, uni_voices=3, uni_detune=.2, uni_spread=.7, flt_cutoff=1200, flt_env=.1, amp_attack=1.2, amp_sustain=.9, amp_release=3)),
  ("Cathedral 432", dict(master_volume=-10.7, god_a4=432, god_tone='432 Hz', god_level=.3, osc1_wave=SIN, osc2_wave=SQR, osc2_octave=1, osc2_fine=0, osc2_level=.2, sub_level=.4, flt_type='LP 12', flt_cutoff=3000, flt_env=0, amp_attack=.05, amp_sustain=1, amp_release=1.5, amp_vel=0)),
  ("174 Foundation", dict(master_volume=-8.9, god_a4=432, god_tone='174 Hz', god_level=.45, osc1_wave=SIN, osc1_octave=-1, osc2_on=0, sub_level=.4, flt_cutoff=900, flt_env=0, amp_attack=1.5, amp_sustain=1, amp_release=3)),
  ("285 Restore", dict(master_volume=-9.0, god_a4=432, god_tone='285 Hz', god_level=.4, osc1_wave=TRI, osc2_wave=SIN, osc2_fine=3, osc2_level=.5, flt_cutoff=2500, flt_env=0, amp_attack=1, amp_sustain=.9, amp_release=2.5)),
  ("396 UT Release", dict(master_volume=-5.9, god_a4=432, god_tone='396 Hz', god_level=.4, uni_voices=4, uni_detune=.3, uni_spread=1, flt_cutoff=1400, flt_res=.2, flt_env=.1, amp_attack=1.4, amp_sustain=.9, amp_release=3)),
  ("417 RE Change", dict(master_volume=-6.3, god_a4=432, god_tone='417 Hz', god_level=.35, osc2_semi=7, osc2_fine=0, osc2_level=.4, flt_cutoff=2000, flt_env=.15, lfo_wave='Triangle', lfo_cutoff=.2, lfo_rate=.15, amp_attack=.8, amp_sustain=.9, amp_release=2)),
  ("528 MI Miracle", dict(master_volume=-6.7, god_a4=432, god_tone='528 Hz', god_level=.35, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_semi=7, osc2_fine=0, osc2_level=.3, flt_cutoff=8000, flt_env=0, amp_attack=.6, amp_sustain=.9, amp_release=2.5)),
  ("528 Love Pad", dict(master_volume=-6.0, god_a4=432, god_tone='528 Hz', god_level=.3, osc2_fine=7, uni_voices=5, uni_detune=.3, uni_spread=1, flt_cutoff=2200, flt_env=.1, amp_attack=1.5, amp_sustain=.9, amp_release=3.5)),
  ("639 FA Connect", dict(master_volume=-10.0, god_a4=432, god_tone='639 Hz', god_level=.3, osc1_wave=SQR, osc1_pw=.4, osc2_fine=5, osc2_level=.4, flt_type='LP 12', flt_cutoff=1600, flt_env=.2, amp_attack=.5, amp_sustain=.9, amp_release=2)),
  ("741 SOL Awaken", dict(master_volume=-5.8, god_a4=432, god_tone='741 Hz', god_level=.3, osc1_wave=TRI, osc2_wave=SIN, osc2_octave=1, osc2_fine=0, osc2_level=.4, flt_cutoff=6000, flt_env=0, lfo_amp=.15, lfo_rate=.3, amp_attack=.7, amp_sustain=.9, amp_release=2.5)),
  ("852 LA Intuition", dict(master_volume=-5.9, god_a4=432, god_tone='852 Hz', god_level=.25, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=2, osc2_fine=0, osc2_level=.25, flt_cutoff=12000, flt_env=0, amp_decay=3, amp_sustain=0, amp_release=2)),
  ("963 SI Crown", dict(master_volume=-5.5, god_a4=432, god_tone='963 Hz', god_level=.25, uni_voices=6, uni_detune=.35, uni_spread=1, osc2_octave=1, osc2_level=.3, flt_cutoff=5000, flt_env=0, amp_attack=2, amp_sustain=.9, amp_release=4)),
  ("Singing Bowl 432", dict(master_volume=-6.5, god_a4=432, god_tone='432 Hz', god_level=.2, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_semi=4, osc2_fine=14, osc2_level=.4, flt_cutoff=12000, flt_env=0, lfo_amp=.15, lfo_rate=4, amp_attack=.005, amp_decay=6, amp_sustain=0, amp_release=4)),
  ("Crystal Bowl 528", dict(master_volume=-6.6, god_a4=432, god_tone='528 Hz', god_level=.25, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=2, osc2_fine=9, osc2_level=.25, flt_cutoff=14000, flt_env=0, lfo_amp=.1, lfo_rate=5, amp_attack=.2, amp_decay=7, amp_sustain=.3, amp_release=4)),
  ("Temple Bells", dict(master_volume=-9.2, god_a4=432, god_tone='639 Hz', god_level=.15, osc1_wave=SIN, osc2_wave=SIN, osc2_octave=1, osc2_semi=6, osc2_fine=12, osc2_level=.45, flt_cutoff=12000, flt_env=0, amp_decay=3, amp_sustain=0, amp_release=1.8, dist_on=1, dist_type='Fold', dist_drive=.25, dist_tone=12000)),
  ("Om Drone", dict(master_volume=-0.7, god_a4=432, god_tone='174 Hz', god_level=.4, osc1_octave=-2, osc2_octave=-1, osc2_fine=3, osc2_level=.7, uni_voices=3, flt_cutoff=350, flt_res=.5, flt_env=0, lfo_cutoff=.25, lfo_rate=.06, amp_attack=2.5, amp_sustain=1, amp_release=5, voice_mode='Mono')),
  ("Sacred Geometry", dict(master_volume=-8.1, god_a4=432, god_tone='963 Hz', god_level=.2, osc1_wave=SQR, osc1_pw=.333, osc2_wave=SIN, osc2_octave=1, osc2_semi=7, osc2_fine=0, osc2_level=.4, flt_cutoff=4000, flt_res=.3, flt_env=.2, fenv_decay=1, fenv_sustain=.3, amp_attack=.3, amp_sustain=.8, amp_release=2)),
  ("Heaven's Gate", dict(master_volume=-5.2, god_a4=432, god_tone='852 Hz', god_level=.25, uni_voices=7, uni_detune=.45, uni_spread=1, osc2_octave=1, osc2_level=.35, flt_cutoff=6000, flt_env=0, amp_attack=2.5, amp_sustain=.9, amp_release=5, voice_count=8)),
  ("Healing Rain", dict(master_volume=3.3, god_a4=432, god_tone='285 Hz', god_level=.3, osc1_on=0, osc2_on=0, noise_level=.7, flt_type='BP 12', flt_cutoff=1200, flt_res=.7, flt_env=0, flt_key=1, lfo_wave='S&H', lfo_cutoff=.3, lfo_rate=7, amp_attack=.8, amp_sustain=1, amp_release=2)),
  ("Divine Lead", dict(master_volume=-4.0, god_a4=432, god_tone='741 Hz', god_level=.15, osc1_wave=SQR, osc1_pw=.45, osc2_fine=6, osc2_level=.4, flt_type='LP 12', flt_cutoff=3200, flt_res=.2, voice_mode='Legato', glide=.06, lfo_wheel=.5)),
  ("Angel Bass", dict(master_volume=-3.9, god_a4=432, god_tone='396 Hz', god_level=.2, osc1_wave=SIN, osc1_octave=-1, osc2_wave=TRI, osc2_octave=-1, osc2_level=.4, sub_level=.4, flt_cutoff=700, flt_env=.15, voice_mode='Mono', glide=.03)),
  ("Solfeggio Arp", dict(master_volume=-1.1, god_a4=432, god_tone='417 Hz', god_level=.2, osc1_wave=SQR, osc1_pw=.3, osc2_on=0, flt_type='LP 12', flt_cutoff=1000, flt_res=.5, flt_env=.5, fenv_decay=.12, fenv_sustain=0, amp_decay=.25, amp_sustain=0, amp_release=.15)),
  ("Ascension", dict(master_volume=-5.0, god_a4=432, god_tone='963 Hz', god_level=.3, uni_voices=6, uni_detune=.4, uni_spread=1, noise_level=.08, flt_cutoff=200, flt_env=.85, fenv_attack=6, fenv_decay=1, fenv_sustain=1, fenv_release=2, amp_attack=3, amp_sustain=1, amp_release=4)),
 ]),
]


def check():
    errs, names = [], set()
    for cat, lst in PRESETS:
        for name, values in lst:
            if name in names:
                errs.append(f"duplicate preset name: {name}")
            names.add(name)
            for k, v in values.items():
                if k not in IDS:
                    errs.append(f"{cat} / {name}: unknown parameter '{k}'")
                elif k in CHOICES and v not in CHOICES[k]:
                    errs.append(f"{cat} / {name}: '{v}' is not a choice of {k} ({', '.join(CHOICES[k])})")
                elif k not in CHOICES and not isinstance(v, (int, float)):
                    errs.append(f"{cat} / {name}: {k} must be a number")
    return errs


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def gen_cpp():
    total = sum(len(lst) for _, lst in PRESETS)
    L = ["#pragma once",
         "// #07654 presets. GENERATED by tools/presets.py - edit there and run:",
         "//     python tools/presets.py Source/Presets.h",
         "// Each preset lists only what differs from the default sound; PresetSystem.h puts every other",
         "// parameter back to its default when a preset loads.",
         "",
         "namespace Presets",
         "{",
         "    struct Value  { const char* id; float number; const char* choice; };   // choice != nullptr: a choice, by name",
         "    struct Preset { const char* name; int category; const Value* values; int numValues; };",
         "",
         f"    constexpr int numCategories = {len(PRESETS)};",
         "    inline const char* const categoryNames[numCategories] = { " + ", ".join(cstr(c) for c, _ in PRESETS) + " };",
         ""]
    entries, n = [], 0
    for ci, (cat, lst) in enumerate(PRESETS):
        for name, values in lst:
            vals = dict(values) or {'master_volume': -6.0}   # (C++ has no empty arrays; -6 dB is the default anyway)
            items = []
            for k, v in vals.items():
                if k in CHOICES:
                    items.append(f"{{ {cstr(k)}, 0.0f, {cstr(v)} }}")
                else:
                    items.append(f"{{ {cstr(k)}, {float(v)!r}f, nullptr }}")
            L.append(f"    inline const Value v{n}[] =   // {cat} / {name}")
            L.append("    {")
            for i in range(0, len(items), 3):
                L.append("        " + ", ".join(items[i:i + 3]) + ("," if i + 3 < len(items) else ""))
            L.append("    };")
            entries.append(f"        {{ {cstr(name)}, {ci}, v{n}, {len(items)} }}")
            n += 1
    L.append("")
    L.append(f"    constexpr int numPresets = {total};")
    L.append("    inline const Preset presets[numPresets] =")
    L.append("    {")
    L.append(",\n".join(entries))
    L.append("    };")
    L.append("}")
    return "\n".join(L) + "\n"


if __name__ == "__main__":
    errs = check()
    if errs:
        print("\n".join(errs))
        sys.exit(1)
    if len(sys.argv) < 2:
        print("usage: python tools/presets.py Source/Presets.h")
        sys.exit(2)
    with open(sys.argv[1], "w", newline="\n") as f:
        f.write(gen_cpp())
    print(f"ok: {sum(len(l) for _, l in PRESETS)} presets in {len(PRESETS)} categories")
