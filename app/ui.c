/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 Tomorrow's Man (TIDE: the pages, the status display) */
/* TIDE's UI (from AMB-1's): the panel and the screen. Part of the unity build (after gfx.c and project.c); the host
 * simulator includes it too.
 *
 *   KNOB 1-4       the page's four values. The first page, TIDE (HOME), is the instrument's four knobs (DESIGN
 *                  section 9): MOOD dark .. bright, DENSITY, DRIFT (fully down: HOLD), SPACE near .. far. Each is a
 *                  center the weather moves around, never a fixed value.
 *   HOME ENV ARP LFO SEQ FX GLO   the pages: TIDE, PAD, BELLS, BASS, GROUND, SPACE, SETUP (SELECT steps through them)
 *   keys           the home scale: each key adds or removes its note (the root stays). The harmonic field leaves
 *                  home over the hours and the lights follow it; a key brings it home
 *   PLAY           the garden grows / rests        EDIT  the next chord, on the bar
 *   REC            FREEZE: the chord holds, the reverb rings on    OCT- / OCT+   the bells' octave
 *   ALGORITHM mode (loads a scale)   PRESETS the piece (the landscape)   HOME + SELECT the tempo
 *   SAVE           saves (it also saves by itself a few seconds after a change, while resting);
 *                  held 1.5 s: the piece back to its recipe
 * The screen is a quiet status display, nothing that needs looking at: the piece and the harmonic field as it is now
 * in the header; the scale and the chord as a ring, the bell loops around it; on the left the four layers' levels; on
 * the right the tide (how far out the ebb is), and where the weather's brightness and density are. */
#include "fastmath.h"

/* the pages, one a layer (a button each); SELECT steps through them in this order */
enum { V_GARDEN, V_PAD, V_BELLS, V_BASS, V_PULSE, V_SPACE, V_SETUP, V_SOUND, V_NOTES, V_SEQ, NVIEWS };
static const char *const VIEW_NAME[NVIEWS] = {"Tide", "Pad", "Bells", "Bass", "Ground", "Space", "Setup", "Sounds", "Notes", "Seq"};
static const uint8_t VIEW_BTN[NVIEWS] = {B_HOME, B_ENV, B_ARP, B_LFO, B_SEQ, B_FX, B_GLO, B_ENV, B_ARP, B_ARP};
/* the four knobs of each page: a parameter, or one of these; and what the knob is called there */
enum { K_LEDS = 100, K_CPU, K_NONE, K_SSTEP, K_SNOTE, K_SLVL, K_SLEN, K_SMODE, K_SRATE, K_SSHIFT, K_SCLR };   /* the last eight: the sequencer's */
static const uint8_t VIEW_KNOB[NVIEWS][4] = {
    {P_MOOD, P_DENSITY, P_DRIFT, P_SPACE},        /* TIDE: the four knobs (DESIGN section 9) */
    {P_PAD, P_SWELL, P_BRIGHT, P_PADTONE},
    {P_BELLS, P_BTONE, P_BOCT, P_EVOLVE},         /* Amount (count and level), Tone, Octave (Tomorrow's Man, TESTING #28) */
    {P_BASS, P_BASSOCT, P_GLIDE, P_FIFTH},
    {P_PULSE, P_MOTION, P_TEMPO, K_NONE},         /* Ground's level (the pulse's slot); the old Garden page's two */
    {P_ECHO, P_ETIME, P_REVERB, P_SIZE},
    {P_ROOT, P_TUNE, P_MIDI, K_LEDS},
    {P_PADTONE, P_BELLTYPE, P_BASSTYPE, K_NONE},   /* SOUNDS: the pad's colour, the bells' and the bass' sound; a layer's button again */
    {K_SSTEP, K_SNOTE, K_SLVL, K_SLEN},            /* NOTES: the bells' sequencer: a step, its note and level, the pattern's length (ARP, Sounds, ARP) */
    {K_SMODE, K_SRATE, K_SSHIFT, K_SCLR},          /* SEQ: what plays, how fast, the pattern moved along, wiped (SELECT from Notes) */
};
static const char *const KNOB_LABEL[NVIEWS][4] = {
    {"Mood", "Density", "Drift", "Space"},
    {"Level", "Swell", "Bright", "Colour"},
    {"Amount", "Tone", "Octave", "Evolve"},
    {"Level", "Octave", "Glide", "Fifth"},
    {"Level", "Motion", "Tempo", ""},
    {"Echo", "Echo time", "Reverb", "Size"},
    {"Root", "Tune", "MIDI out", "Lights"},
    {"Pad", "Bells", "Bass", ""},
    {"Step", "Note", "Level", "Length"},
    {"Plays", "Rate", "Shift", "Clear"},
};

/* the screen's colours: the cover of Ambient 1: Music for Airports (1978), as the web app and the site.
 * The map's paper, its ink; the land's greens for the pad (the chord) and the scale, its rivers for the
 * bells; the bass and the pulse in darker inks. Each layer has a pale tint for the shapes at rest. */
/* SAMSARA's colours (Tomorrow's Man, 2026-11-10): the lapis blue and the gold of Tibetan painting. AMB-1's were a pale
 * yellow ground with green and teal. */
/* the deep-space palette (replaces SAMSARA's lapis and gold): near-black ground, cold cyan accent, violet bells */
#define K_BG RGB(4, 6, 18)
#define K_PANEL RGB(12, 18, 44)
#define K_LINE RGB(34, 48, 94)
#define K_DIM RGB(116, 134, 182)
#define K_TEXT RGB(214, 232, 255)
#define K_ACC RGB(92, 214, 238)          /* the accent: the page, the knob being turned, a message's word */
#define K_BELL RGB(236, 238, 244)          /* the bells: little moons, grey to white */
#define K_BELL_T RGB(78, 82, 98)
#define K_SUN RGB(255, 214, 120)            /* the star in the middle */
#define K_SUN_T RGB(130, 64, 22)
#define K_PL0 RGB(236, 124, 72)             /* the pad's planets: rust, ocean, jade */
#define K_PL1 RGB(86, 158, 255)
#define K_PL2 RGB(108, 216, 168)
#define K_PAD RGB(118, 188, 255)
#define K_PAD_T RGB(22, 42, 100)
#define K_PULSE RGB(214, 130, 255)
#define K_PULSE_T RGB(60, 38, 88)
#define K_BASS RGB(62, 112, 224)
#define K_BASS_T RGB(18, 34, 92)
#define K_FROST RGB(226, 242, 255)
#define K_FROST_T RGB(60, 84, 126)

static struct {
    uint8_t view;
    uint32_t btn, keys, btn_used;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* detents in the current quick run, per knob (accel) */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last knob turn */
    uint8_t help;                      /* a button's card is up: the button + 1 */
    uint8_t ed_s, from_bells;           /* the Notes page: the step being edited; the Sounds page was reached from Bells */
    uint8_t snd[3];                    /* the pad's, the bells' and the bass' last picked sound + 1 (0: none yet) */
    uint8_t reset_done;                /* SAVE held: the piece went back to its recipe this hold */
    uint8_t dirty;                     /* the project changed since the last save */
    uint32_t act_t, saved_t;
    char msg[2][24];
    uint32_t msg_until;
    int8_t touched;                    /* the knob turned last (0..3), shown bright for a moment */
    uint32_t touch_until;
    uint32_t frame;
    uint32_t sig[3];                   /* what each band shows: redrawn when it changes */
} ui;

/* the screen reader (announce.c; speak() below): a message went to it this frame, so speak() leaves what it
 * changed be; and the transport as last said (PLAY says its own: the engine takes it a block later) */
static uint8_t sp_said;
static struct {
    uint8_t playing;
    uint32_t play_t;                   /* when PLAY (or the start) set it: the engine catches up within ms */
} sp_tp;
static void sp_piece(void);
static void msg_text(const char *a, const char *b, char *t)   /* the message as a reader gets it: "a b" */
{
    uint32_t i, k = 0;
    for (i = 0; i < 23u && a && a[i]; i++)
        t[k++] = a[i];
    if (b && b[0])
        t[k++] = ' ';
    for (i = 0; i < 23u && b && b[i]; i++)
        t[k++] = b[i];
    while (k && t[k - 1] == '.')               /* "UPDATE MODE IN 3..": the dots are for the eye */
        k--;
    t[k] = 0;
}
/* a message for a moment in the header; flags: how a screen reader gets it (0: the caller tells it) */
static void say_as(const char *a, const char *b, uint32_t flags)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    if (flags && ann_on()) {
        msg_text(a, b, t);
        ann_say(t, 0, flags);
        sp_said = 1;
    }
}
static void say(const char *a, const char *b) { say_as(a, b, ANN_NOW); }
/* something did not happen: a screen reader says it whole (what follows does not cut it off) */
static void warn(const char *a, const char *b) { say_as(a, b, ANN_NOW | ANN_KEEP); }
void ui_say(const char *a, const char *b) { say(a, b); }

