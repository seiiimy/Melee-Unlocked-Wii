/* Online Play as Melee Unlocked's online menu (sourceport/game/shim/
 * mu_online_pages.inc): two pages, YouGame's and Slippi's, Z turning between
 * them, and Unranked's slider (left / right) choosing whose Unranked it
 * searches.
 *
 * Slippi's codeset draws the screen (main menu kind 8, options 0-4: Ranked,
 * Unranked, Direct, Teams, Party). This file, each frame of the main menu
 * (mod_menu.c's melee_wii_menu_frame calls it first):
 * - unlocks the five rows (the Wii's boot codes lock 0, 3 and 4 at
 *   mn_80229938: its "li r0, 0x19" mask);
 * - labels them for the page, with Melee Unlocked's own label art (in
 *   Slippi's letters), written into the game's loaded copy of MnMaAll.usd:
 *   YouGame: Ranked, Unranked, Friends (Direct by YouGame code), Doubles,
 *   Squad Strike; Slippi: Ranked, Unranked, Slippi Direct, Slippi Teams,
 *   Slippi Party; the heading "YouGame" / "Slippi" for "Online Play";
 * - refuses with a notice the rows the Wii can't play yet (YouGame's
 *   Ranked, Doubles and Squad Strike; Slippi's Ranked, Teams and Party),
 *   keeping A from the screen's own code (the cooldown, as mod_menu.c's
 *   Extra);
 * - Z: the other page (slippi/so_client.c's so_client_switch_provider: not
 *   during a match, not to Slippi without user.json), kept in settings.ini;
 *   left / right on Unranked: its service (so_client_set_unranked).
 * The labels change in place (no page-turn animation: the screen's rebuild,
 * mn_80229894, frees the proc that calls it).
 *
 * A line under the description box says what Z and the slider do, or why a
 * row can't be played: the game's debug text (if/textlib.c), which every
 * scene sets up (gmscene.c: un_802FF78C). */

#ifdef MELEE_ORIG_CODE

#include "melee_wii.h"

#include <stdio.h>
#include <string.h>

#include <dolphin/os.h>

#include "launcher.h"
#include "online_pages_art.h"
#include "slippi/so_provider.h"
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
void GXInvalidateTexAll(void);
void DCFlushRange(void* addr, u32 len);
void ICInvalidateRange(void* addr, u32 len);
void DevText_SetXY(OsdText* text, int x, int y);
u8* so_files_data(const char* name, u32* size); /* slippi/so_files.c: Slippi's menu files */
void lbAudioAx_80024030(int sound); /* 0 back, 1 forward, 2 move */

#define DEVTEXT_DRAWLIST (*(OsdText* volatile*) 0x804D6E18) /* devtext_drawlist */
#define MAIN_MENU_KIND (*(volatile u8*) 0x804A04F0)          /* mn_804A04F0.cur_menu */
#define MENU_KIND_ONLINE 8                                    /* Slippi's Online Play screen */
#define MAIN_MENU_COOLDOWN (*(volatile u16*) 0x804D6BC8)     /* mn_804D6BC8.cooldown */
#define MAIN_MENU_HOVERED (*(volatile u16*) 0x804A04F2)     /* mn_804A04F0.hovered_selection */
#define MN_ARCHIVE (*(u8* volatile*) 0x804D6BB8)              /* mn_804D6BB8: MnMaAll's HSD_Archive */
#define PAD_LEFT 0x1u
#define PAD_RIGHT 0x2u
#define PAD_Z 0x10u
#define PAD_R 0x20u
#define PAD_L 0x40u
#define PAD_A 0x100u
#define PAD_START 0x1000u
#define STICK_LEFT 0x40000u
#define STICK_RIGHT 0x80000u
#define ANY_PAD 4

/* Slippi's MnMaAll.usd (as so_files.c makes it from the disc and its
 * patch): where the rows' labels and the heading are, file offsets */
