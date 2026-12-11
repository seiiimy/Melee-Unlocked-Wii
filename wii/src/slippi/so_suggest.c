/* slippi_online/so_suggest.c
 * Mid-frame inputs from the other players (see so_suggest.h). A C port of
 * Melee Unlocked's slippi_input_suggestions.h (Slippi 3.7.0's rules).
 */
#include "so_suggest.h"
#include "string.h"
#include <math.h>

#define MAX_LEAD_FRAMES 120	/* further past the latest real input: garbage */
#define MAX_STORED 64	/* per player; the oldest goes first */
#define TRIGGER_DEADZONE 42
#define IGNORE_AFTER_POINTS 15
#define FRAMES_PER_DRAINED_POINT 200
#define WRONG_BUTTON_COST 3
#define FARTHER_ANALOG_COST 1

typedef struct {
	s32 target;
	u32 seq;
	u8 pad[SO_SUGGEST_PAD];
} Suggestion;

typedef struct {
	Suggestion s[MAX_STORED];
	int count;
	int has_real;
	s32 latest_frame;
	u8 latest_pad[SO_SUGGEST_PAD];
	u32 worse_bucket;	/* in frames' worth of draining */
	u32 mistakes;
	int ignored;
} Remote;

static struct {
	int on, enabled, remotes;
	Remote r[3];
	u32 received, predicted;
	SoMutex lock;
	int lock_ready;
} g;

void so_suggest_set_sending(int on);

static void lock(void)
{
	if (!g.lock_ready) {
		so_mutex_init(&g.lock);
		g.lock_ready = 1;
	}
	so_mutex_lock(&g.lock);
}

static void unlock(void)
{
	so_mutex_unlock(&g.lock);
}

static u32 iabs(int v)
{
	return (u32)(v < 0 ? -v : v);
}

static u16 wrong_buttons(const u8 *p, const u8 *real)
{
	return (u16)((((p[0] ^ real[0]) & 0x1F) << 8) | ((p[1] ^ real[1]) & 0x7F));
}

static u32 analog_error(const u8 *p, const u8 *real)
{
	u32 a, b, t6, t7;
	a = iabs((int)(s8)p[2] - (int)(s8)real[2]);
	b = iabs((int)(s8)p[3] - (int)(s8)real[3]);
	{
		u32 c = iabs((int)(s8)p[4] - (int)(s8)real[4]), d = iabs((int)(s8)p[5] - (int)(s8)real[5]);
		u32 stick = a > b ? a : b, cstick = c > d ? c : d;
		t6 = p[6] <= TRIGGER_DEADZONE && real[6] <= TRIGGER_DEADZONE ? 0 : iabs((int)p[6] - (int)real[6]);
		t7 = p[7] <= TRIGGER_DEADZONE && real[7] <= TRIGGER_DEADZONE ? 0 : iabs((int)p[7] - (int)real[7]);
		return stick + cstick + (t6 > t7 ? t6 : t7);
	}
}

/* The newest suggestion for `frame` when the latest real input is for
 * `latest_frame`: one for T applies from T on, and is newer than the real
 * inputs only when T > latest_frame */
static const Suggestion *best(const Remote *r, s32 latest_frame, s32 frame)
{
	const Suggestion *found = NULL;
	int i;
	for (i = 0; i < r->count; i++) {
		const Suggestion *s = &r->s[i];
		if (s->target > latest_frame && s->target <= frame && (!found || s->seq >= found->seq))
			found = s;
	}
	return found;
}

static u32 worse_cost(const u8 *previous, const u8 *suggested, const u8 *real)
{
	u16 pw = wrong_buttons(previous, real), sw = wrong_buttons(suggested, real);
	if (sw & ~pw)
		return WRONG_BUTTON_COST;
	if (sw == pw && analog_error(suggested, real) > analog_error(previous, real))
		return FARTHER_ANALOG_COST;
	return 0;
}

void so_suggest_start(int enabled, int remotes)
{
	lock();
	memset(g.r, 0, sizeof(g.r));
	g.on = 1;
	g.enabled = enabled;
	g.remotes = remotes < 0 ? 0 : remotes > 3 ? 3 : remotes;
	g.received = g.predicted = 0;
	unlock();
	so_suggest_set_sending(enabled);
}