static void itoa_u(uint32_t v, char *b)
{
    char t[12];
    int n = 0;
    do {
        t[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static void mark_dirty(void) { ui.dirty = 1; }
int ui_dirty(void) { return ui.dirty != 0; }

static int pool_count(uint32_t p)
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return n;
}
static uint32_t pool_abs(void)                 /* the pool as absolute pitch classes */
{
    uint32_t p = proj.pool, r = (uint32_t)proj.par[P_ROOT];
    return ((p << r) | (p >> (12u - r))) & 0xFFFu;
}
/* the harmonic field as it is now, as absolute pitch classes (before the engine's first block: home) */
static uint32_t field_abs(void)
{
    uint32_t p = en_field_pool, r = en_field_root % 12u;
    return p ? ((p << r) | (p >> (12u - r))) & 0xFFFu : pool_abs();
}
static const char *mode_name(void)
{
    return proj.pool == EN_MODE_POOL[proj.par[P_MODE]] ? EN_MODE_NAME[proj.par[P_MODE]] : "Custom";
}

/* the audio load, for the guard (amb.h en_load) and the Setup page: as it is now, and the most it has been since
 * switching on (Phase 7's question: under 70 % over eight hours?). In the simulator and the browser the load is the
 * computer's and says nothing about the FM-1: it reads 0 there unless a script sets it ("load N"), so the guard
 * never acts on its own and a run is the same every time. */
static uint32_t cpu_pk;
#ifdef PLAT_HOST
static uint32_t load_host;                     /* the simulator's "load N" */
static uint32_t cpu_now(void) { return load_host; }
#else
static uint32_t cpu_now(void) { return plat_cpu_pct(); }
#endif
static void guard_tick(void)
{
    uint32_t c = cpu_now();
    if (c > cpu_pk)
        cpu_pk = c;
    en_load(c, plat_ms());
}

/* ------------------------------------------------------------ values --- */
/* the bells' sequencer: proj.seq_* is the pattern (saved), the engine's en_seq_* its copy, both written here */
static int seq_ns(void) { return en_seq_steps ? en_seq_steps : 7; }
static void seq_put(int i, int n1, int vel)
{
    proj.seq_note[i] = (uint8_t)n1;
    proj.seq_vel[i] = (uint8_t)vel;
    en_seq_note[i] = (uint8_t)n1;
    en_seq_vel[i] = (uint8_t)vel;
}
static void seq_set(int k, int v)
{
    int i = ui.ed_s, n;
    if (k == K_SSTEP) {
        ui.ed_s = (uint8_t)v;
        return;
    }
    if (k == K_SNOTE) {
        seq_put(i, v < 0 ? 0 : v + 1, proj.seq_vel[i]);
        if (v >= 0)
            en_audition(v, proj.seq_vel[i]);         /* it sounds once, so you hear what you set */
    } else if (k == K_SLVL) {
        if (!proj.seq_note[i])
            return;
        seq_put(i, proj.seq_note[i], v);
        en_audition(proj.seq_note[i] - 1, v);
    } else if (k == K_SLEN) {
        proj.seq_len = (uint8_t)v;
        en_seq_len = (uint8_t)v;
        if (ui.ed_s >= v)
            ui.ed_s = (uint8_t)(v - 1);
    } else if (k == K_SMODE) {
        proj.seq_mode = (uint8_t)v;
        en_seq_mode = (uint8_t)v;
    } else if (k == K_SRATE) {
        proj.seq_rate = (uint8_t)v;
        en_seq_rate = (uint8_t)v;
    } else if (k == K_SSHIFT) {                     /* the pattern one step along (+) or back (-), round its length */
        int len = proj.seq_len;
        uint8_t nn[EN_SEQ_MAX], vv[EN_SEQ_MAX];
        for (n = 0; n < len; n++) {
            nn[(n + len + v) % len] = proj.seq_note[n];
            vv[(n + len + v) % len] = proj.seq_vel[n];
        }
        for (n = 0; n < len; n++)
            seq_put(n, nn[n], vv[n]);
    } else if (k == K_SCLR) {
        for (n = 0; n < EN_SEQ_MAX; n++)
            seq_put(n, 0, proj.seq_vel[n]);
        say("PATTERN", "CLEARED");
    }
    mark_dirty();
}

static int knob_get(int k)
{
    if (k == K_SSTEP)
        return ui.ed_s;
    if (k == K_SNOTE)
        return proj.seq_note[ui.ed_s] - 1;
    if (k == K_SLVL)
        return proj.seq_note[ui.ed_s] ? proj.seq_vel[ui.ed_s] : 0;
    if (k == K_SLEN)
        return proj.seq_len;
    if (k == K_SMODE)
        return proj.seq_mode;
    if (k == K_SRATE)
        return proj.seq_rate;
    if (k == K_SSHIFT || k == K_SCLR)
        return 0;
    if (k < P_NPARAMS)
        return proj.par[k];
    if (k == K_LEDS)
        return proj.leds;
    if (k == K_CPU)
        return (int)cpu_now();
    return 0;
}
static void knob_range(int k, int *lo, int *hi)
{
    if (k >= K_SSTEP) {
        *lo = k == K_SNOTE ? -1 : k == K_SLVL ? 5 : k == K_SLEN ? 1 : k == K_SSHIFT ? -1 : 0;
        *hi = k == K_SSTEP ? proj.seq_len - 1 : k == K_SNOTE ? 3 * seq_ns() - 1 : k == K_SLVL ? 99 : k == K_SLEN ? EN_SEQ_MAX :
              k == K_SMODE ? 2 : k == K_SRATE ? 3 : 1;
    } else if (k < P_NPARAMS) {
        *lo = en_param_info(k)->lo;
        *hi = en_param_info(k)->hi;
    } else {
        *lo = 0;
        *hi = k == K_LEDS ? 2 : k == K_CPU ? 100 : 0;
    }
}
static const char *knob_name(int k)
{
    if (k < P_NPARAMS)
        return en_param_info(k)->name;
    return k == K_LEDS ? "Lights" : k == K_CPU ? "CPU" : k == K_SSTEP ? "Step" : k == K_SNOTE ? "Note" : k == K_SLVL ? "Level" :
           k == K_SLEN ? "Length" : k == K_SMODE ? "Plays" : k == K_SRATE ? "Rate" : k == K_SSHIFT ? "Shift" : k == K_SCLR ? "Clear" : "";
}
static void knob_text(int k, char *b)
{
    int v = knob_get(k);
    if (k < P_NPARAMS) {
        en_param_text(k, v, b);
    } else if (k >= K_SSTEP) {
        static const char *const MODE[3] = {"Both", "Seq only", "Loops"}, *const RATE[4] = {"1/8", "1/16", "1/4", "1/2"};
        const char *n = "Turn";
        char t[8];
        if (k == K_SSTEP) {
            itoa_u((uint32_t)v + 1u, b);
            while (*b)
                b++;
            *b++ = '/';
            itoa_u((uint32_t)proj.seq_len, b);
            return;
        }
        if (k == K_SNOTE) {
            if (v < 0) {
                n = "Rest";
            } else {
                int m = en_seq_midi(v);                  /* its name and octave: C#4 */
                int j = 0;
                const char *nm = EN_NOTE_NAME[m % 12];
                n = t;
                while (*nm)
                    t[j++] = *nm++;
                t[j++] = (char)('0' + m / 12 - 1);
                t[j] = 0;
            }
        } else if (k == K_SLVL || k == K_SLEN) {
            if (k == K_SLVL && v <= 0) {
                n = "-";
            } else {
                itoa_u((uint32_t)v, b);
                if (k == K_SLVL) {
                    while (*b)
                        b++;
                    *b++ = '%';
                    *b = 0;
                }
                return;
            }
        } else if (k == K_SMODE) {
            n = MODE[v];
        } else if (k == K_SRATE) {
            n = RATE[v];
        }
        while ((*b++ = *n++))
            ;
    } else if (k == K_LEDS) {                    /* On: the keys, and the unlit buttons glow; Keys: no glow */
        const char *n = v == 2 ? "Keys" : v ? "On" : "Off";
        while ((*b++ = *n++))
            ;
    } else if (k == K_CPU) {
        itoa_u((uint32_t)v, b);
        while (*b)
            b++;
        *b++ = '%';
        *b = 0;
    } else {
        b[0] = 0;
    }
}

static void knob_set(int k, int v)
{
    int lo, hi;
    if (k == K_CPU || k == K_NONE)
        return;
    knob_range(k, &lo, &hi);
    v = v < lo ? lo : v > hi ? hi : v;
    if (v == knob_get(k))
        return;
    if (k >= K_SSTEP) {
        seq_set(k, v);                            /* the sequencer: the project's, saved with it */
        return;
    }
    if (k < P_NPARAMS) {
        proj.par[k] = (int16_t)v;
        en_set(k, v);
    } else if (k == K_LEDS) {
        proj.leds = (uint8_t)v;
    }
    mark_dirty();
}

/* knob acceleration by speed (X0X's): a few clicks are one step each however quick, so small
 * corrections stay exact; a longer quick turn speeds up to 8 a detent, so half a turn sweeps 0-100.
 * Small ranges never accelerate. */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
#ifdef PLAT_HOST
    if (plat_host_exact) {                     /* TIDE: the simulator's "spin" (accel_off was never set from it, and a
                                                * second spin a millisecond after the first was sped up) */
        ui.enc_run[role] = 0;
        return s;
    }
#endif
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    return s * (int32_t)m;
}

static void turn(int role, int k, int32_t e)
{
    int lo, hi;
    if (!e || k == K_NONE || k == K_CPU)
        return;
    knob_range(k, &lo, &hi);
    knob_set(k, knob_get(k) + accel(role, e, hi - lo));
}

/* ------------------------------------------------------------- the pool --- */
static void toggle_note(int pc)                 /* a key: its note in or out of the scale */
{
    int rel = (pc - proj.par[P_ROOT] + 12) % 12;
    uint32_t p = proj.pool ^ (1u << rel);
    if (rel == 0) {
        warn("THE ROOT STAYS", "(SETUP)");
        return;
    }
    if (pool_count(p) < 3) {
        warn("3 NOTES", "AT LEAST");
        return;
    }
    proj.pool = (uint16_t)p;
    en_pool(p);
    say(p >> rel & 1u ? "ADDED" : "REMOVED", EN_NOTE_NAME[pc]);
    mark_dirty();
}

static void set_mode(int m)
{
    m = (m % EN_NMODES + EN_NMODES) % EN_NMODES;
    proj.par[P_MODE] = (int16_t)m;
    proj.pool = EN_MODE_POOL[m];
    en_set(P_MODE, m);
    en_pool(proj.pool);
    say("MODE", EN_MODE_NAME[m]);
    mark_dirty();
}

static void set_piece(int i)                    /* the piece playing kept as it is; piece i as it was left */
{
    project_piece(i);
    project_apply();
    en_seed(plat_ms());
    en_regrow();
    say_as("PIECE", piece_name(proj.piece), 0);
    sp_piece();                                  /* a screen reader: the piece with its key and tempo */
    mark_dirty();
}

/* ------------------------------------------------------------ buttons --- */
static void set_view(int v)
{
    ui.view = (uint8_t)v;
    ui.touched = -1;
}

static void button(int b)
{
    int v;
    if ((b == B_ENV && ui.view == V_PAD) || (b == B_ARP && ui.view == V_BELLS) || (b == B_LFO && ui.view == V_BASS)) {
        ui.from_bells = (uint8_t)(b == B_ARP);
        set_view(V_SOUND);                       /* the page's button again: the sounds of the pad, the bells and the bass */
        return;
    }
    if (b == B_ARP && ui.view == V_SOUND && ui.from_bells) {
        ui.from_bells = 0;
        set_view(V_NOTES);                       /* and once more: the bells' sequencer */
        return;
    }
    for (v = 0; v < NVIEWS; v++)                 /* a page's button: its page */
        if (VIEW_BTN[v] == b) {
            set_view(v);
            return;
        }
    switch (b) {
    case B_EDIT:
        en_next();
        say("NEXT CHORD", en_playing ? "ON THE BAR" : 0);
        break;
    case B_PLAY:
        sp_tp.playing = !en_playing;
        sp_tp.play_t = plat_ms();
        if (en_playing) {
            en_play(0);
            say("RESTING", 0);
        } else {
            en_seed(plat_ms());
            en_play(1);
            say("GROWING", 0);
        }
        break;
    case B_REC:
        say("FREEZE", en_frozen ? "OFF" : "ON");
        en_freeze(!en_frozen);                   /* the engine takes it at its next block */
        break;
    case B_OCTDN: case B_OCTUP:
        knob_set(P_BOCT, proj.par[P_BOCT] + (b == B_OCTUP ? 1 : -1));
        {
            char t[8];
            en_param_text(P_BOCT, proj.par[P_BOCT], t);
            say("BELL OCTAVE", t);
        }
        break;
    case B_SAVE:
        if (project_save() == 0) {
            ui.dirty = 0;
            say("SAVED", 0);
        } else {
            warn("NOT SAVED", "FLASH ERROR");
        }
        break;
    default: break;
    }
}

/* MIDI in (USB and the TRS jack): channel 1 notes add or remove their note from the scale; clock and
 * start / stop drive the grid */
static void midi_in(void)
{
    uint32_t pkt;
    while (plat_midi_in(&pkt, 0)) {
        uint32_t st = (pkt >> 8) & 0xFFu, n = (pkt >> 16) & 0x7Fu, v = pkt >> 24;
        if (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu)
            en_clock(st == 0xF8u ? EN_CLK_TICK : st == 0xFAu ? EN_CLK_START : st == 0xFBu ? EN_CLK_CONTINUE : EN_CLK_STOP);
        else if (st == 0x90u && v)
            toggle_note((int)(n % 12u));
    }
}

/* HELP CARDS (X0X's): hold one button alone for HELP_HOLD and a card says what it does. A key, a
 * turn or another button puts it away; letting go after its card does nothing else. PLAY acts on
 * its press, and SEL has no job here: neither has a card. */
#define HELP_HOLD 900u
#define RESET_HOLD 1500u
/* SOUNDS: four complete sounds for each of the pad, the bells and the bass (a type with its tone, octave, brightness...),
 * a held page button steps them and its card says which: the layer by the button (ENV, ARP, LFO) */
static const uint8_t SND_N[3] = {12, 12, 12};          /* how many complete sounds each layer has */
static const char *const SND_NAME[3][12] = {
    {"AURORA WASH", "GLASS HALL", "DISTANT ORGAN", "BINARY STAR", "BLACK HOLE", "WORMHOLE", "QUASAR", "RED GIANT", "PULSAR", "NOVA", "COMET", "EXPLORER"},
    {"STARLIGHT", "SOFT CHIMES", "SONAR", "DRY WOOD", "DEEP GONG", "CRYSTAL", "SINGING BOWL", "STEEL PAN", "BEACON", "SAW PLUCK", "SQUARE PLUCK", "SCAN"},
    {"DEEP SUB", "HOLLOW TRIANGLE", "SLOW DRONE", "SOFT PULSE", "VOID", "REACTOR", "ORGAN HUM", "THRUM", "BREATH", "TIDAL", "SINGULARITY", "SCRAPER"},
};
static const char *const SND_DESC[3][12] = {
    {"WIDE, WARM SAW WASH", "COLD FM, BELL OVERTONES", "HOLLOW, DARK AND FAR", "TWO VOICES, SLOWLY BEATING", "VERY LOW, DARK, HEAVY", "SWIRLING, PHASING", "BRIGHT, DRIVING, INTENSE", "WARM, SLOW AND LOW", "THIN, GLASSY, SHIMMERING", "WIDE, BRIGHT BLOOM", "AIRY, LIKE A WIND", "SLOW, GRITTY FUZZ SWELL"},
    {"HIGH, LONG, GLASSY", "THE CLASSIC BELL", "SHORT, DRY BLIPS", "LOW, QUICK MARIMBA", "DEEP, LONG BLOOM", "HIGH, PURE RING", "SLOW BLOOM, LONG RING", "WARM, BRIGHT, SHORT", "PURE, DISTANT PING", "SHARP, BUZZY, SHORT", "HOLLOW, SHARP, SHORT", "BRIGHT SURVEY PING"},
    {"PURE, LOW SINE", "ROUND AND HOLLOW", "LOW, SOFT SAW", "SOFT SQUARE", "BEATING, VERY LOW", "SAW AND SQUARE", "WARM LOW DRAWBARS", "SOFT, BUZZING SAWS", "SLOW SWELLING SINE", "SLOW ROLLING SINE", "VERY LOW, DARK", "GROWLING, DRIVEN SAWS"},
};
static const uint8_t SND_PAR[3][3] = {{P_PADTONE, P_BRIGHT, P_SWELL}, {P_BELLTYPE, P_BTONE, P_BOCT}, {P_BASSTYPE, P_BASSOCT, P_GLIDE}};
static const int8_t SND_VAL[3][12][3] = {
    {{3, 60, 70}, {4, 70, 80}, {5, 25, 85}, {2, 30, 90}, {0, 15, 95}, {1, 50, 60}, {6, 50, 50}, {7, 35, 85}, {8, 75, 40}, {9, 80, 90}, {10, 55, 60}, {11, 45, 95}},   /* Aurora, Glass, Hollow, Choir, Abyss; bright, swell */
    {{1, 70, 1}, {0, 40, 0}, {2, 55, 0}, {3, 30, -1}, {4, 35, -1}, {5, 75, 1}, {6, 40, 0}, {7, 50, 0}, {8, 25, 1}, {9, 60, 0}, {10, 45, 0}, {11, 65, 1}},   /* Glass, Chime, Plink, Wood, Gong, Crystal, Bowl, Steel, Beacon, Saw, Square; tone, octave */
    {{0, 0, 30}, {1, 0, 20}, {2, -1, 50}, {3, 0, 10}, {4, -1, 40}, {5, 0, 15}, {6, 0, 25}, {7, -1, 35}, {8, 0, 45}, {9, 0, 40}, {10, -1, 50}, {11, 0, 20}},   /* Sub, Triangle, Drone, Pulse, Void, Reactor, Hum, Thrum, Breath; octave, glide */
};
static int snd_layer(int b) { return b == B_ENV ? 0 : b == B_ARP ? 1 : 2; }
static void cycle_sound(int b)
{
    const int l = snd_layer(b), n = ui.snd[l] % SND_N[l];     /* the next of its sounds (the first, if none yet) */
    int j;
    for (j = 0; j < 3; j++)
        knob_set(SND_PAR[l][j], SND_VAL[l][n][j]);
    ui.snd[l] = (uint8_t)(n + 1);
    ui.help = (uint8_t)(b + 1);                  /* the card: it goes when the button does */
}

static void help_tick(uint32_t btn, uint32_t keys)
{
    uint32_t now = plat_ms();
    int i;
    if (ui.help) {
        uint32_t m = 1u << (ui.help - 1);
        if (btn != m || keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0)
            ui.help = 0;
        return;
    }
    if (!btn || (btn & (btn - 1u)) || keys)
        return;
    if (btn == 1u << B_ENV || btn == 1u << B_ARP || btn == 1u << B_LFO) {   /* these three have no card: held, they change the sound */
        const int b = btn == 1u << B_ENV ? B_ENV : btn == 1u << B_ARP ? B_ARP : B_LFO;
        if (!(ui.btn_used & btn) && now - ui.down_t[b] >= HELP_HOLD && (int32_t)(ui.turn_t - ui.down_t[b]) <= 0) {
            ui.btn_used |= btn;                  /* its release now does nothing */
            cycle_sound(b);
        }
        return;
    }
    for (i = 0; i < NB; i++)
        if (btn == 1u << i && i != B_PLAY && i != B_SEL && !(ui.btn_used & btn) && now - ui.down_t[i] >= HELP_HOLD &&
            (int32_t)(ui.turn_t - ui.down_t[i]) <= 0) {
            ui.help = (uint8_t)(i + 1);
            ui.btn_used |= btn;                  /* its release now does nothing */
        }
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int32_t e;
    ch = btn ^ ui.btn;
    ui.btn = btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (i == B_SAVE)
                ui.reset_done = 0;
            if (i == B_PLAY)                   /* transport on the press */
                button((int)i);
        } else if (!(ui.btn_used & m) && i != B_PLAY) {
            button((int)i);
        }
    }
    ch = keys ^ ui.keys;
    ui.keys = keys;
    for (i = 0; i < NKEYS; i++)
        if ((ch & keys) >> i & 1u)
            toggle_note((int)((5u + i) % 12u));  /* key 0 is F3 */
    if (btn || keys || ch)
        ui.act_t = plat_ms();
    midi_in();
    if ((e = plat_enc(EN_SELECT)) != 0) {        /* SELECT: the pages; with HOME held, the tempo */
        if (btn >> B_HOME & 1u) {
            turn(EN_SELECT, P_TEMPO, e);
            ui.btn_used |= 1u << B_HOME;
            if (ui.view == V_PULSE) {            /* Tempo is the Ground page's third knob */
                ui.touched = 2;
                ui.touch_until = plat_ms() + 1200u;
            } else {
                char t[8];
                itoa_u((uint32_t)proj.par[P_TEMPO], t);
                say("TEMPO", t);
            }
        } else {
            int v = (int)ui.view + (e > 0 ? 1 : -1);
            if (v >= 0 && v < NVIEWS)
                set_view(v);
        }
        ui.turn_t = plat_ms();
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {
        set_mode(proj.par[P_MODE] + (e > 0 ? 1 : -1));
        ui.turn_t = plat_ms();
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        set_piece(proj.piece + (e > 0 ? 1 : -1));
        ui.turn_t = plat_ms();
    }
    if ((btn >> B_SAVE & 1u) && !ui.reset_done && plat_ms() - ui.down_t[B_SAVE] > RESET_HOLD) {
        ui.reset_done = 1;                     /* held: the piece back to its recipe (not saved) */
        ui.btn_used |= 1u << B_SAVE;
        ui.help = 0;
        project_piece_reset();
        project_apply();
        en_regrow();
        say("RESET", piece_name(proj.piece));
        mark_dirty();
    }
    for (i = 0; i < 4; i++)
        if ((e = plat_enc(EN_K1 + (int)i)) != 0) {
            turn(EN_K1 + (int)i, VIEW_KNOB[ui.view][i], e);
            ui.touched = (int8_t)i;
            ui.touch_until = plat_ms() + 1200u;
            ui.act_t = ui.turn_t = plat_ms();
        }
    help_tick(btn, keys);
}

