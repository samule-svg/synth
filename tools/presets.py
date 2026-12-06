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
