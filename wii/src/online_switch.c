/* Online Play as Melee Unlocked's online menu (sourceport/game/shim/
 * mu_online_pages.inc, mu_menu_label.c): two pages, YouGame's and Slippi's,
 * Z turning between them, and Unranked's slider (left / right) choosing
 * whose Unranked it searches: "Unranked", "Both Unranked", "Slippi Unranked".
 *
 * Slippi's codeset draws the screen: main menu kind 8, options 0-4 (Ranked,
 * Unranked, Direct, Teams, Party), whose rows the game lays out by how many
 * are unlocked (mn_80229938). As Melee Unlocked's pages:
 *   YouGame: Ranked, Unranked, Doubles, Friends, Squad Strike (options 0-4,
 *            Doubles on option 2 and Friends on 3);
 *   Slippi:  Slippi Direct, Slippi Unranked, Slippi Teams, Slippi Party
 *            (options 1-4, Ranked's option 0 locked: four rows; Direct's
 *            label on option 1 and Unranked's on 2).
 * A row's press is its option's (Friends and Slippi Direct are Direct,
 * whichever option shows them): the hovered option is set to it before the
 * screen's own code sees the A. Rows the Wii can't play yet (YouGame's
 * Ranked, Doubles and Squad Strike, Slippi's Teams and Party) say so in the
 * description box, and the A is kept from the screen (the cooldown).
 *
 * - The labels and the heading ("YouGame" / "Slippi" for "Online Play") are
 *   Melee Unlocked's own art (in Slippi's letters), written into the game's
 *   loaded MnMaAll.usd.
 * - The rows each page shows: the Wii's boot codes' lock at mn_80229938
 *   (their "li r0, 0x19" mask), 0 on YouGame's page, 1 on Slippi's.
 * - Z: the other page (so_client_switch_provider), the screen rebuilt as the
 *   game's own menus change (mn_80229894, as Melee Unlocked's pages_flip),
 *   from the screen's proc (its gobj found and made the current one).
 * - The description box: the row's own words, then "Z: Slippi" or
 *   "Z: YouGame" (the description's creation, mn_80229A7C, is redirected
 *   here: cmake/Wii.cmake), or a notice in its place.
 *
 * Each frame of the main menu: mod_menu.c's melee_wii_menu_frame calls
 * melee_wii_online_switch_frame first; pad.c's scene hook, before the main
 * menu's scene, melee_wii_online_scene. */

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

void GXInvalidateTexAll(void);
void DCFlushRange(void* addr, u32 len);
void ICInvalidateRange(void* addr, u32 len);
void lbAudioAx_80024030(int sound); /* 0 back, 1 forward, 2 move */
void mn_80229A7C(void* data, int menu_kind, int selection); /* the hovered row's description */
void mn_80229894(s32 menu, u16 selection, s32 state);     /* a main menu screen built */
u8* so_files_data(const char* name, u32* size);            /* slippi/so_files.c: Slippi's menu files */

/* sysdolphin/baselib/sislib.h's, only the fields used here (the game's text) */
typedef struct SisBuffer {
    u8* end;
    u8* data;
    u32 size;
    u32 count;
} SisBuffer;
typedef struct SisText SisText; /* HSD_Text */
#define TEXT_SIS(t) (*(u8**) ((u8*) (t) + 0x5C))          /* .sis_buffer */
#define TEXT_X60(t) (*(u8**) ((u8*) (t) + 0x60))          /* .x60: position in it */
#define TEXT_ALLOC(t) (*(SisBuffer**) ((u8*) (t) + 0x64)) /* .alloc_data */
s32 HSD_SisLib_803A67EC(u8* out, u8* text); /* ASCII to SIS */
void* HSD_SisLib_Alloc(s32 size);
void HSD_SisLib_Free(void* p);

