/* slippi_online/so_suggest.h
 * Mid-frame inputs from the other players (Slippi 3.7.0's input suggestions,
 * which Melee Unlocked sends too): a player's newest controller state between
 * frames, stamped with the pad frame it first applies to. When the game has to
 * predict that player's input, it gets the newest applicable suggestion
 * instead of the last input received. Suggestions only feed predictions: the
 * game records every prediction and rolls back when the real input differs.
 * The rules are Slippi's own (Melee Unlocked's slippi_input_suggestions.h), so
 * both judge and use each other's suggestions the same way. A player whose
 * suggestions keep disagreeing with their real inputs is ignored for the rest
 * of the game. Off unless the launcher's "Early inputs" is on.
 */
#ifndef SO_SUGGEST_H
#define SO_SUGGEST_H

#include "so_platform.h"

#define SO_SUGGEST_PAD 8	/* buttons (big endian), stick x/y, C-stick x/y, L, R */
#define SO_SUGGEST_REPORT 12	/* the game's whole pad report */
#define SO_SUGGEST_FRAMES 7	/* frames after the latest received one the game can ask for */

/* A new game: `enabled` uses the suggestions, `remotes` players (at most 3) */
void so_suggest_start(int enabled, int remotes);
void so_suggest_end(void);
/* From the network thread */
void so_suggest_on_suggestion(int remote, s32 target_frame, u32 seq, const u8 pad[SO_SUGGEST_PAD]);
void so_suggest_on_input(int remote, s32 frame, const u8 pad[SO_SUGGEST_PAD]);
/* The input the game should use for each of the frames after `latest_frame`:
 * `latest` (the latest received report) unless a suggestion applies. */
void so_suggest_fill(int remote, s32 latest_frame, int disconnected, const u8 latest[SO_SUGGEST_REPORT],
	u8 out[SO_SUGGEST_FRAMES][SO_SUGGEST_REPORT]);
/* For the end-of-game log line */
void so_suggest_log(void);

#endif