/* ------------------------------------------------------------- screen --- */
/* three bands: the header (28 px), the garden (144), the knobs (68) */
#define HDR_H 28
#define MAIN_Y 28
#define MAIN_H 144
#define KNB_Y 172
#define KNB_H 68

static uint32_t hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

/* a rectangle with rounded corners (radius r, up to 6) */
static void cv_round(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    static const uint8_t IN[7][6] = {{0}, {1}, {1, 0}, {2, 1, 0}, {2, 1, 0, 0}, {3, 2, 1, 0, 0}, {4, 2, 1, 1, 0, 0}};
    int32_t j;
    if (r > 6)
        r = 6;
    if (r > h / 2)
        r = h / 2;
    cv_rect(x, y + r, w, h - 2 * r, c);
    for (j = 0; j < r; j++) {
        int32_t d = IN[r][j];
        cv_rect(x + d, y + j, w - 2 * d, 1, c);
        cv_rect(x + d, y + h - 1 - j, w - 2 * d, 1, c);
    }
}

/* a filled circle of radius r (0..6) centred on (cx, cy): HW[r][d] is the half width d rows from the middle */
static void cv_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    static const uint8_t HW[7][7] = {{0}, {1, 0}, {2, 1, 0}, {3, 2, 2, 0}, {4, 4, 3, 2, 0}, {5, 5, 4, 4, 3, 0},
                                     {6, 6, 5, 5, 4, 3, 0}};
    int32_t j;
    if (r <= 0) {
        cv_rect(cx, cy, 1, 1, c);
        return;
    }
    if (r > 6)
        r = 6;
    for (j = -r + 1; j < r; j++) {
        int32_t w = HW[r][j < 0 ? -j : j];
        cv_rect(cx - w, cy + j, 2 * w + 1, 1, c);
    }
}

static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - text_w(f, s) / 2, y, f, s, c);
}

/* anti-aliased drawing (X0X's): a pixel blended over the canvas, a disc, and a knob's ring */
static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

static void disc(float cx, float cy, float r, uint16_t c)
{
    int32_t x0 = (int32_t)fm_floorf(cx - r - 1.0f), x1 = (int32_t)(cx + r + 1.0f);
    int32_t y0 = (int32_t)fm_floorf(cy - r - 1.0f), y1 = (int32_t)(cy + r + 1.0f), x, y;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d = fm_sqrtf(dx * dx + dy * dy);
            px_blend(x, y, c, (uint32_t)(fm_clampf(r - d + 0.5f, 0.0f, 1.0f) * 16.0f + 0.5f));
        }
}

/* atan2 in turns, 0..1 from +x going clockwise on screen (y down) */
static float turns(float y, float x)
{
    float ax = fm_fabsf(x), ay = fm_fabsf(y), a = ax < ay ? ax / (ay + 1e-9f) : ay / (ax + 1e-9f), s = a * a, r;
    r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;   /* atan on [0, 1] */
    if (ay > ax)
        r = 1.57079637f - r;
    if (x < 0.0f)
        r = FM_PI - r;
    if (y < 0.0f)
        r = FM_TWO_PI - r;
    return r * (1.0f / FM_TWO_PI);
}

/* a knob: a 270-degree track from 7:30 to 4:30, anti-aliased, round ends; the value filled from
 * the start (or from the top, for a centred value) and a round handle */
static void arc(int32_t cx, int32_t cy, int32_t r, float v, uint16_t track, uint16_t fill, uint16_t bg, int bipolar)
{
    const float th = 1.6f, a0 = 0.375f, sweep = 0.75f;      /* a thin ring (3.4: the broad arc) */
    float ro = (float)r, ri = ro - th, rm = ro - th * 0.5f, fx = (float)cx + 0.5f, fy = (float)cy + 0.5f, lo, hi;
    int32_t x, y;
    v = fm_clampf(v, 0.0f, 1.0f);
    lo = bipolar ? (v < 0.5f ? v : 0.5f) : 0.0f;
    hi = bipolar ? (v < 0.5f ? 0.5f : v) : v;
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            float dx = (float)x, dy = (float)y, d = fm_sqrtf(dx * dx + dy * dy), t, a;
            a = fm_clampf(ro + 0.5f - d, 0.0f, 1.0f) * fm_clampf(d - ri + 0.5f, 0.0f, 1.0f);
            if (a <= 0.0f)
                continue;
            t = turns(dy, dx) - a0;
            if (t < 0.0f)
                t += 1.0f;
            t /= sweep;
            if (t > 1.0f)
                continue;
            px_blend(cx + x, cy + y, (t >= lo && t <= hi) ? fill : track, (uint32_t)(a * 16.0f + 0.5f));
        }
    {
        float e0 = a0 * FM_TWO_PI, e1 = (a0 + sweep) * FM_TWO_PI, ev = (a0 + sweep * v) * FM_TWO_PI;
        float el = (a0 + sweep * lo) * FM_TWO_PI;
        disc(fx + fm_cosf(e0) * rm - 0.5f, fy + fm_sinf(e0) * rm - 0.5f, th * 0.5f, lo <= 0.0f && hi > 0.0f ? fill : track);
        disc(fx + fm_cosf(e1) * rm - 0.5f, fy + fm_sinf(e1) * rm - 0.5f, th * 0.5f, hi >= 1.0f ? fill : track);
        if (hi > lo)
            disc(fx + fm_cosf(el) * rm - 0.5f, fy + fm_sinf(el) * rm - 0.5f, th * 0.5f, fill);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 2.0f, bg);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 1.3f, fill);
    }
}