#define FILE_HEADER 0x20u
#define OFF_RANKED 0xF2640u
#define OFF_UNRANKED 0xF3C40u
#define OFF_DIRECT 0x6EC0u
#define OFF_TEAMS 0x16C0u
#define OFF_PARTY 0x20u
#define OFF_HEADING 0x67F80u /* "Online Play", 168x28 I4 */
enum { ROW_RANKED, ROW_UNRANKED, ROW_DIRECT, ROW_TEAMS, ROW_PARTY, ROWS };
static const u32 ROW_OFF[ROWS] = { OFF_RANKED, OFF_UNRANKED, OFF_DIRECT, OFF_TEAMS, OFF_PARTY };

/* ---- the line ------------------------------------------------------------ */

#define OSD_ID 29 /* (the game's own debug texts use ids below 10) */
#define OSD_W 50 /* > the longest line (so_provider.c: 46): a full line wraps, and one line wrapped is erased */
#define OSD_H 1
#define OSD_X 22
#define OSD_Y 458
#define OSD_SCALE_X 12
#define NOTICE_FRAMES 150 /* a refusal's line, 2.5 s */

static OsdText* s_text;
static u16 s_buf[OSD_W * OSD_H]; /* DevTextGlyph: 2 bytes */
#define SHOWN_NONE (-100)
static int s_shown = SHOWN_NONE; /* what the line says: the provider, a refusal (< 0), or nothing yet */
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
    DevText_SetScale(s_text, (f32) OSD_SCALE_X, 18.0f); /* 50 x 12 + 22: within 640 */
    s_text->bg_color = (OsdColor) { 0x10, 0x10, 0x18, 0xB0 };
    s_text->text_colors[0] = (OsdColor) { 0xFF, 0xFF, 0xFF, 0xFF };
    s_text->text_colors[1] = (OsdColor) { 0xFF, 0x90, 0x80, 0xFF }; /* a refusal */
    return s_text;
}

/* ---- the rows ------------------------------------------------------------ */

static int s_unlocked;     /* the boot codes' lock of rows 0, 3 and 4 lifted */
static u8* s_painted;      /* the archive whose labels are ours, and for what: */
static int s_painted_page = -1, s_painted_unranked = -1;

/* The Wii's boot codes (g_online_boot.bin) at mn_80229938: "cmpwi r3, 8;
 * bne; li r0, 0x19; srw r0, r0, r4; andi. r0, r0, 1; beq; li r3, 0; blr":
 * options 0, 3 and 4 of the Online Play screen locked. Its mask becomes 0:
 * this file locks them itself, with a notice (row_locked). */
static void unlock_rows(void)
{
    u32 insn = *(volatile u32*) 0x80229938;
    u32* code;
    s32 offset;
    if (s_unlocked || (insn & 0xFC000003u) != 0x48000000u) {
        return;
    }
    offset = (s32) (insn & 0x03FFFFFCu);
    if (offset & 0x02000000) {
        offset -= 0x04000000;
    }
    code = (u32*) (0x80229938u + (u32) offset);
    for (u32 i = 0; i < 12; i++) {
        if (code[i] == 0x2C030008u && code[i + 2] == 0x38000019u) {
            code[i + 2] = 0x38000000u; /* li r0, 0 */
            DCFlushRange(&code[i + 2], 4);
            ICInvalidateRange(&code[i + 2], 4);
            s_unlocked = 1;
            OSReport("online: Online Play's rows unlocked (Melee Unlocked's pages)\n");
            return;
        }
    }
    s_unlocked = -1; /* (not the code known: the rows stay as they are) */
    OSReport("online: the boot codes' lock is not the one known: Online Play keeps its rows\n");
}

/* Both pages: Ranked, Doubles / Slippi Teams, Squad Strike / Slippi Party */
static int row_locked(int row)
{
    return row == ROW_RANKED || row == ROW_TEAMS || row == ROW_PARTY;
}