void so_suggest_end(void)
{
	so_suggest_set_sending(0);
	lock();
	g.on = 0;
	unlock();
}

void so_suggest_on_suggestion(int remote, s32 target, u32 seq, const u8 pad[SO_SUGGEST_PAD])
{
	Remote *r;
	s32 latest;
	lock();
	if (!g.on || !g.enabled || remote < 0 || remote >= g.remotes) {
		unlock();
		return;
	}
	r = &g.r[remote];
	g.received++;
	latest = r->has_real ? r->latest_frame : 0;
	if (!r->ignored && target > latest && target <= latest + MAX_LEAD_FRAMES) {
		if (r->count == MAX_STORED) {
			memmove(&r->s[0], &r->s[1], (MAX_STORED - 1) * sizeof(Suggestion));
			r->count--;
		}
		r->s[r->count].target = target;
		r->s[r->count].seq = seq;
		memcpy(r->s[r->count].pad, pad, SO_SUGGEST_PAD);
		r->count++;
	}
	unlock();
}

void so_suggest_on_input(int remote, s32 frame, const u8 pad[SO_SUGGEST_PAD])
{
	Remote *r;
	int had, i, n;
	s32 prev_frame;
	u8 prev_pad[SO_SUGGEST_PAD];
	const Suggestion *s;
	lock();
	if (!g.on || !g.enabled || remote < 0 || remote >= g.remotes) {
		unlock();
		return;
	}
	r = &g.r[remote];
	had = r->has_real;
	prev_frame = r->latest_frame;
	memcpy(prev_pad, r->latest_pad, SO_SUGGEST_PAD);
	if (had && frame <= prev_frame) {
		unlock();
		return;
	}
	r->has_real = 1;
	r->latest_frame = frame;
	memcpy(r->latest_pad, pad, SO_SUGGEST_PAD);
	/* the suggestion in effect for this frame against what the player did */
	if (r->worse_bucket > 0)
		r->worse_bucket--;
	if ((s = best(r, frame - 1, frame)) != NULL && had && prev_frame == frame - 1) {
		u32 cost = worse_cost(prev_pad, s->pad, pad);
		r->worse_bucket += cost * FRAMES_PER_DRAINED_POINT;
		if (cost)
			r->mistakes++;
	}
	/* nothing at or before the latest real input is needed any more */
	for (i = n = 0; i < r->count; i++)
		if (r->s[i].target > frame)
			r->s[n++] = r->s[i];
	r->count = n;
	if (!r->ignored && r->worse_bucket > IGNORE_AFTER_POINTS * FRAMES_PER_DRAINED_POINT) {
		r->ignored = 1;
		r->count = 0;
		unlock();
		so_log("suggest: player %d's mid-frame inputs keep missing (%u wrong): ignored this game", remote + 1,
			(unsigned)r->mistakes);
		return;
	}
	unlock();
}

void so_suggest_fill(int remote, s32 latest_frame, int disconnected, const u8 latest[SO_SUGGEST_REPORT],
	u8 out[SO_SUGGEST_FRAMES][SO_SUGGEST_REPORT])
{
	const Remote *r;
	int k, used = 0;
	for (k = 0; k < SO_SUGGEST_FRAMES; k++)
		memcpy(out[k], latest, SO_SUGGEST_REPORT);
	lock();
	if (!g.on || !g.enabled || disconnected || remote < 0 || remote >= g.remotes || g.r[remote].ignored) {
		unlock();
		return;
	}
	r = &g.r[remote];
	for (k = 0; k < SO_SUGGEST_FRAMES; k++) {
		const Suggestion *s = best(r, latest_frame, latest_frame + 1 + k);
		if (s) {
			/* suggestions only have the inputs; the rest of the report is zero */
			memset(out[k], 0, SO_SUGGEST_REPORT);
			memcpy(out[k], s->pad, SO_SUGGEST_PAD);
			used = 1;
		}
	}
	if (used)
		g.predicted++;
	unlock();
}

void so_suggest_log(void)
{
	int i, ignored = 0;
	lock();
	for (i = 0; i < g.remotes; i++)
		ignored += g.r[i].ignored;
	if (g.enabled || g.received)
		so_log("suggest: early inputs %s: %u mid-frame inputs received, used in %u answers, %d players ignored",
			g.enabled ? "on" : "off", (unsigned)g.received, (unsigned)g.predicted, ignored);
	unlock();
}