static void caps(char *d, const char *s, int n)  /* s in capitals, at most n - 1 characters */
{
    int i;
    for (i = 0; i < n - 1 && s[i]; i++)
        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static uint16_t mix(uint16_t a, uint16_t b, int t)   /* t 0..16: a -> b */
{
    int r, g, bl;
    if (t <= 0)
        return a;
    if (t >= 16)
        return b;
    r = ((a >> 11) * (16 - t) + (b >> 11) * t) / 16;
    g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) / 16;
    bl = ((a & 31) * (16 - t) + (b & 31) * t) / 16;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
static int q16(float x) { return x <= 0.0f ? 0 : x >= 1.0f ? 16 : (int)(x * 16.0f + 0.5f); }

static void tag(int32_t *x, const char *s, uint16_t bg, uint16_t fg)
{
    int32_t w = text_w(&FONT_XS, s) + 10;
    cv_round(*x, 6, w, 16, 6, bg);
    cv_text(*x + 5, 7, &FONT_XS, s, fg);
    *x += w + 4;
}

/* the battery (plat_battery): 0 (low) .. 3 bars, 4 a USB host powers the FM-1, -1 not read yet. The
 * simulator's "battery N" (host.c) stands in for it */
#ifdef PLAT_HOST
static int8_t batt_host = -2;                  /* -2: plat_battery's */
static int batt(void) { return batt_host > -2 ? batt_host : plat_battery(); }
#else
#define batt() plat_battery()
#endif
#define K_LOW RGB(196, 84, 52)                 /* the battery at one bar or none */
#define BATT_W 20                              /* the body 18 wide and its nub */
/* lying down at the header's right, its middle on the beat light's: three bars, rust at one or none; a
 * bolt instead on USB power; nothing until it is read */
static void draw_batt(int32_t x, int b)
{
    static const int8_t BOLT[7][2] = {{10, 2}, {9, 2}, {8, 2}, {7, 5}, {9, 2}, {8, 2}, {7, 2}};
    uint16_t c = b <= 1 ? K_LOW : K_DIM;
    int i;
    cv_round(x, 9, 18, 10, 2, c);
    cv_rect(x + 1, 10, 16, 8, K_BG);
    cv_rect(x + 18, 12, 2, 4, c);
    if (b == 4) {
        for (i = 0; i < 7; i++)
            cv_rect(x + BOLT[i][0], 10 + i, BOLT[i][1], 1, K_TEXT);
        return;
    }
    for (i = 0; i < b && i < 3; i++)
        cv_rect(x + 2 + i * 5, 11, 4, 6, b <= 1 ? K_LOW : K_PAD);
}
static const char *batt_words(int b)
{
    static const char *const W[5] = {"Battery low", "Battery one third", "Battery two thirds", "Battery full",
                                     "On USB power"};
    return b >= 0 && b <= 4 ? W[b] : 0;
}

/* the header: the piece in a tag, its root and mode; on the right, the battery, the tempo with a slow
 * beat light (a play triangle while resting) and a dot while there is something unsaved. Messages take
 * its place for a moment. */
static void draw_header(void)
{
    char t[24];
    int msg = plat_ms() < ui.msg_until;
    uint32_t h = hash(hash(hash(2166136261u, proj.piece | (uint32_t)en_field_root << 8 | (uint32_t)en_field_pool << 12),
                           en_playing | ui.dirty << 4 | (uint32_t)msg << 5 | (uint32_t)en_ext << 6 | (uint32_t)proj.par[P_MODE] << 8),
                      (uint32_t)proj.par[P_TEMPO] | (ui.view == V_SETUP ? (cpu_now() << 8 ^ cpu_pk << 15 ^ (uint32_t)en_shed << 22) & 0xFFFF00u : 0u) |
                      (uint32_t)(batt() + 1) << 24);
    if (msg)
        h = hash(hash(h, (uint32_t)ui.msg[0][0] << 8 | ui.msg[0][1]), ui.msg_until);
    if (en_playing)
        h = hash(h, (en_bars / 4u) & 1u);
    if (h == ui.sig[0])
        return;
    ui.sig[0] = h;
    cv_begin(240, HDR_H, K_BG);
    if (msg) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], K_TEXT);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], K_ACC);
    } else {
        int32_t x = 232, w;
        if (batt() >= 0) {
            x -= BATT_W;
            draw_batt(x, batt());
            x -= 6;
        }
        if (ui.dirty) {                            /* unsaved */
            cv_round(x - 5, 12, 5, 5, 2, K_DIM);
            x -= 11;
        }
        if (en_ext) {
            t[0] = 'E';
            t[1] = 'X';
            t[2] = 'T';
            t[3] = 0;
        } else {
            itoa_u((uint32_t)proj.par[P_TEMPO], t);
        }
        if (ui.view == V_SETUP) {                 /* Setup: the audio load too */
            char c[24] = "CPU ", *e;              /* "CPU 41 PK 55", and "THIN 2" before it while the guard sheds */
            itoa_u(cpu_now(), c + 4);
            for (e = c; *e; e++)
                ;
            *e++ = ' ';
            *e++ = 'P';
            *e++ = 'K';
            *e++ = ' ';
            itoa_u(cpu_pk, e);
            x -= text_w(&FONT_XS, c);
            cv_text(x, 8, &FONT_XS, c, K_DIM);
            x -= 8;
            if (en_shed) {
                char g[8] = "THIN ";
                itoa_u(en_shed, g + 5);
                x -= text_w(&FONT_XS, g);
                cv_text(x, 8, &FONT_XS, g, K_ACC);
                x -= 8;
            }
        }
        if (ui.view == V_SETUP && en_shed) {
            x += 6;                               /* (the guard's words take the tempo's and the beat light's room) */
        } else {
            x -= text_w(&FONT_S, t);
            cv_text(x, 6, &FONT_S, t, en_playing ? K_TEXT : K_DIM);
            x -= 16;
            if (en_playing) {                     /* a slow beat light */
                int on = ((en_bars / 4u) & 1u) == 0u;
                cv_round(x, 9, 10, 10, 5, on ? K_PAD : K_PAD_T);
            } else {
                int32_t j;                        /* resting: a play triangle */
                for (j = 0; j < 5; j++)
                    cv_rect(x + 2 + j, 9 + j, 1, 11 - 2 * j, K_DIM);
            }
        }
        w = text_w(&FONT_B, piece_name(proj.piece)) + 12;   /* the piece, in a coral tag */
        cv_round(4, 4, w, 20, 6, K_TEXT);
        cv_text(10, 6, &FONT_B, piece_name(proj.piece), K_BG);
        w += 10;                                  /* the harmonic field as it is now (it leaves home over the hours):
                                                   * its root, then its mode, where they clear the right side */
        {
            char f[16], *m;
            en_field_name(f);
            for (m = f; *m && *m != ' '; m++)
                ;
            if (*m)
                *m++ = 0;
            if (w + text_w(&FONT_XS, f) + 4 <= x) {
                w = cv_text(w, 8, &FONT_XS, f, K_TEXT);
                if (w + 3 + text_w(&FONT_XS, m) + 4 <= x)
                    cv_text(w + 3, 8, &FONT_XS, m, K_DIM);
            }
        }
    }
    cv_blit(0, 0);
}

/* the garden: the scale as a ring of twelve, the chord lit in it; the four bell loops around it, each
 * a ring of its steps with its notes on it and its playhead going round; the three pulses on the
 * right, the four layers' levels on the left */
#define CX 120
#define CY 84
static const int32_t LOOP_R[EN_NLOOP] = {42, 47, 52, 57};   /* 5 apart (7 until Tomorrow's Man's TESTING #40): room for the wheel */

static void polar(int32_t cx, int32_t cy, float r, int i, int n, int32_t *x, int32_t *y)
{
    float a = (float)i * (FM_TWO_PI / (float)n);  /* step i of n, clockwise from the top */
    float sx = fm_sinf(a) * r, sy = fm_cosf(a) * r;
    *x = cx + (int32_t)(sx + (sx < 0.0f ? -0.5f : 0.5f));
    *y = cy - (int32_t)(sy + (sy < 0.0f ? -0.5f : 0.5f));
}

static const char *chord_now(char *nm)          /* the chord's name, as the garden shows it ("Em7") */
{
    int pcs[EN_NPAD + 1], k;
    pcs[0] = en_chord_root;
    for (k = 0; k < EN_NPAD; k++)
        pcs[k + 1] = en_chord[k] % 12;
    return en_chord_name(pcs, EN_NPAD + 1, nm);
}

/* SAMSARA: the wheel (Tomorrow's Man, TESTING #37: "a rendition of the Wheel of Samsara"). Eight spokes and a hub inside the
 * ring of twelve, which is its rim: the notes are the rim's jewels. It turns one spoke's step a chord (turn: the way
 * to the next chord, 0..1), so it stands still at Hold and on a frozen chord, and with eight spokes alike a new
 * chord carries on where the last one ended. No arctangent: a pixel is turned into the wheel's frame and folded
 * into the wedge between one spoke and the next, where it is near one of two axes. One square root a pixel. */
static int32_t tide_px(void);
#define WH_RIM 33.0f                            /* the ring of twelve's radius (24 until TESTING #40: "larger") */
/* the centre: a body that follows the pad's colour (the Colour knob): a star for the Solar, a wormhole for the Wormhole, a binary star for the Binary, a quasar for the Quasar, a nebula for the Aurora, a
 * neutron star for the Glass, a ring nebula for the Hollow and a black hole for the Abyss. All turn with the drift; tl is the tide's
 * brightness, 5..16. One or two square roots a pixel, a few more for the nebula's blobs. */
enum { BODY_STAR, BODY_NEBULA, BODY_NEUTRON, BODY_RING, BODY_HOLE, BODY_WORM, BODY_BINARY, BODY_QUASAR, BODY_PULSAR, BODY_NOVA, BODY_COMET, BODY_PLANET };
static int body_of(int tone) { return tone == 3 ? BODY_NEBULA : tone == 4 ? BODY_NEUTRON : tone == 5 ? BODY_RING : tone == 0 ? BODY_HOLE
                                                                                                                                                                                    : tone == 1 ? BODY_WORM : tone == 2 ? BODY_BINARY : tone == 6 ? BODY_QUASAR : tone == 8 ? BODY_PULSAR : tone == 9 ? BODY_NOVA : tone == 10 ? BODY_COMET : tone == 11 ? BODY_PLANET : BODY_STAR; }

static float ring_cov(float ru, float rv, float ra, float rb)   /* an ellipse's line, about 1.3 px wide: coverage 0..1 */
{
    float f = (ru / ra) * (ru / ra) + (rv / rb) * (rv / rb) - 1.0f;
    float gx = 2.0f * ru / (ra * ra), gy = 2.0f * rv / (rb * rb), g = fm_sqrtf(gx * gx + gy * gy);
    return g > 0.0f ? fm_clampf(1.15f - fm_fabsf(f) / g, 0.0f, 1.0f) : 0.0f;
}