#define MAIN_MENU_KIND (*(volatile u8*) 0x804A04F0)       /* mn_804A04F0.cur_menu */
#define MAIN_MENU_HOVERED (*(volatile u16*) 0x804A04F2)   /* mn_804A04F0.hovered_selection */
#define MAIN_MENU_ENTERING (*(volatile u8*) 0x804A0501)   /* mn_804A04F0.entering_menu */
#define MAIN_MENU_COOLDOWN (*(volatile u16*) 0x804D6BC8)  /* mn_804D6BC8.cooldown */
#define MN_ARCHIVE (*(u8* volatile*) 0x804D6BB8)           /* mn_804D6BB8: MnMaAll's HSD_Archive */
#define MN_KINDS 0x803EB6B0u                               /* mn_803EB6B0: MenuKindData, 0x14 each */
#define CURRENT_PROC_GOBJ (*(void* volatile*) 0x804D781C)  /* HSD_GObj_CurrentInvokedProcGObj */
#define PLINK_HEADS (*(u8*** volatile) 0x804D782C)         /* HSD_GObjPLinkHead */
#define PLINK_MAX (*(volatile u8*) 0x804CE380)              /* HSD_GObjLibInitData.p_link_max */
#define MENU_KIND_ONLINE 8
#define STATE_ENTER_TO 1 /* MENU_STATE_ENTER_TO: the panel slides in, as a submenu */
#define STATE_EXIT_TO 3  /* MENU_STATE_EXIT_TO: as going back */
/* HSD_PadCopyStatus[4] (sysdolphin/baselib/controller.h, 0x44 each) */
#define PAD_TRIGGERED(pad) (*(volatile u32*) (0x804C20BCu + (pad) * 0x44u + 0x8))  /* .trigger */
#define PAD_ERR(pad) (*(volatile s8*) (0x804C20BCu + (pad) * 0x44u + 0x41))       /* .err: 0 connected */
#define PAD_LEFT 0x1u
#define PAD_RIGHT 0x2u
#define PAD_Z 0x10u
#define PAD_R 0x20u
#define PAD_L 0x40u
#define PAD_A 0x100u
#define PAD_START 0x1000u

/* Slippi's MnMaAll.usd (as so_files.c makes it from the disc and its
 * patch): where the options' labels and the heading are, file offsets */
#define FILE_HEADER 0x20u
#define OFF_HEADING 0x67F80u /* "Online Play", 168x28 I4 */
enum { OPT_RANKED, OPT_UNRANKED, OPT_DIRECT, OPT_TEAMS, OPT_PARTY, OPTS };
static const u32 OPT_OFF[OPTS] = { 0xF2640u, 0xF3C40u, 0x6EC0u, 0x16C0u, 0x20u };

/* Each page: what each option shows (its label) and does (the option whose
 * press and description it has) */
enum { SHOW_RANKED, SHOW_UNRANKED, SHOW_DOUBLES, SHOW_FRIENDS, SHOW_SQUAD, SHOW_SLP_DIRECT, SHOW_SLP_TEAMS,
       SHOW_SLP_PARTY };
static const u8 PAGE_SHOW[2][OPTS] = {
    /* Slippi */ { SHOW_RANKED, SHOW_SLP_DIRECT, SHOW_UNRANKED, SHOW_SLP_TEAMS, SHOW_SLP_PARTY },
    /* YouGame */ { SHOW_RANKED, SHOW_UNRANKED, SHOW_DOUBLES, SHOW_FRIENDS, SHOW_SQUAD },
};
static const u8 PAGE_DOES[2][OPTS] = {
    /* Slippi */ { OPT_RANKED, OPT_DIRECT, OPT_UNRANKED, OPT_TEAMS, OPT_PARTY },
    /* YouGame */ { OPT_RANKED, OPT_UNRANKED, OPT_TEAMS, OPT_DIRECT, OPT_PARTY },
};
static const u8 PAGE_LOCK[2] = { 0x01, 0x00 }; /* mn_80229938's mask: Slippi's page has no Ranked */
/* Z: the row the cursor goes to on the other page (Melee Unlocked's pairs:
 * Unranked and Unranked, Friends and Slippi Direct, the rest in place) */
static const u8 TURN_TO[2][OPTS] = {
    /* from Slippi's to YouGame's */ { OPT_UNRANKED, OPT_TEAMS, OPT_UNRANKED, OPT_DIRECT, OPT_PARTY },
    /* from YouGame's to Slippi's */ { OPT_TEAMS, OPT_DIRECT, OPT_UNRANKED, OPT_DIRECT, OPT_PARTY },
};