/* ---- sending this Wii's own ---------------------------------------------- */

static volatile int s_sending;
static u8 s_last[SO_SUGGEST_PAD];
static int s_have_last;
/* two buffers: the interrupt writes the one not being read (polls are 11 ms
 * apart, a read takes microseconds) */
static u8 s_buf[2][SO_SUGGEST_PAD];
static volatile u32 s_written, s_taken;
static u32 s_sent_kept;

void so_suggest_set_sending(int on)
{
	s_sending = on;
	s_have_last = 0;
	s_taken = s_written;
}

int so_suggest_sending(void)
{
	return s_sending;
}

/* the sticks as the game sees them, in units of 1/80, pulled back inside the
 * unit circle */
static void sticks(const u8 *pad, float out[4])
{
	int i;
	for (i = 0; i < 2; i++) {
		float x = (float)(s8)pad[2 + i * 2], y = (float)(s8)pad[3 + i * 2];
		float len = sqrtf(x * x + y * y);
		float scale = len > 80.0f ? 80.0f / len : 1.0f;
		out[i * 2] = x * scale;
		out[i * 2 + 1] = y * scale;
	}
}

static int in_range(int range, const float v[4])
{
	switch (range) {
	case 0: return fabsf(v[0]) >= 23.0f;	/* past the deadzone */
	case 1: return fabsf(v[1]) >= 23.0f;
	case 2: return v[0] >= 64.0f;	/* dash right, 0.8 */
	case 3: return v[0] <= -64.0f;	/* dash left */
	case 4: return v[1] >= 53.0f;	/* tap jump, 0.6625 */
	case 5: return v[1] <= -56.0f;	/* crouch, -0.7 */
	case 6: return fabsf(v[2]) >= 23.0f;
	case 7: return fabsf(v[3]) >= 23.0f;
	case 8: return v[2] >= 64.0f;	/* side smashes */
	case 9: return v[2] <= -64.0f;
	case 10: return v[3] >= 53.0f;	/* up and down smash */
	default: return v[3] <= -53.0f;
	}
}

/* Melee Unlocked's is_meaningful_change (Slippi 3.7.0's rules): pressing or
 * releasing A, B, X, Y, L, R, Z or Start; a trigger crossing the light shield
 * line; a stick entering the deadzone's edge, dash, tap jump, crouch or smash
 * range. Moving back out is not sent: the real input brings that. */
int so_suggest_meaningful(const u8 prev[SO_SUGGEST_PAD], const u8 next[SO_SUGGEST_PAD])
{
	float before[4], after[4];
	int i;
	if (((prev[0] ^ next[0]) & 0x1F) != 0 || ((prev[1] ^ next[1]) & 0x70) != 0)
		return 1;
	for (i = 6; i < 8; i++)
		if ((prev[i] > TRIGGER_DEADZONE) != (next[i] > TRIGGER_DEADZONE))
			return 1;
	sticks(prev, before);
	sticks(next, after);
	for (i = 0; i < 12; i++)
		if (!in_range(i, before) && in_range(i, after))
			return 1;
	return 0;
}

void so_suggest_poll_pad(const u8 pad[SO_SUGGEST_PAD])
{
	if (!s_sending)
		return;
	if (s_have_last && so_suggest_meaningful(s_last, pad)) {
		u32 w = s_written + 1;
		memcpy(s_buf[w & 1], pad, SO_SUGGEST_PAD);
		s_written = w;
	}
	memcpy(s_last, pad, SO_SUGGEST_PAD);
	s_have_last = 1;
}

int so_suggest_take(u8 pad[SO_SUGGEST_PAD], u32 *seq)
{
	u32 w = s_written;
	if (w == s_taken)
		return 0;
	memcpy(pad, s_buf[w & 1], SO_SUGGEST_PAD);
	s_taken = w;
	*seq = ++s_sent_kept;
	return 1;
}

static int s_configured;

void so_suggest_configure(int on)
{
	s_configured = on != 0;
}

int so_suggest_configured(void)
{
	return s_configured;
}