static void draw_wheel(float turn, int tl)
{
    const int body = body_of(knob_get(P_PADTONE));
    /* turn: the engine's sixteenths over 128 (32 beats), so every body moves with the tempo, and every phase below is a whole number of turns of it */
    const float a = turn * FM_TWO_PI, bfr = turn * 32.0f - (float)(int)(turn * 32.0f), b8 = turn * 4.0f - (float)(int)(turn * 4.0f), bp = fm_cosf(a * 32.0f), cs = fm_cosf(a), sn = fm_sinf(a);
    const uint16_t sun = mix(K_SUN_T, K_SUN, tl);
    int32_t x, y, R = (int32_t)WH_RIM + 2;
    for (y = -R; y <= R; y++)
        for (x = -R; x <= R; x++) {
            float fx = (float)x, fy = (float)y, d2 = fx * fx + fy * fy, d, cov, g;
            if (d2 > (WH_RIM + 2.0f) * (WH_RIM + 2.0f))
                continue;
            d = fm_sqrtf(d2);
            if (body == BODY_STAR) {                                           /* a white-hot core, a warm glow, eight rays */
                const float pr = WH_RIM * 0.26f, gr = WH_RIM * (0.58f + 0.04f * bp);   /* the glow swells on the beat */
                float u = fm_fabsf(fx * cs + fy * sn), v = fm_fabsf(fy * cs - fx * sn), k;
                if (d < gr) {
                    g = 1.0f - d / gr;
                    px_blend(CX + x, CY + y, sun, (uint32_t)(g * g * 9.0f + 0.5f));
                }
                if (v > u) {
                    k = u;
                    u = v;
                    v = k;
                }
                cov = 0.0f;
                if (u > pr * 0.5f && u < WH_RIM * 0.92f)                       /* the long rays, on the axes */
                    cov = fm_clampf(1.1f * (1.0f - u / (WH_RIM * 0.92f)) - v + 0.5f, 0.0f, 1.0f);
                k = (u + v) * 0.70710678f;
                if (k > pr * 0.5f && k < WH_RIM * 0.6f)                        /* the short ones, between */
                    cov = fm_maxf(cov, 0.8f * fm_clampf(0.9f * (1.0f - k / (WH_RIM * 0.6f)) - fm_fabsf(u - v) * 0.70710678f + 0.5f, 0.0f, 1.0f));
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, sun, (uint32_t)(cov * 16.0f + 0.5f));
                cov = fm_clampf(pr + 0.5f - d, 0.0f, 1.0f);                    /* the core, white at its middle */
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, mix(K_SUN, K_FROST, (int)(16.0f * (1.0f - d / pr) + 0.5f)), (uint32_t)(cov * 16.0f + 0.5f));
            } else if (body == BODY_NEBULA) {                                  /* four soft clouds drifting round each other, and a few stars */
                static const uint16_t NC[4] = {RGB(214, 84, 196), RGB(64, 206, 190), RGB(140, 112, 255), RGB(255, 150, 190)};
                static const float NR[4] = {0.50f, 0.42f, 0.38f, 0.30f}, NO[4] = {0.30f, 0.34f, 0.26f, 0.12f};
                int i;
                for (i = 0; i < 4; i++) {
                    float ang = a * (float)(1 + i % 3) + 1.7f * (float)i, cx = fm_cosf(ang) * NO[i] * WH_RIM, cy = fm_sinf(ang + 0.9f) * NO[i] * WH_RIM * 0.8f;
                    float dx = fx - cx, dy = fy - cy, rr = NR[i] * WH_RIM;
                    g = 1.0f - fm_sqrtf(dx * dx + dy * dy) / rr;
                    if (g > 0.0f)
                        px_blend(CX + x, CY + y, NC[i], (uint32_t)(g * g * (6.0f + (float)tl * 0.4f) + 0.5f));
                }
            } else if (body == BODY_NEUTRON) {                                 /* a tiny, hard blue-white core, a halo, and two beams sweeping round */
                const float cb = fm_cosf(a * 2.0f), sb = fm_sinf(a * 2.0f);
                float u = fx * cb + fy * sb, v = fy * cb - fx * sb, au = fm_fabsf(u);
                if (d < WH_RIM * 0.36f) {
                    g = 1.0f - d / (WH_RIM * 0.36f);
                    px_blend(CX + x, CY + y, RGB(110, 160, 255), (uint32_t)(g * g * g * 13.0f + 0.5f));
                }
                if (au > 2.5f && au < WH_RIM * 0.97f) {                        /* the beams: narrow, fading outwards, a half-turn apart */
                    float wd = 1.5f - 0.9f * au / WH_RIM;
                    cov = fm_clampf(1.1f - fm_fabsf(v) / wd, 0.0f, 1.0f) * (1.0f - au / (WH_RIM * 0.97f));
                    if (cov > 0.0f)
                        px_blend(CX + x, CY + y, mix(RGB(120, 190, 255), K_FROST, 8), (uint32_t)(cov * 14.0f + 0.5f));
                }
                cov = fm_clampf(2.8f - d, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, K_FROST, (uint32_t)(cov * 16.0f + 0.5f));
            } else if (body == BODY_RING) {                                    /* a hollow shell: red outside, green and blue within, a white dwarf in the middle */
                const float rr = WH_RIM * 0.52f, ru = fx * cs * 0.35f + fx * 0.65f, rv = fy;   /* a little out of round */
                float dd = fm_sqrtf(ru * ru + rv * rv * 1.2f), t = (dd - rr) / 4.0f;
                cov = fm_clampf(1.0f - fm_fabsf(t), 0.0f, 1.0f);
                if (cov > 0.0f) {
                    float knots = 0.75f + 0.25f * fm_sinf(fx * 0.45f + fy * 0.3f + a * 2.0f);   /* the shell's knots */
                    px_blend(CX + x, CY + y, mix(RGB(90, 220, 200), RGB(224, 92, 72), (int)(fm_clampf(t * 0.5f + 0.5f, 0.0f, 1.0f) * 16.0f + 0.5f)),
                             (uint32_t)(cov * cov * knots * (9.0f + (float)tl * 0.45f) + 0.5f));
                }
                if (dd < rr) {                                                 /* the haze inside */
                    g = 1.0f - dd / rr;
                    px_blend(CX + x, CY + y, RGB(60, 120, 190), (uint32_t)(g * 4.0f + 0.5f));
                }
                cov = fm_clampf(2.0f - d, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, K_FROST, (uint32_t)(cov * 16.0f + 0.5f));
            } else if (body == BODY_WORM) {                                    /* a wormhole: the plane twisted more the nearer the middle, a bright mouth */
                const float tw = 2.2f * (1.0f - d / WH_RIM) * 1.6f - a * 2.0f, ct = fm_cosf(tw), st = fm_sinf(tw);
                float u = fx * ct + fy * st, arm = 0.5f + 0.5f * fm_sinf(u * 0.62f), f = 1.0f - d / WH_RIM;
                cov = fm_clampf(f * 1.3f, 0.0f, 1.0f) * arm * fm_clampf(d / 6.0f, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, mix(RGB(90, 230, 220), RGB(160, 100, 255), (int)(fm_clampf(d / WH_RIM, 0.0f, 1.0f) * 16.0f + 0.5f)),
                             (uint32_t)(cov * (11.0f + (float)tl * 0.3f) + 0.5f));
                cov = fm_clampf(1.0f - d / 7.0f, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, K_FROST, (uint32_t)(cov * cov * 16.0f + 0.5f));
            } else if (body == BODY_BINARY) {                                  /* two suns, an orange and a smaller blue, circling a point between them */
                const float c1x = fm_cosf(a * 2.0f) * WH_RIM * 0.26f, c1y = fm_sinf(a * 2.0f) * WH_RIM * 0.22f;
                float d1 = fm_sqrtf((fx - c1x) * (fx - c1x) + (fy - c1y) * (fy - c1y)), d2 = fm_sqrtf((fx + c1x * 1.5f) * (fx + c1x * 1.5f) + (fy + c1y * 1.5f) * (fy + c1y * 1.5f));
                cov = ring_cov(fx, fy, WH_RIM * 0.44f, WH_RIM * 0.36f);        /* the orbit */
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, K_DIM, (uint32_t)(cov * 5.0f + 0.5f));
                if (d1 < 14.0f) {
                    g = 1.0f - d1 / 14.0f;
                    px_blend(CX + x, CY + y, RGB(255, 160, 70), (uint32_t)(g * g * 8.0f + 0.5f));
                }
                if (d2 < 10.0f) {
                    g = 1.0f - d2 / 10.0f;
                    px_blend(CX + x, CY + y, RGB(110, 170, 255), (uint32_t)(g * g * 8.0f + 0.5f));
                }
                cov = fm_clampf(5.2f - d1, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, mix(RGB(255, 170, 80), K_FROST, (int)(fm_clampf(1.0f - d1 / 5.2f, 0.0f, 1.0f) * 12.0f + 0.5f)), (uint32_t)(cov * 16.0f + 0.5f));
                cov = fm_clampf(3.6f - d2, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, mix(RGB(120, 180, 255), K_FROST, (int)(fm_clampf(1.0f - d2 / 3.6f, 0.0f, 1.0f) * 12.0f + 0.5f)), (uint32_t)(cov * 16.0f + 0.5f));
            } else if (body == BODY_QUASAR) {                                  /* a quasar: a blazing core, a thin disc round it, and a jet out of each pole */
                const float wob = 0.06f * sn, cj = fm_cosf(wob), sj = fm_sinf(wob);
                float jy = fy * cj - fx * sj, jx = fx * cj + fy * sj, aj = fm_fabsf(jy);
                if (aj > 3.0f && aj < WH_RIM * 0.97f) {
                    float wd = 1.0f + 0.05f * aj;
                    cov = fm_clampf(1.1f - fm_fabsf(jx) / wd, 0.0f, 1.0f) * (1.0f - aj / (WH_RIM * 0.97f));
                    if (cov > 0.0f)
                        px_blend(CX + x, CY + y, RGB(150, 200, 255), (uint32_t)(cov * 14.0f + 0.5f));
                }
                cov = ring_cov(fx, fy, WH_RIM * 0.55f, WH_RIM * 0.12f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, RGB(255, 190, 120), (uint32_t)(cov * 11.0f + 0.5f));
                if (d < WH_RIM * 0.4f) {
                    g = 1.0f - d / (WH_RIM * 0.4f);
                    px_blend(CX + x, CY + y, RGB(255, 160, 80), (uint32_t)(g * g * 9.0f + 0.5f));
                }
                cov = fm_clampf(3.4f - d, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, K_FROST, (uint32_t)(cov * 16.0f + 0.5f));
            } else if (body == BODY_PULSAR) {                                  /* a small violet core, one wide lighthouse beam, and rings going out */
                const float cb = fm_cosf(a * 3.0f), sb = fm_sinf(a * 3.0f), fr = bfr;      /* a ring out each beat */
                float u = fx * cb + fy * sb, v = fy * cb - fx * sb, rg = fr * WH_RIM * 0.95f;
                if (u > 2.0f) {
                    float wd = 1.2f + 0.18f * u;
                    cov = fm_clampf(1.1f - fm_fabsf(v) / wd, 0.0f, 1.0f) * (1.0f - u / (WH_RIM * 1.05f));
                    if (cov > 0.0f)
                        px_blend(CX + x, CY + y, RGB(200, 150, 255), (uint32_t)(cov * 14.0f + 0.5f));
                }
                cov = fm_clampf(1.2f - fm_fabsf(d - rg), 0.0f, 1.0f) * (1.0f - fr);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, RGB(150, 110, 240), (uint32_t)(cov * 11.0f + 0.5f));
                if (d < WH_RIM * 0.3f) {
                    g = 1.0f - d / (WH_RIM * 0.3f);
                    px_blend(CX + x, CY + y, RGB(190, 130, 255), (uint32_t)(g * g * 12.0f + 0.5f));
                }
                cov = fm_clampf(2.4f - d, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, K_FROST, (uint32_t)(cov * 16.0f + 0.5f));
            } else if (body == BODY_NOVA) {                                    /* a supernova remnant: a knotted shell that goes out and fades, a hot white core */
                const float fr = b8, rr = WH_RIM * (0.18f + 0.72f * fr);
                float t = (d - rr) / 3.5f, knots = 0.7f + 0.3f * fm_sinf(fx * 0.6f + fy * 0.4f + a * 3.0f) * fm_sinf(fy * 0.55f - fx * 0.2f);
                cov = fm_clampf(1.0f - fm_fabsf(t), 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, mix(RGB(255, 120, 50), RGB(110, 170, 255), (int)(fm_clampf(t * 0.5f + 0.5f, 0.0f, 1.0f) * 16.0f + 0.5f)),
                             (uint32_t)(cov * knots * (1.0f - fr * 0.8f) * (11.0f + (float)tl * 0.3f) + 0.5f));
                if (d < rr) {
                    g = 1.0f - d / rr;
                    px_blend(CX + x, CY + y, RGB(255, 180, 120), (uint32_t)(g * g * 3.0f * (1.0f - fr) + 0.5f));
                }
                cov = fm_clampf(3.0f - d, 0.0f, 1.0f);
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, K_FROST, (uint32_t)(cov * 16.0f + 0.5f));
            } else if (body == BODY_COMET) {                                   /* a comet close up: a lumpy, cratered nucleus in its coma, a dust tail and a thin blue ion tail, away from the middle */
                const float hx = fm_cosf(a) * WH_RIM * 0.38f, hy = fm_sinf(a) * WH_RIM * 0.38f, dl = fm_sqrtf(hx * hx + hy * hy);
                const float ux = hx / dl, uy = hy / dl, L = WH_RIM * 1.0f;
                const float px = fx - hx, py = fy - hy, al = px * ux + py * uy, ps = py * ux - px * uy, hd = fm_sqrtf(px * px + py * py);
                if (al > 0.0f && al < L) {
                    cov = fm_clampf(1.1f - fm_fabsf(ps - 0.05f * al) / (2.4f + 0.2f * al), 0.0f, 1.0f) * (1.0f - al / L);   /* the dust: broad, faint, bending */
                    if (cov > 0.0f)
                        px_blend(CX + x, CY + y, RGB(215, 205, 185), (uint32_t)(cov * 6.0f + 0.5f));
                    cov = fm_clampf(1.1f - fm_fabsf(ps) / (1.0f + 0.05f * al), 0.0f, 1.0f) * (1.0f - al / (L * 1.1f));   /* the ions: thin, straight, blue */
                    if (cov > 0.0f)
                        px_blend(CX + x, CY + y, RGB(150, 210, 255), (uint32_t)(cov * 14.0f + 0.5f));
                }
                if (hd < 16.0f) {
                    g = 1.0f - hd / 16.0f;
                    px_blend(CX + x, CY + y, RGB(170, 220, 255), (uint32_t)(g * g * 8.0f + 0.5f));
                }
                if (hd < 11.0f) {                                              /* the nucleus: an uneven rock, lit from the middle's side, three pits */
                    const float iv = hd > 0.01f ? 1.0f / hd : 0.0f, c = px * iv, s = py * iv, c2 = c * c - s * s, s2 = 2.0f * c * s;
                    const float rr = 7.0f * (1.0f + 0.20f * c2 + 0.14f * s * (3.0f - 4.0f * s * s) + 0.09f * s2 - 0.06f * c * (4.0f * c * c - 3.0f));
                    cov = fm_clampf(rr + 0.5f - hd, 0.0f, 1.0f);
                    if (cov > 0.0f) {
                        const float lit = fm_clampf(0.6f + (-ux * px - uy * py) / rr * 0.4f, 0.2f, 1.0f);
                        float pit = 0.0f, k;
                        k = fm_sqrtf((px + 2.0f) * (px + 2.0f) + (py + 1.0f) * (py + 1.0f));
                        pit = fm_maxf(pit, fm_clampf(1.7f - k, 0.0f, 1.0f));
                        k = fm_sqrtf((px - 2.0f) * (px - 2.0f) + (py - 2.0f) * (py - 2.0f));
                        pit = fm_maxf(pit, fm_clampf(1.4f - k, 0.0f, 1.0f));
                        k = fm_sqrtf((px - 1.0f) * (px - 1.0f) + (py + 3.0f) * (py + 3.0f));
                        pit = fm_maxf(pit, fm_clampf(1.2f - k, 0.0f, 1.0f));
                        px_blend(CX + x, CY + y, mix(RGB(168, 156, 140), K_BG, (int)((1.0f - lit) * 11.0f + pit * 5.0f + 0.5f)), (uint32_t)(cov * 16.0f + 0.5f));
                    }
                }
            } else if (body == BODY_PLANET) {                                  /* a rocky world: blue seas, green land, brown patches scattered about, its surface turning with the beat, a thin blue air */
                const float pr = WH_RIM * 0.48f, sp = a * 2.0f;
                if (d < pr + 1.0f) {
                    const float lit = fm_clampf(0.55f + (-fx * 0.6f - fy * 0.5f) / pr * 0.45f, 0.1f, 1.0f), xs = fx * (1.0f + 0.35f * d2 / (pr * pr));
                    const float t = fm_sinf(xs * 0.31f + sp + 0.8f * fm_sinf(fy * 0.37f)) + fm_sinf(fy * 0.29f + 1.3f + 0.9f * fm_sinf(xs * 0.23f + sp)) + 0.5f * fm_sinf((xs + fy) * 0.55f + sp);
                    uint16_t col;
                    cov = fm_clampf(pr + 0.5f - d, 0.0f, 1.0f);
                    if (t > -0.1f) {
                        col = fm_sinf(xs * 0.42f + fy * 0.3f + sp) * fm_sinf(fy * 0.38f - xs * 0.22f + 1.0f) > 0.12f ? RGB(140, 104, 64) : RGB(64, 148, 70);
                    } else {
                        col = t > -0.35f ? RGB(60, 150, 190) : RGB(30, 92, 176);
                    }
                    col = mix(col, K_BG, (int)((1.0f - lit) * 12.0f + 0.5f));
                    if (d > pr - 2.0f)                                         /* the air at the edge */
                        col = mix(col, RGB(110, 170, 255), (int)((d - (pr - 2.0f)) * 3.0f * lit + 0.5f));
                    px_blend(CX + x, CY + y, col, (uint32_t)(cov * 16.0f + 0.5f));
                }
            } else {                                                           /* a black hole: a tilted disc round a black horizon, a thin bright ring at its edge */
                const float tilt = -0.28f + 0.06f * sn, ct = fm_cosf(tilt), st = fm_sinf(tilt), hr = WH_RIM * 0.22f, ra = WH_RIM * 0.92f, rb = ra * 0.26f;
                float ru = fx * ct + fy * st, rv = fy * ct - fx * st, e = fm_sqrtf((ru / ra) * (ru / ra) + (rv / rb) * (rv / rb)), disc = 0.0f;
                if (e < 1.0f && e > 0.20f)                                     /* the disc: white-yellow inside, red-brown outside, bright on the side coming at us */
                    disc = fm_clampf((1.0f - e) * 2.2f, 0.0f, 1.0f) * fm_clampf((e - 0.20f) * 8.0f, 0.0f, 1.0f) * (0.6f + 0.4f * ru / ra);
                if (d < hr + 1.0f && !(disc > 0.0f && rv > 0.0f)) {            /* the horizon covers the far half of the disc and anything behind */
                    px_blend(CX + x, CY + y, K_BG, (uint32_t)(fm_clampf(hr + 0.5f - d, 0.0f, 1.0f) * 16.0f + 0.5f));
                } else if (disc > 0.0f) {
                    px_blend(CX + x, CY + y, mix(RGB(150, 52, 20), RGB(255, 236, 190), (int)(fm_clampf(1.15f - e, 0.0f, 1.0f) * 16.0f + 0.5f)),
                             (uint32_t)(disc * (13.0f + (float)tl * 0.4f) + 0.5f));
                }
                if (d > hr && d < hr * 2.6f) {                                 /* the light bent round it: a faint warm glow */
                    g = 1.0f - (d - hr) / (hr * 1.6f);
                    px_blend(CX + x, CY + y, RGB(255, 140, 60), (uint32_t)(g * g * 4.0f + 0.5f));
                }
                cov = fm_clampf(1.15f - fm_fabsf(d - hr * 1.28f), 0.0f, 1.0f);   /* the photon ring */
                if (cov > 0.0f)
                    px_blend(CX + x, CY + y, RGB(255, 226, 168), (uint32_t)(cov * 0.6f * 16.0f + 0.5f));
            }
            px_blend(CX + x, CY + y, K_LINE, (uint32_t)(0.9f * fm_clampf(1.2f - fm_fabsf(d - WH_RIM), 0.0f, 1.0f) * 16.0f + 0.5f));   /* the orbit, under the notes */
        }
}