#define NOTICE_FRAMES 150 /* 2.5 s */
#define SETTLE_FRAMES 30  /* after a page turn: no Z or slider for half a second */

static int s_lock_set = -1;     /* the mask written, or -1 not yet */
static u32* s_lock_insn;        /* the boot codes' "li r0, mask" */
static u8* s_painted;           /* the archive whose labels are ours, and for what: */
static int s_painted_page = -1, s_painted_unranked = -1;
static void* s_menu;            /* the screen's MainMenuData (from its descriptions) */
static void* s_described;       /* the description this file last wrote */
static const char* s_notice;    /* a notice in the description box, for s_notice_frames */
static int s_notice_frames;
static int s_settle;            /* frames left before input counts again */

static int page_now(void)
{
    int page = so_wii_provider();
    return page == 1 ? 1 : 0;
}

/* ---- the rows each page shows ------------------------------------------- */

/* The Wii's boot codes (g_online_boot.bin) at mn_80229938: "cmpwi r3, 8;
 * bne; li r0, 0x19; srw r0, r0, r4; andi. r0, r0, 1; beq; li r3, 0; blr":
 * options 0, 3 and 4 of the Online Play screen locked. Its mask becomes the
 * page's: this file says why a row can't be played (row_locked). */
static void set_lock(int page)
{
    u32 mask = PAGE_LOCK[page];
    if (s_lock_insn == NULL) {
        u32 insn = *(volatile u32*) 0x80229938;
        s32 offset;
        u32* code;
        if ((insn & 0xFC000003u) != 0x48000000u) {
            return;
        }
        offset = (s32) (insn & 0x03FFFFFCu);
        if (offset & 0x02000000) {
            offset -= 0x04000000;
        }
        code = (u32*) (0x80229938u + (u32) offset);
        for (u32 i = 0; i < 12 && s_lock_insn == NULL; i++) {
            if (code[i] == 0x2C030008u && (code[i + 2] & 0xFFFF0000u) == 0x38000000u) {
                s_lock_insn = &code[i + 2];
            }
        }
        if (s_lock_insn == NULL) {
            OSReport("online: the boot codes' lock is not the one known: Online Play keeps its rows\n");
            s_lock_set = 0x19;
            return;
        }
    }
    if ((int) mask == s_lock_set) {
        return;
    }
    *s_lock_insn = 0x38000000u | mask; /* li r0, mask */
    DCFlushRange(s_lock_insn, 4);
    ICInvalidateRange(s_lock_insn, 4);
    s_lock_set = (int) mask;
}

/* What each option does on the page can't be played on the Wii yet */
static int row_locked(int page, int opt)
{
    int does = PAGE_DOES[page][opt];
    return does == OPT_RANKED || does == OPT_TEAMS || does == OPT_PARTY;
}

static const char* row_notice(int page, int opt)
{
    switch (PAGE_SHOW[page][opt]) {
    case SHOW_RANKED: return "YouGame Ranked is not on the Wii yet.";
    case SHOW_DOUBLES: return "Doubles is not on the Wii yet.";
    case SHOW_SQUAD: return "Squad Strike is not on the Wii yet.";
    case SHOW_SLP_TEAMS: return "Slippi Teams is not on the Wii yet.";
    default: return "Slippi Party is not on the Wii yet.";
    }
}

/* ---- the labels and the heading ----------------------------------------- */

static const u8* show_art(int show, int unranked)
{
    switch (show) {
    case SHOW_RANKED: return ART_YG_RANKED;
    case SHOW_UNRANKED: return unranked == 2 ? ART_UN_BOTH : unranked == 1 ? ART_UN_YOUGAME : ART_UN_SLIPPI;
    case SHOW_DOUBLES: return ART_YG_DOUBLES;
    case SHOW_FRIENDS: return ART_YG_FRIENDS;
    case SHOW_SQUAD: return ART_YG_SQUAD;
    case SHOW_SLP_DIRECT: return ART_SLP_DIRECT;
    case SHOW_SLP_TEAMS: return ART_SLP_TEAMS;
    default: return ART_SLP_PARTY;
    }
}

