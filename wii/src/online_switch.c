/* Slippi or YouGame from Slippi's Online Play screen, with Z, as in Melee
 * Unlocked (its online menu's two pages: "Z: Slippi" / "Z: YouGame",
 * sourceport/game/shim/mu_online_pages.inc).
 *
 * Both services play through the same screen, character select and netplay
 * (Slippi's codeset and so_netplay.c); Z only changes whose matchmaking the
 * next search uses (slippi/so_client.c's so_client_switch_provider). The
 * switch is refused during a match, and to Slippi without its account
 * (user.json). The choice is kept in settings.ini (`provider`), so the
 * launcher opens on it next time.
 *
 * A line at the bottom of the screen says which service is in use and what
 * Z does: the game's own debug text (if/textlib.c), which every scene sets
 * up (gmscene.c: un_802FF78C), drawn above the menu. Each frame of the main
 * menu: mod_menu.c's melee_wii_menu_frame calls this first. */

#ifdef MELEE_ORIG_CODE

#include "melee_wii.h"

#include <stdio.h>
#include <string.h>

#include <dolphin/os.h>

#include "launcher.h"
#include "slippi/so_wii.h"

/* ---- the game's (1.02) --------------------------------------------------- */

/* if/types.h's DevText, with plain bytes for its colours: this file sets
 * them itself instead of passing GXColor by value to the game's code */
typedef struct OsdColor {
    u8 r, g, b, a;
} OsdColor;

typedef struct OsdText {
    s16 x, y;
    u8 w, h, cursor_x, cursor_y;
    f32 scale_x, scale_y;
    OsdColor bg_color;
    OsdColor text_colors[4];
    s8 id;
    u8 line_width;
    u8 flags;
    u8 bits;
    void* buf;
    struct OsdText* prev;
    struct OsdText* next;
} OsdText;
_Static_assert(sizeof(void*) != 4 || sizeof(OsdText) == 0x34, "if/types.h's DevText");

OsdText* DevText_Create(char id, int x, int y, int w, int h, void* buf);
void* DevText_GetGObj(void);
void DevText_Show(void* gobj, OsdText* text);
void DevText_HideCursor(OsdText* text);
void DevText_80302AC0(OsdText* text); /* no wrapping */
void DevText_ShowBackground(OsdText* text);
void DevText_HideBackground(OsdText* text);
void DevText_ShowText(OsdText* text);
void DevText_HideText(OsdText* text);
void DevText_SetScale(OsdText* text, f32 x, f32 y);
void DevText_SetCursorXY(OsdText* text, int x, int y);
void DevText_Erase(OsdText* text);
void DevText_Print(OsdText* text, char* str);
u64 gm_GetButtonsTriggered(u8 pad);
void lbAudioAx_80024030(int sound); /* 0 back, 1 forward, 2 move */

#define DEVTEXT_DRAWLIST (*(OsdText* volatile*) 0x804D6E18) /* devtext_drawlist */
#define MAIN_MENU_KIND (*(volatile u8*) 0x804A04F0)          /* mn_804A04F0.cur_menu */
#define MENU_KIND_ONLINE 8                                    /* Slippi's Online Play screen */
#define MAIN_MENU_COOLDOWN (*(volatile u16*) 0x804D6BC8)     /* mn_804D6BC8.cooldown */
#define PAD_Z 0x10u
#define ANY_PAD 4

/* ---- the line ------------------------------------------------------------ */

#define OSD_ID 29 /* (the game's own debug texts use ids below 10) */
#define OSD_W 50 /* > the longest line (so_provider.c: 46): a full line wraps, and one line wrapped is erased */
#define OSD_H 1
#define OSD_X 22
#define OSD_Y 458
#define NOTICE_FRAMES 150 /* a refusal's line, 2.5 s */