static const char* row_notice(int page, int row)
{
    static const char* const YG[ROWS] = { "YouGame Ranked: not on the Wii yet", "", "",
                                          "Doubles: not on the Wii yet", "Squad Strike: not on the Wii yet" };
    static const char* const SLP[ROWS] = { "Slippi Ranked: not on the Wii", "", "",
                                           "Slippi Teams: not on the Wii yet", "Slippi Party: not on the Wii yet" };
    return page ? YG[row] : SLP[row];
}

static const u8* row_art(int page, int unranked, int row)
{
    switch (row) {
    case ROW_RANKED: return ART_YG_RANKED;
    case ROW_UNRANKED:
        return unranked == 2 ? ART_BOTH_UNRANKED : unranked ? ART_YG_UNRANKED : ART_SLP_UNRANKED;
    case ROW_DIRECT: return page ? ART_YG_FRIENDS : ART_SLP_DIRECT;
    case ROW_TEAMS: return page ? ART_YG_DOUBLES : ART_SLP_TEAMS;
    default: return page ? ART_YG_SQUAD : ART_SLP_PARTY;
    }
}

/* The game's copy of MnMaAll.usd (its data after the 0x20-byte header),
 * when it is Slippi's: the same size as so_files.c's, and at the heading
 * either Slippi's own texels or ours */
static u8* menu_data(void)
{
    u8* archive = MN_ARCHIVE;
    u32 size = 0;
    u8* file = so_files_data("MnMaAll.usd", &size);
    u8* data;
    if (archive == NULL || file == NULL || size < OFF_HEADING + ART_HEAD_BYTES || *(u32*) archive != size) {
        return NULL;
    }
    data = *(u8**) (archive + 0x20); /* HSD_Archive.data */
    if (data == NULL) {
        return NULL;
    }
    if (memcmp(data + OFF_HEADING - FILE_HEADER, file + OFF_HEADING, 64) != 0 &&
        memcmp(data + OFF_HEADING - FILE_HEADER, ART_HEAD_YOUGAME, 64) != 0 &&
        memcmp(data + OFF_HEADING - FILE_HEADER, ART_HEAD_SLIPPI, 64) != 0)
    {
        return NULL;
    }
    return data;
}

static void put(u8* data, u32 off, const u8* art, u32 len)
{
    memcpy(data + off - FILE_HEADER, art, len);
    DCFlushRange(data + off - FILE_HEADER, len);
}

static void paint(int page, int unranked)
{
    u8* data = menu_data();
    const u8* head;
    if (data == NULL) {
        return;
    }
    head = page ? ART_HEAD_YOUGAME : ART_HEAD_SLIPPI;
    if (data == s_painted && page == s_painted_page && unranked == s_painted_unranked &&
        memcmp(data + OFF_HEADING - FILE_HEADER, head, 64) == 0)
    {
        return; /* (a new scene loads the file again: then it is painted again) */
    }
    for (int row = 0; row < ROWS; row++) {
        put(data, ROW_OFF[row], row_art(page, unranked, row), ART_LABEL_BYTES);
    }
    put(data, OFF_HEADING, head, ART_HEAD_BYTES);
    GXInvalidateTexAll();
    s_painted = data;
    s_painted_page = page;
    s_painted_unranked = unranked;
}

/* ---- the line ------------------------------------------------------------ */

static char s_notice_text[OSD_W + 1];

static void draw(OsdText* text, int page, int unranked)
{
    char line[OSD_W + 1];
    int key = s_notice > 0 ? 1000 : page * 100 + unranked * 10 + (MAIN_MENU_HOVERED == ROW_UNRANKED ? 1 : 0);
    int n;
    if (key == s_shown) {
        return;
    }
    s_shown = key;
    if (s_notice > 0) {
        snprintf(line, sizeof(line), "%s", s_notice_text);
    } else if (MAIN_MENU_HOVERED == ROW_UNRANKED) {
        /* the slider's other values, as Melee Unlocked's order: YouGame | Both | Slippi */
        snprintf(line, sizeof(line), "Z: %s    < >: YouGame | Both | Slippi", page ? "Slippi" : "YouGame");
    } else {
        snprintf(line, sizeof(line), "Z: %s", page ? "Slippi" : "YouGame");
    }
    n = (int) strlen(line);
    DevText_SetXY(text, 320 - n * OSD_SCALE_X / 2, OSD_Y);
    DevText_Erase(text);
    DevText_SetCursorXY(text, 0, 0);
    text->bits = (u8) ((text->bits & ~3u) | (s_notice > 0 ? 1u : 0u)); /* current_color */
    DevText_Print(text, line);
    DevText_ShowText(text);
    DevText_ShowBackground(text);
}