/* The game's copy of MnMaAll.usd (its data after the 0x20-byte header),
 * when it is Slippi's: the same size as so_files.c's, and at the heading
 * either Slippi's own texels or ours */
static u8* menu_file(void)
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
    u8* data = menu_file();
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
    for (int opt = 0; opt < OPTS; opt++) {
        put(data, OPT_OFF[opt], show_art(PAGE_SHOW[page][opt], unranked), ART_LABEL_BYTES);
    }
    put(data, OFF_HEADING, head, ART_HEAD_BYTES);
    GXInvalidateTexAll();
    s_painted = data;
    s_painted_page = page;
    s_painted_unranked = unranked;
}

/* ---- the description box ------------------------------------------------- */

/* SIS command lengths (HSD_SisLib_803A6478) and the row's own formatting up
 * to its first glyph: Melee Unlocked's mu_menu_label.h */
static int sis_size(unsigned op)
{
    switch (op) {
    case 5: return 3;
    case 6: case 7: case 8: case 9: case 10: case 14: return 5;
    case 12: return 4;
    default: return 1;
    }
}

static int sis_prefix(const u8* stream)
{
    int n = 0;
    while (stream != NULL && n < 128) {
        unsigned op = stream[n];
        if (op >= 0x20 || op == 0x1a) {
            return n;
        }
        if (!op || op == 8 || op == 9) {
            return 0;
        }
        n += sis_size(op);
    }
    return 0;
}

/* The description's words kept (keep) or not, then message: Melee Unlocked's
 * mu_menu_description_append, in the description's own formatting */
static void describe_text(SisText* text, int keep, const char* message)
{
    u8 encoded[256], stream[768];
    const u8* src;
    SisBuffer* alloc;
    int prefix, n, length;
    if (text == NULL || (src = TEXT_SIS(text)) == NULL || strlen(message) > 80) {
        return;
    }
    prefix = sis_prefix(src);
    if (prefix == 0) {
        return;
    }
    memcpy(stream, src, (u32) prefix);
    n = prefix;
    for (int i = prefix; keep && i < 400 && n < 500;) {
        unsigned op = src[i];
        int size = op >= 0x20 ? 2 : sis_size(op);
        if (!op || op == 8 || op == 9) {
            break;
        }
        if (op >= 0x20 || op == 0x1a) {
            memcpy(stream + n, src + i, (u32) size);
            n += size;
        }
        i += size;
    }
    length = HSD_SisLib_803A67EC(encoded, (u8*) message);
    for (int i = 0; i < length && n < 740;) {
        unsigned op = encoded[i];
        int size = op >= 0x20 ? 2 : sis_size(op);
        if (op >= 0x20 || op == 0x1a) {
            memcpy(stream + n, encoded + i, (u32) size);
            n += size;
        }
        i += size;
    }
    stream[n] = 0;
    alloc = (SisBuffer*) HSD_SisLib_Alloc(sizeof(*alloc));
    if (alloc == NULL) {
        return;
    }
    alloc->data = (u8*) HSD_SisLib_Alloc(n + 1);
    if (alloc->data == NULL) {
        HSD_SisLib_Free(alloc);
        return;
    }
    memcpy(alloc->data, stream, (u32) n + 1);
    alloc->end = alloc->data + n;
    alloc->size = n + 1;
    alloc->count = 0;
    if (TEXT_ALLOC(text) != NULL) {
        HSD_SisLib_Free(TEXT_ALLOC(text)->data);
        HSD_SisLib_Free(TEXT_ALLOC(text));
    }
    TEXT_ALLOC(text) = alloc;
    TEXT_SIS(text) = alloc->data;
    TEXT_X60(text) = NULL;
}

#define MENU_DESCRIPTION(data) (*(SisText**) ((u8*) (data) + 0xAC)) /* MainMenuData.description */

/* cmake/Wii.cmake's redirects of the game's mn_80229A7C (fn_8022AFEC,
 * mn_8022B3A0): the hovered row's description; on Online Play the words of
 * what the row does, then the page's Z, or a notice */