/* a small body on the ring: a rock, a banded planet or a moon (kind 0, 1, 2; 3 for the bells' little moons), lit from the upper left, its far side dark, a pit
 * or a band or two where the hash puts them: every one a little different (seed) */
static void draw_orb(int32_t cx, int32_t cy, int32_t r, uint16_t col, uint32_t seed, int kind)
{
    int32_t x, y;
    const float rf = (float)r + 0.4f;
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            const float d = fm_sqrtf((float)(x * x + y * y)), cov = fm_clampf(rf + 0.5f - d, 0.0f, 1.0f);
            uint32_t h;
            int sh;
            if (cov <= 0.0f)
                continue;
            h = hash(hash(seed * 2654435761u, (uint32_t)(x + 9)), (uint32_t)(y + 9));
            sh = (int)((1.0f - fm_clampf(0.55f + 0.45f * (-(float)x * 0.7f - (float)y * 0.6f) / rf, 0.0f, 1.0f)) * 9.0f + 0.5f);
            if (kind == 1)
                sh += ((y + (int32_t)seed) & 2) ? 3 : 0;                       /* a banded planet */
            else if (d < rf - 0.5f && ((h >> 9) & 7u) == 0u)
                sh += kind == 3 ? 3 : 5;                                       /* a pit */
            if (kind != 3 && d < rf - 0.5f && ((h >> 14) & 15u) == 0u)
                sh -= 3;                                                       /* a bright speck */
            px_blend(cx + x, cy + y, mix(col, K_BG, sh < 0 ? 0 : sh > 14 ? 14 : sh), (uint32_t)(cov * 16.0f + 0.5f));
        }
}

/* the sequencer's pattern, in the wheel's place: a column a step, a block at its pitch (brighter, the louder), a dot at the foot for a
 * rest; the step being played on a tint, the step being edited in the accent with a bar under it */
static void draw_roll(void)
{
    const int32_t x0 = 56, w = 128, y0 = 26, h = 104;
    int len = proj.seq_len, i, top = 3 * seq_ns() - 1;
    for (i = 0; i < len; i++) {
        int32_t x = x0 + (int32_t)i * w / len, cw = x0 + (int32_t)(i + 1) * w / len - x - (w / len >= 3 ? 1 : 0);
        int on = en_playing && i == (int)en_seq_pos, sel = i == (int)ui.ed_s;
        cw = cw < 1 ? 1 : cw;
        if (on)
            cv_rect(x, y0 - 2, cw, h + 12, K_PANEL);
        if (proj.seq_note[i]) {
            int v = proj.seq_note[i] - 1;
            cv_rect(x, y0 + h - 3 - (int32_t)v * (h - 3) / top, cw, cw > 2 ? 4 : 2,
                    sel ? K_ACC : on ? K_FROST : mix(K_BELL_T, K_BELL, 5 + proj.seq_vel[i] * 10 / 99));
        } else {
            cv_rect(x, y0 + h + 3, cw, 1, K_LINE);
        }
        if (sel)
            cv_rect(x, y0 + h + 6, cw, 2, K_ACC);
    }
}

static void draw_ring(void)
{
    uint32_t abs_pool = field_abs(), chord = 0;
    int i, l;
    for (i = 0; i < EN_NPAD; i++)
        chord |= 1u << (en_chord[i] % 12u);
    if (ui.view == V_NOTES || ui.view == V_SEQ) {
        char nm[16];
        draw_roll();
        chord_now(nm);
        text_c(CX, 3, &FONT_S, nm, en_frozen ? K_FROST : K_TEXT);
        return;
    }
    draw_wheel((float)(en_bars & 127u) * (1.0f / 128.0f), 5 + 11 * tide_px() / 80);   /* its glow sinks with the tide */
    for (l = 0; l < EN_NLOOP; l++) {
        int len = EN_LOOP_LEN[l], s, pos = en_loop_pos[l], g = q16(en_loop_glow[l]);
        for (s = 0; s < len; s++) {
            int32_t x, y;
            polar(CX, CY, (float)LOOP_R[l], s, len, &x, &y);
            if (en_loop_note[l][s] >= 0)
                draw_orb(x, y, (s == pos && en_playing) ? 3 : 2, (s == pos && en_playing) ? K_FROST : mix(K_BELL_T, K_BELL, 12), (uint32_t)(l * 32 + s), 3);
            else
                cv_rect(x, y, 2, 2, K_LINE);
        }
        if (en_playing) {                        /* the playhead */
            int32_t x, y;
            polar(CX, CY, (float)LOOP_R[l], pos, len, &x, &y);
            cv_disc(x, y, 1 + g / 6, mix(K_DIM, K_BELL, g));
        }
    }
    for (i = 0; i < 12; i++) {                  /* the scale: C at the top */
        int32_t x, y;
        int in = (int)(abs_pool >> i & 1u);
        polar(CX, CY, WH_RIM, i, 12, &x, &y);
        if (i == (int)(en_field_pool ? en_field_root % 12u : (uint32_t)proj.par[P_ROOT]))
            cv_disc(x, y, 5, K_TEXT);           /* the field's root: ringed in ink */
        if (in && !(chord >> i & 1u))
            cv_disc(x, y, 2, mix(K_LINE, K_DIM, 8));   /* a note of the scale: a faint star */
        else if (!(chord >> i & 1u))
            cv_disc(x, y, 1, K_LINE);
    }
    {   /* the chord: a planet a pad voice, each its own colour, brighter as the pad swells */
        static const uint16_t PL[3] = {K_PL0, K_PL1, K_PL2};
        for (i = 0; i < EN_NPAD; i++) {
            int32_t x, y;
            const uint16_t pc = PL[i % 3];
            polar(CX, CY, WH_RIM, (int)(en_chord[i] % 12u), 12, &x, &y);
            draw_orb(x, y, 5, mix(K_PANEL, pc, 6 + q16(en_pad_level) * 10 / 16), (uint32_t)(i + 1), i % 3);   /* a rock, a banded planet, a moon */
        }
    }
    {   /* the chord's name, over the wheel (AMB-1 and TIDE had it in the middle, where the hub is now) */
        char nm[16];
        chord_now(nm);
        text_c(CX, 3, &FONT_S, nm, en_frozen ? K_FROST : K_TEXT);
    }
}

static void draw_meters(void)                    /* left: the four layers */
{
    static const uint16_t C[4] = {K_PAD, K_BELL, K_BASS, K_PULSE}, T[4] = {K_PAD_T, K_BELL_T, K_BASS_T, K_PULSE_T};
    float lv[4], bm = 0.0f;
    int i;
    for (i = 0; i < EN_NLOOP; i++)
        bm = fm_maxf(bm, en_loop_glow[i]);
    lv[0] = en_pad_level * (float)proj.par[P_PAD] * 0.01f;
    lv[1] = bm * (float)proj.par[P_BELLS] * 0.01f;
    lv[2] = en_bass_level * (float)proj.par[P_BASS] * 0.01f;
    lv[3] = en_ground_level * (float)proj.par[P_PULSE] * 0.01f;   /* Ground, in the pulse's place */
    for (i = 0; i < 4; i++) {
        int32_t x = 10 + i * 11, h = (int32_t)(fm_clampf(lv[i], 0.0f, 1.0f) * 80.0f + 0.5f);
        cv_round(x, 46, 7, 86, 3, T[i]);
        if (h > 0)
            cv_round(x, 46 + 86 - h - 2, 7, h + 2, 3, C[i]);
    }
}

/* right: the weather, quietly. Three slim columns, as tall as the layers' on the left: the tide (full: in; it sinks
 * as the garden ebbs, to the bottom at 16 dB out), then where the weather's brightness and its density are (a mark
 * that moves over minutes, the middle being the knob's own place) */
static int32_t tide_px(void) { return (int32_t)(fm_clampf(1.0f + en_cond[CD_EBB] * (1.0f / 16.0f), 0.0f, 1.0f) * 80.0f + 0.5f); }
static int32_t bright_px(void) { return (int32_t)(fm_clampf(0.5f + en_cond[CD_BRIGHT] * (1.0f / 1.2f), 0.0f, 1.0f) * 79.0f + 0.5f); }
static int32_t dens_px(void) { return (int32_t)(fm_clampf(0.5f + 0.5f * en_arc, 0.0f, 1.0f) * 79.0f + 0.5f); }
static void draw_weather(void)
{
    int32_t h = tide_px();
    cv_round(201, 46, 7, 86, 3, K_FROST_T);
    if (h > 0)
        cv_round(201, 46 + 86 - h - 2, 7, h + 2, 3, K_FROST);
    cv_round(212, 46, 7, 86, 3, K_LINE);
    cv_round(212, 46 + 79 - bright_px(), 7, 7, 3, K_BASS);
    cv_round(223, 46, 7, 86, 3, K_LINE);
    cv_round(223, 46 + 79 - dens_px(), 7, 7, 3, K_PULSE);
}

/* a button's card (help_tick): its name, then what it does, in the garden's place. A line starting with a
 * space goes on from the one before (a screen reader joins them: sp_line) */