static void notice(const char* text)
{
    snprintf(s_notice_text, sizeof(s_notice_text), "%s", text);
    s_notice = NOTICE_FRAMES;
    s_shown = SHOWN_NONE;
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

/* pad.c's melee_wii_scene: before the main menu's scene, whose
 * Online Play screen is built as it is entered (before its first frame) */
void melee_wii_online_scene(int kind)
{
    if (kind == 1 && so_wii_provider() >= 0) {
        unlock_rows();
    }
}

void melee_wii_online_switch_frame(void)
{
    int page = so_wii_provider();
    int unranked;
    OsdText* text;
    u32 pressed;
    if (page < 0) {
        return; /* not Slippi Online's game */
    }
    unlock_rows();
    unranked = so_wii_unranked_provider();
    if (MAIN_MENU_KIND != MENU_KIND_ONLINE) {
        if (s_text != NULL && text_alive()) {
            DevText_HideText(s_text);
            DevText_HideBackground(s_text);
        }
        s_shown = SHOWN_NONE;
        s_notice = 0;
        return;
    }
    text = text_get();
    pressed = MAIN_MENU_COOLDOWN == 0 ? (u32) gm_GetButtonsTriggered(ANY_PAD) : 0;
    if (pressed & PAD_Z) {
        int to = !page;
        int res = so_wii_switch_provider(to);
        if (res == 0) {
            OSReport("online: Z: the %s page\n", to ? "YouGame" : "Slippi");
            lbAudioAx_80024030(to ? 0 : 1); /* as Melee Unlocked: forward to Slippi, back to YouGame */
            remember(to);
            page = to;
            unranked = so_wii_unranked_provider();
            s_notice = 0;
            s_shown = SHOWN_NONE;
        } else if (res < 0) {
            notice(so_provider_refusal((SoSwitchResult) res));
        }
    } else if (MAIN_MENU_HOVERED == ROW_UNRANKED && (pressed & (PAD_LEFT | PAD_RIGHT | PAD_L | PAD_R |
                                                                STICK_LEFT | STICK_RIGHT)) != 0)
    {
        /* YouGame | Both | Slippi, round from either end (as Melee Unlocked's slider) */
        static const int ORDER[3] = { 1, 2, 0 };
        int at = unranked == 1 ? 0 : unranked == 2 ? 1 : 2;
        int right = (pressed & (PAD_RIGHT | PAD_R | STICK_RIGHT)) != 0;
        int to = ORDER[(at + (right ? 1 : 2)) % 3];
        int res = so_wii_set_unranked(to);
        if (res == 0) {
            lbAudioAx_80024030(2);
            unranked = to;
            s_shown = SHOWN_NONE;
        } else if (res < 0) {
            notice(so_provider_refusal((SoSwitchResult) res));
        }
    } else if ((pressed & (PAD_A | PAD_START)) != 0 && MAIN_MENU_HOVERED < ROWS &&
               row_locked(MAIN_MENU_HOVERED))
    {
        /* the screen's own code is not to see the button */
        MAIN_MENU_COOLDOWN = 2;
        lbAudioAx_80024030(0);
        notice(row_notice(page, MAIN_MENU_HOVERED));
    }
    paint(page, unranked);
    if (s_notice > 0 && --s_notice == 0) {
        s_shown = SHOWN_NONE;
    }
    if (text != NULL) {
        draw(text, page, unranked);
    }
}

#endif