static OsdText* s_text;
static u16 s_buf[OSD_W * OSD_H]; /* DevTextGlyph: 2 bytes */
#define SHOWN_NONE (-100)
static int s_shown = SHOWN_NONE; /* what the line says: the provider, a refusal (< 0), or nothing yet */
static int s_refused;            /* the refusal shown (< 0), until s_notice runs out */
static int s_notice;

/* The text is the scene's: a new scene empties the list and its pool */
static int text_alive(void)
{
    for (OsdText* t = DEVTEXT_DRAWLIST; t != NULL; t = t->next) {
        if (t == s_text) {
            return 1;
        }
    }
    return 0;
}

static OsdText* text_get(void)
{
    void* gobj = DevText_GetGObj();
    if (s_text != NULL && text_alive()) {
        return s_text;
    }
    s_text = NULL;
    s_shown = SHOWN_NONE;
    if (gobj == NULL) {
        return NULL;
    }
    s_text = DevText_Create(OSD_ID, OSD_X, OSD_Y, OSD_W, OSD_H, s_buf);
    if (s_text == NULL) {
        return NULL;
    }
    DevText_Show(gobj, s_text);
    DevText_HideCursor(s_text);
    DevText_80302AC0(s_text);
    DevText_SetScale(s_text, 12.0f, 18.0f); /* 50 x 12 + 22: within 640 */
    s_text->bg_color = (OsdColor) { 0x10, 0x10, 0x18, 0xB0 };
    s_text->text_colors[0] = (OsdColor) { 0xFF, 0xFF, 0xFF, 0xFF };
    s_text->text_colors[1] = (OsdColor) { 0xFF, 0x90, 0x80, 0xFF }; /* a refusal */
    return s_text;
}

static void draw(OsdText* text, int provider)
{
    char line[OSD_W + 1];
    int say = s_notice > 0 ? s_refused : provider;
    if (say == s_shown) {
        return;
    }
    s_shown = say;
    so_wii_provider_hint(s_notice > 0 ? s_refused : 0, line, sizeof(line));
    DevText_Erase(text);
    DevText_SetCursorXY(text, 0, 0);
    text->bits = (u8) ((text->bits & ~3u) | (s_notice > 0 ? 1u : 0u)); /* current_color */
    DevText_Print(text, line);
    DevText_ShowText(text);
    DevText_ShowBackground(text);
}

static void remember(int provider)
{
    LauncherSettings s;
    launcher_settings_load(&s, LAUNCHER_SETTINGS);
    if (s.provider != provider) {
        s.provider = provider;
        launcher_settings_save(&s, LAUNCHER_SETTINGS);
    }
}

void melee_wii_online_switch_frame(void)
{
    int provider = so_wii_provider();
    OsdText* text;
    if (provider < 0 || MAIN_MENU_KIND != MENU_KIND_ONLINE) {
        if (s_text != NULL && text_alive()) {
            DevText_HideText(s_text);
            DevText_HideBackground(s_text);
        }
        s_shown = SHOWN_NONE;
        s_notice = 0;
        return;
    }
    text = text_get();
    if (MAIN_MENU_COOLDOWN == 0 && (gm_GetButtonsTriggered(ANY_PAD) & PAD_Z) != 0) {
        int to = !provider;
        int res = so_wii_switch_provider(to);
        if (res == 0) {
            OSReport("online: Z: matchmaking is %s's now\n", to ? "YouGame" : "Slippi");
            lbAudioAx_80024030(to ? 0 : 1); /* as Melee Unlocked: forward to Slippi, back to YouGame */
            remember(to);
            provider = to;
            s_notice = 0;
        } else if (res < 0) {
            OSReport("online: Z: no switch to %s (%d)\n", to ? "YouGame" : "Slippi", res);
            s_refused = res;
            s_notice = NOTICE_FRAMES;
        }
        s_shown = SHOWN_NONE;
    }
    if (s_notice > 0 && --s_notice == 0) {
        s_shown = SHOWN_NONE;
    }
    if (text != NULL) {
        draw(text, provider);
    }
}

#endif