#define HELP_LINES 4
static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY", "REC", "OCT-", "OCT+"};
static int help_lines(int b, const char *l[HELP_LINES])
{
    int n = 0;
#define L(t) (l[n++] = (t))
    switch (b) {
    case B_HOME: L("TIDE"); L("MOOD, DENSITY, DRIFT, SPACE"); L("DRIFT FULLY DOWN: HOLD"); L("+ SELECT: TEMPO"); break;
    case B_ENV:
    case B_ARP:
    case B_LFO: {                                /* held: the sound picked (snd), or what a hold does */
        static char cnt[3][12];            /* "1 OF 6", "10 OF 11" */
        const int ly = snd_layer(b), p = ui.snd[ly];
        if (!p) {
            L("PICK A SOUND");
            L("HOLD: THE NEXT ONE");
        } else {
            {
                char *c = cnt[ly];
                if (p >= 10)
                    *c++ = '1';
                *c++ = (char)('0' + p % 10);
                memcpy(c, " OF ", 4);
                c += 4;
                if (SND_N[ly] >= 10)
                    *c++ = '1';
                *c++ = (char)('0' + SND_N[ly] % 10);
                *c = 0;
            }
            L(SND_NAME[ly][p - 1]);
            L(cnt[ly]);
            L(SND_DESC[ly][p - 1]);
            L("HOLD AGAIN: THE NEXT");
        }
        break;
    }
    case B_SEQ: L("THE GROUND"); L("LEVEL, MOTION, TEMPO"); break;
    case B_FX: L("THE SPACE"); L("ECHO, ECHO TIME, REVERB,"); L("SIZE"); break;
    case B_GLO: L("SETUP"); L("ROOT, TUNE, MIDI OUT, LIGHTS"); break;
    case B_EDIT: L("THE NEXT CHORD,"); L("ON THE NEXT BAR"); break;
    case B_REC: L("FREEZE: THE CHORD HOLDS"); L(" AND THE REVERB RINGS ON"); L("AGAIN: THAW"); break;
    case B_OCTDN: L("THE BELLS AN OCTAVE DOWN"); L("WITH OCT+, 5 S: UPDATE MODE"); break;
    case B_OCTUP: L("THE BELLS AN OCTAVE UP"); L("WITH OCT-, 5 S: UPDATE MODE"); break;
    case B_SAVE: L("SAVES ALL FOUR PIECES"); L("KEEP HOLDING: THE PIECE"); L(" BACK TO ITS RECIPE"); break;
    default: break;
    }
#undef L
    return n;
}

static const char *card_title(int b)
{
    return b == B_ENV ? "PAD SOUND" : b == B_ARP ? "BELL SOUND" : b == B_LFO ? "BASS SOUND" : BTN_LABEL[b];
}

static void draw_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    cv_round(16, 14, 208, 116, 6, K_PANEL);
    cv_round(16, 14, 208, 26, 6, K_TEXT);
    cv_rect(16, 34, 208, 6, K_TEXT);
    text_c(120, 18, &FONT_B, card_title(ui.help - 1), K_BG);
    for (k = 0; k < n; k++)
        text_c(120, 56 + k * 20, &FONT_S, l[k] + (l[k][0] == ' '), K_TEXT);
}

static void draw_main(void)
{
    uint32_t h = hash(2166136261u, field_abs() | (uint32_t)en_field_root << 12 | (uint32_t)en_frozen << 16 | proj.piece << 24 |
                                        (uint32_t)en_playing << 17 | (uint32_t)proj.par[P_MODE] << 20), i;
    if (ui.frame % 3u)                           /* the garden moves slowly: 20 frames a second is plenty */
        return;
    if (ui.help) {
        h = hash(hash(hash(hash(0x48454C50u, ui.help), ui.snd[0]), ui.snd[1]), ui.snd[2]);
        if (h != ui.sig[1]) {
            ui.sig[1] = h;
            cv_begin(240, MAIN_H, K_BG);
            draw_help();
            cv_blit(0, MAIN_Y);
        }
        return;
    }
    for (i = 0; i < EN_NPAD; i++)
        h = hash(h, en_chord[i]);
    for (i = 0; i < EN_NLOOP; i++) {
        uint32_t s;
        h = hash(h, en_loop_pos[i] | (uint32_t)q16(en_loop_glow[i]) << 8);
        for (s = 0; s < EN_LOOP_LEN[i]; s++)
            h = hash(h, (uint32_t)(en_loop_note[i][s] >= 0));
    }
    h = hash(h, (uint32_t)tide_px() | (uint32_t)bright_px() << 8 | (uint32_t)dens_px() << 16 | (uint32_t)en_cond[CD_ANCHOR] << 24 |
                    (uint32_t)(proj.par[P_DRIFT] <= 0) << 31);
    h = hash(h, (uint32_t)(unsigned char)en_tone_word()[0]);
    if (ui.view == V_NOTES || ui.view == V_SEQ) {
        h = hash(h, (uint32_t)proj.seq_len | (uint32_t)ui.ed_s << 8 | (uint32_t)en_seq_pos << 16 | (uint32_t)en_playing << 24);
        for (i = 0; i < EN_SEQ_MAX; i++)
            h = hash(h, (uint32_t)proj.seq_note[i] | (uint32_t)proj.seq_vel[i] << 8);
    }
    h = hash(h, ((uint32_t)(en_bars & 127u) << 24) ^ ((uint32_t)(en_drift * 40.0f) | (uint32_t)q16(en_pad_level) << 8 | (uint32_t)q16(en_bass_level) << 13 |
                    (uint32_t)q16(en_ground_level) << 18));
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)proj.par[i]);
    if (h == ui.sig[1])
        return;
    ui.sig[1] = h;
    cv_begin(240, MAIN_H, K_BG);
    cv_text(10, 4, &FONT_XS, en_tone_word(), K_DIM);     /* top left: the timbre nearest to where the tone is now (the Choir: its name) */
    if (en_frozen) {                             /* the way to the next chord, top right (held: frozen) */
        cv_text(232 - text_w(&FONT_XS, "held"), 4, &FONT_XS, "held", K_FROST);
    } else if (proj.par[P_DRIFT] <= 0) {         /* Drift fully down: everything holds where it is */
        cv_text(232 - text_w(&FONT_XS, "hold"), 4, &FONT_XS, "hold", K_ACC);
    } else {
        int32_t w = 30, f = (int32_t)(en_drift * (float)w + 0.5f);
        cv_round(232 - w, 8, w, 6, 3, K_LINE);
        if (f > 0)
            cv_round(232 - w, 8, f < 6 ? 6 : f, 6, 3, K_PAD);
    }
    draw_ring();
    draw_meters();
    draw_weather();
    cv_blit(0, MAIN_Y);
}

/* the knob strip (X0X's): a rule with the page's name and five page dots at its right end; under
 * it a cell a knob: its name, a ring (or pips, for a switch of a few positions), the value. The
 * knob being turned is drawn on a tint. Only redrawn when what it shows changes (the rings cost a
 * square root and an arctangent per pixel). */
static void draw_knobs(void)
{
    uint32_t h = hash(2166136261u, ui.view | (uint32_t)ui.touched << 8), i;
    int now_touch = plat_ms() < ui.touch_until;
    for (i = 0; i < 4; i++)
        h = hash(h, (uint32_t)knob_get(VIEW_KNOB[ui.view][i]));
    h = hash(h, (uint32_t)now_touch);
    if (h == ui.sig[2])
        return;
    ui.sig[2] = h;
    cv_begin(240, KNB_H, K_BG);
    {   /* the rule; at its right end, where you are: the page, then the dots */
        char t[12];
        int k;
        int32_t xd = 237 - NVIEWS * 6, xt;
        caps(t, VIEW_NAME[ui.view], sizeof t);
        xt = xd - 5 - text_w(&FONT_XS, t);
        cv_rect(4, 5, xt - 9, 1, K_LINE);
        cv_text(xt, -1, &FONT_XS, t, K_ACC);
        for (k = 0; k < NVIEWS; k++)
            cv_round(xd + k * 6, 3, 4, 4, 2, k == ui.view ? K_ACC : K_LINE);
    }
    for (i = 0; i < 4; i++) {
        int k = VIEW_KNOB[ui.view][i], lo, hi, v, hot = now_touch && ui.touched == (int)i;
        int32_t x = (int32_t)i * 60, cx = x + 30;
        char t[16];
        uint16_t bg = hot ? K_PANEL : K_BG, fill = hot ? K_ACC : K_PAD;
        if (k == K_NONE)
            continue;
        if (i)
            cv_rect(x, 16, 1, 46, K_LINE);
        if (hot)
            cv_round(x + 3, 11, 54, 57, 6, K_PANEL);
        knob_range(k, &lo, &hi);
        v = knob_get(k);
        caps(t, KNOB_LABEL[ui.view][i], sizeof t);
        text_c(cx, 12, &FONT_XS, t, hot ? K_TEXT : K_DIM);
        if (k != K_CPU && hi - lo < 6) {         /* a switch: its positions as pips */
            int n = hi - lo + 1, j, pw = n > 4 ? 6 : 9, gap = 3, w0 = n * (pw + gap) - gap;
            for (j = 0; j < n; j++)
                cv_round(cx - w0 / 2 + j * (pw + gap), 33, pw, 8, 2, j == v - lo ? fill : K_LINE);
        } else if (k != K_CPU) {
            arc(cx, 37, 13, hi > lo ? (float)(v - lo) / (float)(hi - lo) : 0.0f, K_LINE, fill, bg, lo < 0 && k != K_SNOTE);
        }
        knob_text(k, t);
        text_c(cx, 50, &FONT_B, t, hot ? K_ACC : K_TEXT);
    }
    cv_blit(0, KNB_Y);
}

static void leds(void)
{
    uint32_t b = 0, k = 0, i, ap = field_abs();   /* the keys' lights follow the field */
    b |= 1u << VIEW_BTN[ui.view];
    if (en_playing)
        b |= 1u << B_PLAY;
    if (en_frozen)
        b |= 1u << B_REC;
    if (proj.leds)
        for (i = 0; i < NKEYS; i++)
            if (ap >> ((5u + i) % 12u) & 1u)
                k |= 1u << i;
    plat_glow(proj.leds == 1);
    plat_leds(b, k);
}

/* AUTOSAVE: a few seconds after a change, while resting and quiet, nothing touched (a flash erase
 * silences the audio for a moment: never while the garden grows; SAVE saves then) */
#define AUTOSAVE_QUIET 4000u
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (!ui.dirty || en_playing || ui.btn || ui.keys || now - ui.act_t < AUTOSAVE_QUIET || en_pad_level > 0.01f)
        return;
    if (project_save() == 0) {
        ui.dirty = 0;
        ui.saved_t = now;
    }
}

/* ------------------------------------------------------ screen reader --- */
/* The screen as text for a screen reader on the computer (announce.c; fm1-reader): a page once it settles,
 * with its knobs; a knob's value as it turns; a help card as it comes up; the chord as it moves (queued: the
 * garden moves it by itself, every 20 s at the quickest); growing and resting from MIDI, and a MIDI clock
 * arriving or going; what a button did (say). WHERE (the reader asks, or it has just started listening) is
 * the whole screen in two: the page, its knobs and the header, then the garden (the chord, the scale).
 * Nothing is built while no reader listens. */
static struct {
    uint8_t view, help, ext, started;
    int16_t val[4];
    uint32_t chord;                            /* the chord's name, hashed */
} sp;
static char sp_buf[ANN_MAX + 1];
static uint32_t sp_n;
/* the chord names (en_chord_name's, after the root) in words: "m" and "M7" differ only in capitals, which
 * the words file ignores */
static const char *const CHORD_Q[][2] = {
    {"", "major"}, {"m", "minor"}, {"7", "7"}, {"M7", "major 7"}, {"m7", "minor 7"}, {"6", "6"},
    {"m6", "minor 6"}, {"add9", "add 9"}, {"madd9", "minor add 9"}, {"aug", "augmented"}, {"dim", "diminished"},
    {"dim7", "diminished 7"}, {"m7b5", "half diminished"}, {"mM7", "minor major 7"}, {"sus2", "suspended 2"},
    {"sus4", "suspended 4"}, {"7sus4", "7 suspended 4"}, {"5", "5"},
};
#define NCHORD_Q (sizeof CHORD_Q / sizeof CHORD_Q[0])

static void sp_cat(const char *s)
{
    while (*s && sp_n < ANN_MAX)
        sp_buf[sp_n++] = *s++;
    sp_buf[sp_n] = 0;
}
static void sp_int(uint32_t v)
{
    char t[12];
    itoa_u(v, t);
    sp_cat(t);
}
static int sp_same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* a value as it is said: Drift as a speed ("0.50x" is "0.50 times"; "Hold" as it is), the rest as shown */
static void sp_value(int k)
{
    char t[16];
    uint32_t i;
    knob_text(k, t);
    if (k == P_DRIFT) {                          /* TIDE: Drift is the weather's speed */
        for (i = 0; t[i] && t[i] != 'x'; i++)
            ;
        if (t[i] == 'x') {
            t[i] = 0;
            sp_cat(t);
            sp_cat(" times");
            return;
        }
    }
    sp_cat(t);
}
static void sp_knob(int view, int i)           /* "Swell 60": the name the page gives it, then its value */
{
    sp_cat(KNOB_LABEL[view][i]);
    sp_cat(" ");
    sp_value(VIEW_KNOB[view][i]);
}

static void sp_chord_q(int root, const char *q)   /* "E minor 7" */
{
    uint32_t i;
    sp_cat(EN_NOTE_NAME[root % 12]);
    sp_cat(" ");
    for (i = 0; i < NCHORD_Q; i++)
        if (sp_same(q, CHORD_Q[i][0])) {
            sp_cat(CHORD_Q[i][1]);
            return;
        }
    sp_cat(q);
}
static void sp_chord(void)                     /* the chord in the middle of the garden */
{
    char nm[16];
    const char *q = chord_now(nm), *r = EN_NOTE_NAME[en_chord_root % 12u];
    while (*r && *q == *r)
        q++, r++;
    sp_chord_q(en_chord_root % 12u, q);
}