void melee_wii_menu_describe(void* data, int menu_kind, int selection)
{
    int page;
    if (menu_kind != MENU_KIND_ONLINE || so_wii_provider() < 0 || selection < 0 || selection >= OPTS) {
        mn_80229A7C(data, menu_kind, selection);
        return;
    }
    page = page_now();
    s_menu = data;
    mn_80229A7C(data, menu_kind, PAGE_DOES[page][selection]);
    if (s_notice_frames > 0) {
        describe_text(MENU_DESCRIPTION(data), 0, s_notice);
    } else {
        describe_text(MENU_DESCRIPTION(data), 1, page ? "  Z: Slippi" : "  Z: YouGame");
    }
    s_described = MENU_DESCRIPTION(data);
}

/* cmake/Wii.cmake's redirect in mn_8022B3A0, which builds a main menu screen
 * (and its first description inline, out of the redirect's reach): its
 * MainMenuData, kept; the next frame finds the description new, and writes it */
void GObj_InitUserData(void* gobj, u8 kind, void (*remove)(void*), void* data);
void melee_wii_menu_panel(void* gobj, u8 kind, void (*remove)(void*), void* data)
{
    GObj_InitUserData(gobj, kind, remove, data);
    s_menu = data;
    s_described = NULL;
}

static void redescribe(void)
{
    if (s_menu != NULL && MAIN_MENU_KIND == MENU_KIND_ONLINE) {
        melee_wii_menu_describe(s_menu, MENU_KIND_ONLINE, MAIN_MENU_HOVERED);
    }
}

static void notice(const char* text)
{
    s_notice = text;
    s_notice_frames = NOTICE_FRAMES;
    redescribe();
}

/* ---- the page turn -------------------------------------------------------- */

/* The screen's proc: the gobj whose proc is the Online Play screen's think */
static void* screen_gobj(void)
{
    void* think = *(void**) (MN_KINDS + MENU_KIND_ONLINE * 0x14u + 0x10u);
    u8** heads = PLINK_HEADS;
    if (think == NULL || heads == NULL) {
        return NULL;
    }
    for (int link = 0; link <= PLINK_MAX; link++) {
        for (u8* gobj = heads[link]; gobj != NULL; gobj = *(u8**) (gobj + 0x8)) { /* HSD_GObj.next */
            u8* proc = *(u8**) (gobj + 0x18);                                       /* HSD_GObj.proc */
            if (proc != NULL && *(void**) (proc + 0x14) == think) {                 /* .on_invoke */
                return gobj;
            }
        }
    }
    return NULL;
}

/* The screen built again for the page (its rows, its labels), sliding in as
 * the game's own menus do: Melee Unlocked's pages_flip */