/* the page: its name and its knobs; all: the header too (the piece, its key, the tempo, growing or resting) */
static void sp_page(int all)
{
    int i;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat(VIEW_NAME[ui.view]);
    sp_cat(" page");
    for (i = 0; i < 4; i++) {
        if (VIEW_KNOB[ui.view][i] == K_NONE)
            continue;
        sp_cat(i ? ", " : ": ");
        sp_knob(ui.view, i);
    }
    if (!all)
        return;
    sp_cat(". Piece ");
    sp_cat(piece_name(proj.piece));
    sp_cat(", ");
    sp_cat(EN_NOTE_NAME[proj.par[P_ROOT]]);
    sp_cat(" ");
    sp_cat(mode_name());
    if (en_ext) {
        sp_cat(", tempo EXT");
    } else if (ui.view != V_PULSE) {           /* (the Ground page's third knob says it) */
        sp_cat(", tempo ");
        sp_int((uint32_t)proj.par[P_TEMPO]);
    }
    sp_cat(sp_tp.playing ? ", growing" : ", resting");
    if (ui.dirty)
        sp_cat(", not saved yet");
    if (ui.view == V_SETUP) {
        sp_cat(". CPU ");
        sp_int(cpu_now());
        sp_cat("%, peak ");
        sp_int(cpu_pk);
        sp_cat("%");
        if (en_shed)
            sp_cat(", thinning");
    }
    if (batt_words(batt())) {
        sp_cat(". ");
        sp_cat(batt_words(batt()));
    }
}

/* the garden: the chord and how far to the next, the harmonic field as it is now (its scale from its root up; "F
 * and F sharp": one letter's two notes joined, so they are heard as two), the tide when it is out */
static void sp_garden(void)
{
    uint32_t ap = field_abs();
    int i, last = -1, root = en_field_pool ? (int)(en_field_root % 12u) : proj.par[P_ROOT];
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat("Chord ");
    sp_chord();
    if (en_frozen) {
        sp_cat(", frozen");
    } else if (proj.par[P_DRIFT] <= 0) {
        sp_cat(", holding");
    } else {
        sp_cat(", next chord ");
        sp_int((uint32_t)(fm_clampf(en_drift, 0.0f, 1.0f) * 100.0f + 0.5f));
        sp_cat("% of the way");
    }
    sp_cat(". Scale");
    for (i = 0; i < 12; i++) {
        int pc = (root + i) % 12;
        if (ap >> pc & 1u) {
            sp_cat(last < 0 ? " " : EN_NOTE_NAME[last][0] == EN_NOTE_NAME[pc][0] ? " and " : ", ");
            sp_cat(EN_NOTE_NAME[pc]);
            last = pc;
        }
    }
    if (en_cond[CD_EBB] < -3.0f)
        sp_cat(". The tide is out");
}

/* a help card: its button, then its lines ("ENV button. THE PAD. LEVEL, SWELL, BRIGHT, COLOUR") */
static void sp_line(const char *s)
{
    char p = sp_n ? sp_buf[sp_n - 1] : 0;
    if (*s == ' ')                             /* it goes on from the line before */
        s++;
    else if (p != ',' && p != ':')
        sp_cat(".");
    sp_cat(" ");
    sp_cat(s);
}
static void sp_help(void)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat(card_title(ui.help - 1));
    if (ui.help - 1 != B_ENV && ui.help - 1 != B_ARP && ui.help - 1 != B_LFO)
        sp_cat(" button");
    for (k = 0; k < n; k++)
        sp_line(l[k]);
}

static void sp_piece_text(void)                /* "PIECE Departures, C# Ionian, tempo 60" */
{
    sp_n = 0;
    sp_buf[0] = 0;
    sp_cat("PIECE ");
    sp_cat(piece_name(proj.piece));
    sp_cat(", ");
    sp_cat(EN_NOTE_NAME[proj.par[P_ROOT]]);
    sp_cat(" ");
    sp_cat(mode_name());
    sp_cat(", tempo ");
    sp_int((uint32_t)proj.par[P_TEMPO]);
}
static void sp_piece(void)
{
    if (!ann_on())
        return;
    sp_piece_text();
    ann_say(sp_buf, 0, ANN_NOW);
    sp_said = 1;
}

static uint32_t sp_chord_sig(void)
{
    char nm[16];
    const char *s = chord_now(nm);
    uint32_t h = 2166136261u;
    while (*s)
        h = hash(h, (uint8_t)*s++);
    return h;
}
static void sp_snap(void)
{
    int i;
    for (i = 0; i < 4; i++)
        sp.val[i] = (int16_t)knob_get(VIEW_KNOB[ui.view][i]);
    sp.view = ui.view;
    sp.help = ui.help;
    sp.ext = en_ext;
    sp.chord = sp_chord_sig();
}

static void speak(void)
{
    uint32_t now = plat_ms(), c;
    int where = ann_where(), i, changed = -1;
    if (!ann_on()) {
        sp.started = 0;
        sp_said = 0;
        return;
    }
    if (!sp.started || where) {                       /* everything on the screen, in two */
        sp.started = 1;
        sp_snap();
        if (ui.help) {
            sp_help();
            ann_say(sp_buf, 0, ANN_NOW);
            sp_page(1);
        } else {
            sp_page(1);
            ann_say(sp_buf, 0, ANN_NOW);
            sp_garden();
        }
        ann_say(sp_buf, 0, 0);
        sp_said = 0;
        return;
    }
    if (sp_said) {                                    /* a button said what it did (and what it changed) */
        sp_said = 0;
        sp_snap();
        return;
    }
    if (en_playing != sp_tp.playing && now - sp_tp.play_t > 150u) {   /* MIDI start / stop */
        sp_tp.playing = en_playing;
        ann_say(en_playing ? "GROWING" : "RESTING", 0, 0);
    }
    if (en_ext != sp.ext) {                           /* a MIDI clock arrived, or stopped */
        sp.ext = en_ext;
        sp_n = 0;
        sp_cat("Tempo ");
        if (en_ext)
            sp_cat("EXT");
        else
            sp_int((uint32_t)proj.par[P_TEMPO]);
        ann_say(sp_buf, 0, 0);
    }
    if (ui.help != sp.help) {                         /* a help card: at once */
        sp.help = ui.help;
        if (ui.help) {
            sp_help();
            ann_say(sp_buf, 0, ANN_NOW);
            return;
        }
    }
    if (ui.view != sp.view) {                         /* a new page: said when it settles */
        sp_snap();
        sp_page(0);
        ann_later(sp_buf, ANN_NOW, 200u, now);
        return;
    }
    for (i = 0; i < 4; i++) {                         /* a knob turning */
        int v = knob_get(VIEW_KNOB[ui.view][i]);
        if (v != sp.val[i]) {
            sp.val[i] = (int16_t)v;
            if (changed < 0)
                changed = i;
        }
    }
    if (changed >= 0) {
        sp_n = 0;
        sp_knob(ui.view, changed);
        ann_later(sp_buf, ANN_NOW, 120u, now);
    }
    c = sp_chord_sig();
    if (c != sp.chord) {                              /* the chord moved: queued, after what is being said */
        sp.chord = c;
        sp_n = 0;
        sp_cat("Chord ");
        sp_chord();
        ann_say(sp_buf, 0, 0);
    }
}

#ifdef PLAT_HOST
/* every page, knob value, help card, chord and message as a screen reader gets them (the "speakdump"
 * command): KIND <tab> the text sent (fm1-reader/tools/audit.mjs puts it in words with web/words/ and checks it) */
static void sp_print(const char *kind, const char *t) { printf("%s\t%s\n", kind, t); }
static void speak_dump(void)
{
    static const char *const MSG[][2] = {{"UPDATE MODE IN", "3.."}, {"UPDATE MODE", "CANCELLED"},
                                         {"NEXT CHORD", "ON THE BAR"}, {"NEXT CHORD", 0}, {"RESTING", 0},
                                         {"GROWING", 0}, {"FREEZE", "ON"}, {"FREEZE", "OFF"}, {"SAVED", 0}};
    static const char *const WARN[][2] = {{"THE ROOT STAYS", "(SETUP)"}, {"3 NOTES", "AT LEAST"},
                                          {"NOT SAVED", "FLASH ERROR"}};
    project_t keep = proj;
    uint8_t keep_view = ui.view, keep_help = ui.help, keep_dirty = ui.dirty, keep_play = sp_tp.playing;
    uint8_t keep_ext = en_ext, keep_frozen = en_frozen, keep_rest = en_pulse_rest;
    int v, i, x, lo, hi;
    char t[48];
    for (v = 0; v < NVIEWS; v++) {
        ui.view = (uint8_t)v;
        sp_page(0);
        sp_print("SCREEN", sp_buf);
        for (i = 0; i < 4; i++) {
            int k = VIEW_KNOB[v][i];
            if (k == K_NONE || k >= K_SSTEP)
                continue;
            knob_range(k, &lo, &hi);
            for (x = lo; x <= hi; x++) {
                if (k < P_NPARAMS)
                    proj.par[k] = (int16_t)x;
                else
                    proj.leds = (uint8_t)x;
                sp_n = 0;
                sp_knob(v, i);
                sp_print("KNOB", sp_buf);
            }
            proj = keep;
        }
    }
    for (x = 0; x < 8; x++) {                         /* WHERE: growing, resting, unsaved, a clock, frozen, custom */
        ui.view = (uint8_t)(x * 3 % NVIEWS);
        sp_tp.playing = (uint8_t)(x & 1);
        ui.dirty = (uint8_t)(x >> 1 & 1);
        en_ext = (uint8_t)(x == 3);
        en_frozen = (uint8_t)(x == 5);
        en_pulse_rest = (uint8_t)(x == 2);
        proj.pool = x == 6 ? 0xFFFu : x == 7 ? 0x91u : keep.pool;
        proj.par[P_ROOT] = (int16_t)(x * 5 % 12);
        sp_page(1);
        sp_print("WHERE", sp_buf);
        sp_garden();
        sp_print("WHERE", sp_buf);
    }
    proj = keep;
    ui.dirty = keep_dirty;
    sp_tp.playing = keep_play;
    en_ext = keep_ext;
    en_frozen = keep_frozen;
    en_pulse_rest = keep_rest;
    ui.view = keep_view;
    for (i = 0; i < NB; i++) {
        const char *l[HELP_LINES];
        if (!help_lines(i, l))
            continue;
        ui.help = (uint8_t)(i + 1);
        sp_help();
        sp_print("HELP", sp_buf);
    }
    ui.help = keep_help;
    for (x = 0; x < 12; x++)
        for (i = 0; i < (int)NCHORD_Q; i++) {
            sp_n = 0;
            sp_cat("Chord ");
            sp_chord_q(x, CHORD_Q[i][0]);
            sp_print("CHORD", sp_buf);
        }
    for (i = 0; i < (int)(sizeof MSG / sizeof MSG[0]); i++) {
        msg_text(MSG[i][0], MSG[i][1], t);
        sp_print("MSG", t);
    }
    for (i = 0; i < (int)(sizeof WARN / sizeof WARN[0]); i++) {
        msg_text(WARN[i][0], WARN[i][1], t);
        sp_print("WARN", t);
    }
    for (x = 0; x < 12; x++) {
        msg_text("ADDED", EN_NOTE_NAME[x], t);
        sp_print("MSG", t);
        msg_text("REMOVED", EN_NOTE_NAME[x], t);
        sp_print("MSG", t);
    }
    for (x = 0; x < EN_NMODES; x++) {
        msg_text("MODE", EN_MODE_NAME[x], t);
        sp_print("MSG", t);
    }
    for (x = -2; x <= 2; x++) {
        char o[8];
        en_param_text(P_BOCT, x, o);
        msg_text("BELL OCTAVE", o, t);
        sp_print("MSG", t);
    }
    for (x = 30; x <= 120; x += 45) {
        char o[8];
        itoa_u((uint32_t)x, o);
        msg_text("TEMPO", o, t);
        sp_print("MSG", t);
    }
    for (x = 0; x < NPIECES; x++) {
        project_piece(x);
        sp_piece_text();
        sp_print("MSG", sp_buf);
        msg_text("RESET", piece_name(x), t);
        sp_print("MSG", t);
    }
    proj = keep;
    sp_print("MSG", "Tempo EXT");
    sp_print("MSG", "Tempo 72");
    for (x = 0; x <= 4; x++)                          /* the battery, at the end of WHERE's first part */
        sp_print("WHERE", batt_words(x));
}
#endif

void ui_init(void)
{
    memset(&ui, 0, sizeof ui);
    ui.touched = -1;
    lcd_fill(0, 0, 240, 240, K_BG);
    if (!en_playing)
        en_play(1);                              /* it grows from the start */
    sp_tp.playing = 1;
    sp_tp.play_t = plat_ms();
}

void ui_frame(void)
{
    input();
    guard_tick();
    autosave();
    draw_header();
    draw_main();
    draw_knobs();
    leds();
    speak();
    ann_tick(plat_ms());
    ui.frame++;
}

void ui_input_only(void) { input(); }