static int rebuild(int page, int row)
{
    void* gobj = screen_gobj();
    void* current;
    if (gobj == NULL) {
        OSReport("online: Online Play's proc not found: the page is not turned\n");
        return -1;
    }
    set_lock(page);
    /* The old panel leaves as on any change of screen: its proc (fn_8022AFEC)
     * slides it out and frees it once its menu is not the current one, which
     * a page turn (Online Play to Online Play) would never make it see: it
     * stayed, drawn under the new one. Its MainMenuData.menu_kind, another
     * screen's (the main menu's) */
    if (s_menu != NULL && *(volatile u8*) s_menu == MENU_KIND_ONLINE) {
        *(volatile u8*) s_menu = 0;
    }
    current = CURRENT_PROC_GOBJ;
    CURRENT_PROC_GOBJ = gobj; /* (mn_80229894 frees the proc that calls it) */
    MAIN_MENU_ENTERING = page ? 0 : 1;
    mn_80229894(MENU_KIND_ONLINE, (u16) row, page ? STATE_EXIT_TO : STATE_ENTER_TO);
    CURRENT_PROC_GOBJ = current == gobj ? NULL : current;
    return 0;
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

/* ---- each frame ------------------------------------------------------------ */

/* pad.c's melee_wii_scene: before the main menu's scene, whose Online Play
 * screen is built as it is entered (before its first frame) */
void melee_wii_online_scene(int kind)
{
    if (kind == 1 && so_wii_provider() >= 0) {
        set_lock(page_now());
        s_menu = NULL;
        s_notice_frames = 0;
    }
}

void melee_wii_online_switch_frame(void)
{
    int page, unranked, opt;
    u32 pressed;
    if (so_wii_provider() < 0) {
        return; /* not Slippi Online's game */
    }
    page = page_now();
    set_lock(page);
    unranked = so_wii_unranked_provider();
    if (MAIN_MENU_KIND != MENU_KIND_ONLINE) {
        s_notice_frames = 0;
        return;
    }
    opt = MAIN_MENU_HOVERED;
    pressed = 0;
    if (MAIN_MENU_COOLDOWN == 0) {
        /* the buttons pressed this frame on each connected controller
         * (HSD_PadCopyStatus; gm_1A36.c's slot 4 kept an old press, and an
         * unplugged port's own fields drift) */
        for (u32 pad = 0; pad < 4; pad++) {
            if (PAD_ERR(pad) == 0) {
                pressed |= PAD_TRIGGERED(pad);
            }
        }
    }
    if (s_settle > 0) {
        s_settle--;
        pressed &= ~(PAD_Z | PAD_LEFT | PAD_RIGHT | PAD_L | PAD_R);
    }
    if (pressed & PAD_Z) {
        int to = !page;
        int res = so_wii_switch_provider(to);
        if (res == 0) {
            OSReport("online: Z (buttons %08x): the %s page\n", (unsigned) pressed, to ? "YouGame" : "Slippi");
            s_settle = SETTLE_FRAMES;
            lbAudioAx_80024030(to ? 0 : 1); /* as Melee Unlocked: forward to Slippi, back to YouGame */
            remember(to);
            s_notice_frames = 0;
            unranked = so_wii_unranked_provider();
            paint(to, unranked);
            if (rebuild(to, opt < OPTS ? TURN_TO[page][opt] : OPT_UNRANKED) < 0) {
                so_wii_switch_provider(page); /* (no screen to turn: the page stays) */
                paint(page, so_wii_unranked_provider());
            }
            return;
        }
        if (res < 0) {
            notice(so_provider_refusal((SoSwitchResult) res));
        }
    } else if (opt < OPTS && PAGE_DOES[page][opt] == OPT_UNRANKED &&
               (pressed & (PAD_LEFT | PAD_RIGHT | PAD_L | PAD_R)) != 0)
    {
        /* (the d-pad and L / R, as the game's own choices on a row; not the stick) */
        /* YouGame | Both | Slippi, round from either end (Melee Unlocked's slider) */
        static const int ORDER[3] = { 1, 2, 0 };
        int at = unranked == 1 ? 0 : unranked == 2 ? 1 : 2;
        int right = (pressed & (PAD_RIGHT | PAD_R)) != 0;
        int to = ORDER[(at + (right ? 1 : 2)) % 3];
        int res = so_wii_set_unranked(to);
        if (res == 0) {
            OSReport("online: Unranked slider (buttons %08x)\n", (unsigned) pressed);
            lbAudioAx_80024030(2);
            unranked = to;
        } else if (res < 0) {
            notice(so_provider_refusal((SoSwitchResult) res));
        }
    } else if ((pressed & (PAD_A | PAD_START)) != 0 && opt < OPTS) {
        if (row_locked(page, opt)) {
            MAIN_MENU_COOLDOWN = 2; /* the screen's own code is not to see the button */
            lbAudioAx_80024030(0);
            notice(row_notice(page, opt));
        } else if (PAGE_DOES[page][opt] != opt) {
            MAIN_MENU_HOVERED = PAGE_DOES[page][opt]; /* Friends, Slippi Direct, Unranked: their option's press */
        }
    }
    paint(page, unranked);
    if (s_notice_frames > 0 && --s_notice_frames == 0) {
        redescribe();
    }
    if (s_menu != NULL && MENU_DESCRIPTION(s_menu) != NULL && MENU_DESCRIPTION(s_menu) != s_described) {
        redescribe(); /* (a description made without the redirect) */
    }
}

#endif
