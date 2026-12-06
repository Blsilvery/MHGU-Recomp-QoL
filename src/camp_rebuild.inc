// Changing the weapon type, the Style or the Hunter Arts in the camp item box (issue #11). The game rebuilds the hunter
// for these (sPlayer's recreate: a new hunter object, one class per weapon type), which it otherwise only does in the
// village, so during a quest the rebuilt hunter needs what the quest's start gives a hunter:
//   - the quest archives of its weapon type and Style (the quest loaded the departing ones only): loaded through
//     sFestaFileLoader, and the rebuild held back REBUILD_DEFER_FRAMES while they load (rebuild_recreate);
//   - letting go: the quest hunter's first update holds the local hunter (vtable +0x374 with 1, its +0x1470), and the
//     quest start's spawn lets it go; nothing does that for a rebuilt hunter, which then neither moves nor shows. It is
//     let go once it has had its first update and the box has closed (rebuild_release);
//   - what it had: HP, stamina, conditions (Demondrug, Armorskin...), the Valor gauge (same Style), the charge of each
//     Hunter Art it keeps (rebuild_save_status, rebuild_restore_status); the Alchemy barrel leaves the quest pouch with
//     the Alchemy Style (rebuild_drop_barrel);
//   - a quest HUD built for it (weapon gauge, Valor or Alchemy gauge, Hunter Arts): rebuild_hud.
// Hunter Arts changed without a Style change get no rebuild from the game; rebuild_check_arts asks for one.
// Only the local hunter, and only in a quest without other hunters: the other players' games keep their copy of this
// hunter as they built it at the quest's start, so in a multiplayer quest the box refuses what would need a rebuild
// (camp_style_row_off, and the blocks at the end of this file).
enum {
    REBUILD_RECREATE = 0x27697C,   // sPlayer: replace a hunter by one built from equipment data (players, hunter, data)
    REBUILD_CREATE = 0x275A68,     // sPlayer: build a hunter (players, index, kind, data) -> hunter
    REBUILD_SLOTS = 0x1C,          // sPlayer: its hunter slots, the quest's hunters first
    REBUILD_QUEST_SLOTS = 4,
    REBUILD_DEFER_FRAMES = 120,    // (2 s)
    REBUILD_HUD_WAIT = 2,          // frames from letting the hunter go to building the HUD (its conditions updated)
    REBUILD_KNOWN_MAX = 8,
    HUNTER_DATA = 0x13C4,          // the hunter's equipment data
    HUNTER_FIRST_DONE = 4,         // (u8) the quest hunter: its first update (0x29B7D4) has run
    VTABLE_SET_HELD = 0x374,       // the hunter: hold or let go (hunter, on)
    VTABLE_REBUILD = 0x160,        // the hunter: rebuild it from equipment data (hunter, data)
    VTABLE_DELETE = 4,             // an object: destruct and free it (object)
    DATA_WEAPON_TYPE = 0x4D4,      // (u8) in the equipment data
    DATA_STYLE = 0x4D9,            // (u8) 0-5
    DATA_ARTS = 0x240,             // 3 u16 Hunter Art ids, by slot
    DATA_SIZE = 0x560,
    DATA_CONSTRUCT = 0x26E354,     // the equipment data: construct (data)
    DATA_COPY = 0x26E600,          // ...copy (to, from)
    DATA_DESTRUCT = 0x26E50C,      // ...destruct (data)
    FILE_LOADER_LOAD = 0x1529A8,   // sFestaFileLoader: load an archive by kind and numbers (loader, kind, a, b, owner)
    GOT_FILE_LOADER = 0x1838D78,
    LOAD_COM_STYLE = 0x18,         // player\quest\com_m<a>
    LOAD_WEAPON = 0x19,            // player\quest\w<a>
    LOAD_WEAPON_M = 0x1A,          // player\quest\w<a>_m
    LOAD_WEAPON_STYLE = 0x1B,      // player\quest\w<a>_m<b>
    LOAD_SHELL = 0x20,             // shell\pl\w<a>
    WEAPON_TYPE_MAX = 15, STYLE_MAX = 5, STYLE_ALCHEMY = 4,
};

typedef void (*RebuildRecreate)(u32 players, u32 hunter, u32 data);
typedef u32 (*RebuildCreate)(u32 players, u32 index, u32 kind, u32 data);

static ForgeHook g_rebuild_recreate_hook, g_rebuild_create_hook, g_rebuild_cpanels_hook;
static bool g_rebuild_ready;

// The weapon type, Style and Hunter Arts each hunter was built with: the Style menu writes the new Style into the
// hunter's own data before asking for the rebuild, and arts can move in the box after a rebuild
static struct { u32 hunter, type, style; u16 arts[3]; } g_rebuild_known[REBUILD_KNOWN_MAX];
static u32 g_rebuild_known_next;

static int rebuild_known(u32 hunter) {
    for (u32 i = 0; hunter && i < REBUILD_KNOWN_MAX; i++)
        if (g_rebuild_known[i].hunter == hunter) return (int)i;
    return -1;
}

static u32 rebuild_create(u32 players, u32 index, u32 kind, u32 data) {
    u32 hunter = ORIGINAL(RebuildCreate, g_rebuild_create_hook)(players, index, kind, data);
    if (hunter && data) {
        int at = rebuild_known(hunter);
        if (at < 0) {
            at = (int)g_rebuild_known_next;
            g_rebuild_known_next = (g_rebuild_known_next + 1) % REBUILD_KNOWN_MAX;
        }
        g_rebuild_known[at].hunter = hunter;
        g_rebuild_known[at].type = *(u8 *)(data + DATA_WEAPON_TYPE);
        g_rebuild_known[at].style = *(u8 *)(data + DATA_STYLE);
        for (u32 slot = 0; slot < 3; slot++) g_rebuild_known[at].arts[slot] = *(u16 *)(data + DATA_ARTS + 2 * slot);
    }
    return hunter;
}

// Another hunter in the quest: a multiplayer quest
static bool camp_party_quest(void) {
    u32 players = GLOBAL(GOT_PLAYERS), local = local_hunter();
    for (u32 i = 0; players && i < REBUILD_QUEST_SLOTS; i++) {
        u32 hunter = *(u32 *)(players + REBUILD_SLOTS + 4 * i);
        if (hunter && hunter != local) return true;
    }
    return false;
}

static bool camp_style_row_off(void) {
    return !g_rebuild_ready || camp_party_quest();
}

// --- What the rebuilt hunter gets back from the one it replaced ---
// The rebuilt hunter runs its status setup (0x2A4324) without the quest start's part: the HP and stamina of its skills,
// without a meal's or what was used up. Saved from the hunter being replaced, unless that one is itself a rebuilt hunter
// not let go yet (two changes in one visit to the box), whose status is the setup's.
// The conditions: the condition update (0x29EDF4) builds the masks at +0x2840.. every frame from the amounts and timers
// of this block (attack up from +0x2800/+0x2802, defense up from +0x2801 and the timer +0x2804...), copied word by word
// except pointers. The masks themselves (+0x2838..+0x2868, sent to the other players as they are) are always copied:
// with a few condition bits set a mask looks like a pointer, and skipping it now and then lost the Demondrug and
// Armorskin icons (the quest HUD, built again just after, saw no conditions). The Valor gauge (+0x32DC.., read by the Valor gauge part) when the Style stays. The charge of each
// Hunter Art kept, found by its id (a Style change can move an art to another slot).
enum {
    HUNTER_HP_NOW = 0x13D6, HUNTER_HP_MAX = 0x13D8, HUNTER_HP_RED = 0x13DA, HUNTER_HP_TOP = 0x13DE, // (u16)
    HUNTER_STAMINA = 0x13E0, HUNTER_STAMINA_MAX = 0x13E4,                                         // (float)
    HUNTER_CONDITIONS = 0x2770, HUNTER_CONDITIONS_END = 0x2B40,
    HUNTER_MASKS = 0x2838, HUNTER_MASKS_END = 0x2868, // (in the block: condition masks, never pointers)
    HUNTER_VALOR = 0x32DC, HUNTER_VALOR_END = 0x32F8,
    HUNTER_ART_CHARGE = 0x2758,    // (s16 per slot) the art's charge; it is ready when this reaches...
    HUNTER_ART_NEEDED = 0x275E,    // (s16 per slot) ...this (0x2A26C8)
};
static struct {
    u16 hp[4];
    u32 stamina[2];
    u32 conditions[(HUNTER_CONDITIONS_END - HUNTER_CONDITIONS) / 4];
    u8 valor[HUNTER_VALOR_END - HUNTER_VALOR] __attribute__((aligned(4)));
    s16 charge[3];
    u16 arts[3];
    u32 style;
    bool saved;
} g_rebuild_status;
static u32 g_rebuild_release; // the rebuilt hunter to let go

// (this game's heap and module addresses in MHGU Recomp; an object's address is a multiple of 4)
static bool rebuild_pointer(u32 v) { return v >= 0x08000000 && v < 0x28000000 && !(v & 3); }

static void rebuild_save_status(u32 hunter) {
    if (!hunter || hunter == g_rebuild_release) return;
    g_rebuild_status.hp[0] = *(u16 *)(hunter + HUNTER_HP_NOW);
    g_rebuild_status.hp[1] = *(u16 *)(hunter + HUNTER_HP_MAX);
    g_rebuild_status.hp[2] = *(u16 *)(hunter + HUNTER_HP_RED);
    g_rebuild_status.hp[3] = *(u16 *)(hunter + HUNTER_HP_TOP);
    g_rebuild_status.stamina[0] = *(u32 *)(hunter + HUNTER_STAMINA);
    g_rebuild_status.stamina[1] = *(u32 *)(hunter + HUNTER_STAMINA_MAX);
    for (u32 i = 0; i < sizeof g_rebuild_status.conditions / 4; i++)
        g_rebuild_status.conditions[i] = *(u32 *)(hunter + HUNTER_CONDITIONS + 4 * i);
    for (u32 i = 0; i < sizeof g_rebuild_status.valor; i++)
        g_rebuild_status.valor[i] = *(u8 *)(hunter + HUNTER_VALOR + i);
    int known = rebuild_known(hunter);
    g_rebuild_status.style = known >= 0 ? g_rebuild_known[known].style : 0xFF;
    for (u32 slot = 0; slot < 3; slot++) {
        g_rebuild_status.charge[slot] = *(s16 *)(hunter + HUNTER_ART_CHARGE + 2 * slot);
        g_rebuild_status.arts[slot] = known >= 0 ? g_rebuild_known[known].arts[slot] : 0;
    }
    g_rebuild_status.saved = true;
}

static void rebuild_restore_status(u32 hunter) {
    if (!g_rebuild_status.saved) return;
    g_rebuild_status.saved = false;
    *(u16 *)(hunter + HUNTER_HP_NOW) = g_rebuild_status.hp[0];
    *(u16 *)(hunter + HUNTER_HP_MAX) = g_rebuild_status.hp[1];
    *(u16 *)(hunter + HUNTER_HP_RED) = g_rebuild_status.hp[2];
    *(u16 *)(hunter + HUNTER_HP_TOP) = g_rebuild_status.hp[3];
    *(u32 *)(hunter + HUNTER_STAMINA) = g_rebuild_status.stamina[0];
    *(u32 *)(hunter + HUNTER_STAMINA_MAX) = g_rebuild_status.stamina[1];
    for (u32 i = 0; i < sizeof g_rebuild_status.conditions / 4; i++) {
        u32 at = HUNTER_CONDITIONS + 4 * i, *word = (u32 *)(hunter + at), old = g_rebuild_status.conditions[i];
        bool mask = at >= HUNTER_MASKS && at < HUNTER_MASKS_END;
        if (*word != old && (mask || (!rebuild_pointer(old) && !rebuild_pointer(*word)))) *word = old;
    }
    int known = rebuild_known(hunter);
    if (known < 0) return;
    if (g_rebuild_known[known].style == g_rebuild_status.style)
        for (u32 i = 0; i < sizeof g_rebuild_status.valor; i++)
            *(u8 *)(hunter + HUNTER_VALOR + i) = g_rebuild_status.valor[i];
    // (by the arts the rebuilt hunter was built with: the data may already hold arts moved after the rebuild, which
    // rebuild_check_arts rebuilds for next)
    u32 kept = 0;
    for (u32 slot = 0; slot < 3; slot++) {
        u16 art = g_rebuild_known[known].arts[slot];
        for (u32 old = 0; art && old < 3; old++) {
            if (g_rebuild_status.arts[old] != art) continue;
            s16 charge = g_rebuild_status.charge[old], needed = *(s16 *)(hunter + HUNTER_ART_NEEDED + 2 * slot);
            if (needed > 0 && charge > needed) charge = needed;
            *(s16 *)(hunter + HUNTER_ART_CHARGE + 2 * slot) = charge;
            kept++;
            break;
        }
    }
    forge_log(LOG_INFO, "personal-gathering: camp rebuild: HP %u/%u and stamina kept, Valor gauge %s, %u Hunter Arts' charge"
              " kept", g_rebuild_status.hp[0], g_rebuild_status.hp[1],
              g_rebuild_known[known].style == g_rebuild_status.style ? "kept" : "reset", kept);
}

// The Alchemy barrel: the local hunter's quest setup (0x2F7E5C -> 0x19CD8C) fills the quest pouch's fixed slots and,
// for Alchemy, puts the barrel in the last one; nothing takes it out, as the Style never changes in a quest.
#define GOT_POUCH 0x183A828       // the quest pouch
enum {
    POUCH_SLOTS = 0x1A,           // its slots: u16 item, s16 count (0x19B670)
    POUCH_BARREL_SLOT = 49, ITEM_ALCHEMY_BARREL = 0xF6,
};

static void rebuild_drop_barrel(u32 hunter) {
    u32 data = *(u32 *)(hunter + HUNTER_DATA), pouch = GLOBAL(GOT_POUCH);
    if (!data || !pouch || *(u8 *)(data + DATA_STYLE) == STYLE_ALCHEMY) return;
    u16 *slot = (u16 *)(pouch + POUCH_SLOTS + 4 * POUCH_BARREL_SLOT);
    if (slot[0] == ITEM_ALCHEMY_BARREL) slot[0] = slot[1] = 0;
}

// --- The rebuild ---
// A rebuild with another weapon type or Style is held back while sFestaFileLoader loads that weapon type's and Style's
// quest archives (the hunter's command files are in them). Given the hunter's own data (the Style menu's), it runs with
// that data as it is then: the Style menu fits the Hunter Arts to the new Style's slots (0x549FB4) into it after asking
// for the rebuild. Other data (an equipment loadout's, on the stack) is copied. The loader's entries stay until the
// quest ends, which clears the loader.
static struct { u32 players, hunter, frame; bool waiting, own_data; } g_rebuild_defer;
static u32 g_rebuild_data[(DATA_SIZE + 0x20) / 4];
static u32 g_rebuild_frame, g_rebuild_hud_frame;
static bool g_rebuild_hud_pending;

static void rebuild_load(u32 kind, u32 a, u32 b) {
    u32 loader = GLOBAL(GOT_FILE_LOADER);
    if (loader) FN(u32 (*)(u32, u32, u32, u32, u32), FILE_LOADER_LOAD)(loader, kind, a, b, 0);
}

static void rebuild_run(u32 players, u32 hunter, u32 data) {
    u32 slot = REBUILD_QUEST_SLOTS;
    for (u32 i = 0; players && i < REBUILD_QUEST_SLOTS; i++)
        if (*(u32 *)(players + REBUILD_SLOTS + 4 * i) == hunter) slot = i;
    rebuild_save_status(hunter);
    ORIGINAL(RebuildRecreate, g_rebuild_recreate_hook)(players, hunter, data);
    u32 now = slot < REBUILD_QUEST_SLOTS ? *(u32 *)(players + REBUILD_SLOTS + 4 * slot) : 0;
    if (now && now != hunter) g_rebuild_release = now;
}

static void rebuild_recreate(u32 players, u32 hunter, u32 data) {
    u32 old_data = hunter ? *(u32 *)(hunter + HUNTER_DATA) : 0;
    if (!g_rebuild_ready || !hunter || !data || hunter != local_hunter() || !camp_in_quest()) {
        ORIGINAL(RebuildRecreate, g_rebuild_recreate_hook)(players, hunter, data);
        return;
    }
    if (g_rebuild_defer.waiting && hunter == g_rebuild_defer.hunter) {
        // (a newer change while held back: the newest wins)
        g_rebuild_defer.own_data = data == old_data;
        if (!g_rebuild_defer.own_data) FN(void (*)(u32, u32), DATA_COPY)((u32)g_rebuild_data, data);
        return;
    }
    int known = rebuild_known(hunter);
    u32 type = *(u8 *)(data + DATA_WEAPON_TYPE), style = *(u8 *)(data + DATA_STYLE);
    if (!g_rebuild_defer.waiting && known >= 0 && type <= WEAPON_TYPE_MAX && style <= STYLE_MAX &&
        (type != g_rebuild_known[known].type || style != g_rebuild_known[known].style)) {
        if (type != g_rebuild_known[known].type) {
            rebuild_load(LOAD_WEAPON, type, 0);
            rebuild_load(LOAD_WEAPON_M, type, 0);
            rebuild_load(LOAD_SHELL, type, 0);
        }
        rebuild_load(LOAD_WEAPON_STYLE, type, style);
        if (style != g_rebuild_known[known].style) rebuild_load(LOAD_COM_STYLE, style, 0);
        FN(void (*)(u32), DATA_CONSTRUCT)((u32)g_rebuild_data);
        FN(void (*)(u32, u32), DATA_COPY)((u32)g_rebuild_data, data);
        g_rebuild_defer.players = players;
        g_rebuild_defer.hunter = hunter;
        g_rebuild_defer.frame = g_rebuild_frame;
        g_rebuild_defer.own_data = data == old_data;
        g_rebuild_defer.waiting = true;
        forge_log(LOG_INFO, "personal-gathering: camp rebuild: weapon type %u -> %u, Style %u -> %u; loading",
                  g_rebuild_known[known].type, type, g_rebuild_known[known].style, style);
        return;
    }
    rebuild_run(players, hunter, data);
}

static void rebuild_run_deferred(void) {
    if (!g_rebuild_defer.waiting || g_rebuild_frame - g_rebuild_defer.frame < REBUILD_DEFER_FRAMES) return;
    g_rebuild_defer.waiting = false;
    u32 hunter = g_rebuild_defer.hunter;
    if (hunter == local_hunter() && camp_in_quest())
        rebuild_run(g_rebuild_defer.players, hunter,
                    g_rebuild_defer.own_data ? *(u32 *)(hunter + HUNTER_DATA) : (u32)g_rebuild_data);
    FN(void (*)(u32), DATA_DESTRUCT)((u32)g_rebuild_data);
}

static void rebuild_release(void) {
    u32 hunter = g_rebuild_release;
    if (!hunter) return;
    if (hunter != local_hunter() || !camp_in_quest()) {
        g_rebuild_release = 0;
        g_rebuild_status.saved = false;
        return;
    }
    if (g_camp.window || !*(u8 *)(hunter + HUNTER_FIRST_DONE)) return;
    g_rebuild_release = 0;
    (*(void (**)(u32, u32))(*(u32 *)hunter + VTABLE_SET_HELD))(hunter, 0);
    rebuild_restore_status(hunter);
    rebuild_drop_barrel(hunter);
    g_rebuild_hud_pending = true;
    g_rebuild_hud_frame = g_rebuild_frame + REBUILD_HUD_WAIT;
}

// --- The quest HUD ---
// The HUD's parts draw into layouts (cGUI, at part +0x24), one per layout file and shared by the parts of that file:
// the factory (0x65C2E4) reuses a live layout of the same resource (part +4). A part only shows or hides the instances
// it uses, and the layout keeps the state its parts left, so parts rebuilt in a live layout inherit the old ones' (a
// Valor gauge left on screen after leaving Valor). A layout is killed when its last part leaves it (0x544F24) and the
// factory then makes a fresh one. So every part but the camera panel (0x13) and the Hunter Arts panel (0x14) is
// deleted, killing the main layout, and the HUD's setup builds them again, with its step for those two panels skipped
// (rebuild_cpanels). A rebuilt Hunter Arts panel draws nothing; the kept one gets its gauges pointed at the new arts
// (rebuild_arts_panel).
enum {
    HUD_CAMERA_PANEL = 0x13, HUD_ART_PANEL = 0x14, HUD_PARTS_MAX = 32,
    VTABLE_HUD_SETUP = 0x48,       // uUIHud: build its parts for the local hunter (hud)
    HUD_SETUP_CPANELS = 0x665F04,  // ...its setup's step that builds the camera and Hunter Arts panels (hud)
    PART_GUI = 0x24,
    ART_PANEL_VTABLE = 0x1778FD8,  // cUIOCPanelArtL
    ART_PANEL_GAUGES = 0x4C,       // ...its three gauges (+0x4C, +0x50, +0x54), in the order its setup (0x64DA50) gives:
                                   // the slots with an art, then those without
    ART_PANEL_INSTANCE = 0x41,     // ...its layout instance, moved down ART_PANEL_STEP for each slot without an art
    ART_PANEL_STEP = 50,
    ART_GAUGE_VTABLE = 0x1778ED0,  // cUIOCPanelArtGauge
    ART_GAUGE_SET_SLOT = 0x64CC34, // ...show the art of a slot (gauge, slot), from the local hunter
    ART_GAUGE_EMPTY = 0xE5,        // (u8) ...its slot had no art when it was last set
};
static bool g_rebuild_skip_cpanels;

static void rebuild_cpanels(u8 *hud) {
    if (!g_rebuild_skip_cpanels) ORIGINAL(void (*)(u8 *), g_rebuild_cpanels_hook)(hud);
}

static void rebuild_arts_panel(u8 *panel) {
    u32 hunter = local_hunter();
    u32 data = hunter ? *(u32 *)(hunter + HUNTER_DATA) : 0;
    if (!panel || !data || *(u32 *)panel != g_main + ART_PANEL_VTABLE) return;
    const u16 *arts = (const u16 *)(data + DATA_ARTS);
    u32 order[3], with = 0, at, before = 0;
    for (u32 slot = 0; slot < 3; slot++)
        if (arts[slot]) order[with++] = slot;
    at = with;
    for (u32 slot = 0; slot < 3; slot++)
        if (!arts[slot]) order[at++] = slot;
    u8 *gauges[3];
    for (u32 k = 0; k < 3; k++) {
        gauges[k] = *(u8 **)(panel + ART_PANEL_GAUGES + 4 * k);
        if (gauges[k] && *(u32 *)gauges[k] != g_main + ART_GAUGE_VTABLE) gauges[k] = NULL;
        if (gauges[k] && !gauges[k][ART_GAUGE_EMPTY]) before++;
    }
    for (u32 k = 0; k < 3; k++)
        if (gauges[k]) FN(void (*)(u8 *, u32), ART_GAUGE_SET_SLOT)(gauges[k], order[k]);
    u32 gui = *(u32 *)(panel + PART_GUI);
    if (gui && before != with) {
        float y = FN(GetY, GUI_GET_Y)(gui, ART_PANEL_INSTANCE);
        FN(SetY, GUI_SET_Y)(gui, ART_PANEL_INSTANCE, y + (float)(((int)before - (int)with) * ART_PANEL_STEP));
    }
}

static void rebuild_hud(void) {
    if (!g_rebuild_hud_pending || g_camp.window || g_camp_hud_hidden_count ||
        (s32)(g_rebuild_frame - g_rebuild_hud_frame) < 0) return;
    g_rebuild_hud_pending = false;
    u8 *manager = camp_global(CAMP_WINDOW_MANAGER);
    u8 *hud = manager && camp_in_quest() ? *(u8 **)(manager + CAMP_HUD_SLOT) : NULL;
    u32 *parts = hud ? *(u32 **)(hud + WINDOW_CHILDREN) : NULL;
    u32 count = parts ? *(u32 *)(hud + WINDOW_CHILD_COUNT) : 0;
    if (count <= HUD_ART_PANEL || count > HUD_PARTS_MAX) return;
    u32 was_shown = 0;
    for (u32 i = 0; i < count; i++)
        if (parts[i] && ((u8 *)parts[i])[PANEL_SHOWN]) was_shown |= 1u << i;
    u32 camera = parts[HUD_CAMERA_PANEL], arts = parts[HUD_ART_PANEL];
    parts[HUD_CAMERA_PANEL] = parts[HUD_ART_PANEL] = 0;
    for (u32 i = 0; i < count; i++) {
        if (!parts[i]) continue;
        (*(void (**)(u32))(*(u32 *)parts[i] + VTABLE_DELETE))(parts[i]);
        parts[i] = 0;
    }
    g_rebuild_skip_cpanels = true;
    (*(void (**)(u8 *))(*(u32 *)hud + VTABLE_HUD_SETUP))(hud);
    g_rebuild_skip_cpanels = false;
    parts = *(u32 **)(hud + WINDOW_CHILDREN);
    count = *(u32 *)(hud + WINDOW_CHILD_COUNT);
    if (!parts || count <= HUD_ART_PANEL || count > HUD_PARTS_MAX) return;
    for (u32 i = HUD_CAMERA_PANEL; i <= HUD_ART_PANEL; i++) { // (not expected: the setup's step for them was skipped)
        if (!parts[i]) continue;
        (*(void (**)(u32))(*(u32 *)parts[i] + VTABLE_DELETE))(parts[i]);
        parts[i] = 0;
    }
    parts[HUD_CAMERA_PANEL] = camera;
    parts[HUD_ART_PANEL] = arts;
    u32 built = 0;
    for (u32 i = 0; i < count; i++) {
        u8 *part = (u8 *)parts[i];
        if (!part || i == HUD_CAMERA_PANEL || i == HUD_ART_PANEL) continue;
        built++;
        // (a new part of a slot that was shown and is left hidden is shown, as the camp box does)
        if ((was_shown >> i & 1) && !part[PANEL_SHOWN]) FN(void (*)(u8 *), CAMP_PANEL_SHOW)(part);
    }
    rebuild_arts_panel((u8 *)arts);
    forge_log(LOG_INFO, "personal-gathering: camp rebuild: quest HUD built again (%u parts)", built);
}

// The Style menu writes changed Hunter Arts into the equipment data but asks for a rebuild only when the Style changes,
// and the quest hunter keeps the arts it was built with. When the camp box closes and the local hunter's arts differ
// from those it was built with, it is asked to rebuild, as the Style menu does for a Style (once any rebuild the box
// asked for has been let go).
static bool g_rebuild_box_was_open, g_rebuild_arts_check;

static void rebuild_check_arts(void) {
    bool open = g_camp.window != NULL;
    if (g_rebuild_box_was_open && !open) g_rebuild_arts_check = true;
    g_rebuild_box_was_open = open;
    if (!g_rebuild_arts_check || open || g_rebuild_defer.waiting || g_rebuild_release) return;
    g_rebuild_arts_check = false;
    u32 hunter = local_hunter();
    u32 data = hunter ? *(u32 *)(hunter + HUNTER_DATA) : 0;
    int known = rebuild_known(hunter);
    if (!data || known < 0 || camp_party_quest()) return;
    for (u32 slot = 0; slot < 3; slot++) {
        if (*(u16 *)(data + DATA_ARTS + 2 * slot) == g_rebuild_known[known].arts[slot]) continue;
        forge_log(LOG_INFO, "personal-gathering: camp rebuild: Hunter Arts changed");
        (*(void (**)(u32, u32))(*(u32 *)hunter + VTABLE_REBUILD))(hunter, data);
        return;
    }
}

static void update_camp_rebuild(void) {
    g_rebuild_frame++;
    if (!g_rebuild_ready) return;
    if (!camp_in_quest()) {
        g_rebuild_release = 0;
        g_rebuild_hud_pending = g_rebuild_arts_check = g_rebuild_box_was_open = g_rebuild_status.saved = false;
        if (g_rebuild_defer.waiting) {
            g_rebuild_defer.waiting = false;
            FN(void (*)(u32), DATA_DESTRUCT)((u32)g_rebuild_data);
        }
        return;
    }
    rebuild_run_deferred();
    rebuild_release();
    rebuild_hud();
    rebuild_check_arts();
}

// --- In a quest with other hunters ---
// The Style/Hunter Arts row stays disabled (camp_style_row_off), and equipping a weapon of another type, or applying an
// equipment loadout with another weapon type or Style, is refused with the game's "can't" menu sound (the one Send to
// the Item Box plays when the box is full; also the disabled Style row's). Armor and a weapon of the same type change
// as usual: they need no rebuild.
// Every way the box equips onto the hunter ends in one of the equipment data's two setters with their "live" argument
// set, by box index (0x26EAA8, Change Equipment) or by item (0x26E964). They mark the part for the hunter (data +0x50C)
// to check each frame (0x2861F0), which rebuilds it when the weapon's type differs from data +0x4D4; nothing else marks
// it. An equipment loadout is applied by 0x146560, which builds the new data itself and calls recreate.
// Only while the camp box is open: an arena quest also equips the hunter through these setters.
enum {
    EQUIP_BY_INDEX = 0x26EAA8,     // the equipment data: equip the box's item (data, box index, live)
    EQUIP_ITEM = 0x26E964,         // ...equip an item (data, item, box index, live)
    EQUIP_LOADOUT = 0x146560,      // the equipment box: apply an equipment loadout to the local hunter (box, loadout)
    BOX_ITEM = 0x143894,           // the equipment box (GOT_EQUIP_BOX): an item (box, Prowler box, index) -> item
    KIND_WEAPON_TYPE = 0xDAEA4,    // an item kind's weapon type (kind) -> type, NOT_A_WEAPON for armor
    DATA_HUNTER = 0x50C,           // the equipment data: the hunter it is equipped on
    ITEM_KIND = 4,                 // (u16, its low 5 bits) an item's kind
    BOX_ITEMS = 0x1C, BOX_ITEM_SIZE = 0x2C,
    LOADOUT_MAX = 0x27, LOADOUT_SIZE = 0x88,
    LOADOUT_WEAPON = 0x3E076,      // (u16) a loadout's weapon: its box index, NO_INDEX for none (then the armor's)
    LOADOUT_STYLE = 0x3E0CE,       // (u8) its Style
    WEAPON_TYPE_PROWLER = 15, NO_INDEX = 0xFFFF, NOT_A_WEAPON = 0xFF,
};
static ForgeHook g_block_index_hook, g_block_item_hook, g_block_loadout_hook;

// The open camp box of a multiplayer quest, equipping the local hunter's data
static bool camp_block_changes(u32 data) {
    u32 hunter = local_hunter();
    return hunter && data && *(u32 *)(data + DATA_HUNTER) == hunter && g_camp.window &&
           camp_owns_item_box(g_camp.window) && camp_party_quest();
}

static bool camp_other_weapon(u32 data, u32 kind) {
    u32 type = FN(u32 (*)(u32), KIND_WEAPON_TYPE)(kind & 0x1F);
    return type != NOT_A_WEAPON && type != *(u8 *)(data + DATA_WEAPON_TYPE);
}

static void camp_refuse(const char *what) {
    FN(Sound, UI_SOUND)(0, SOUND_FULL); // (the sound for "can't")
    forge_log(LOG_INFO, "personal-gathering: camp box: %s refused in a multiplayer quest", what);
}

static u32 block_equip_by_index(u32 data, u32 index, u32 live) {
    if (live == 1 && index != NO_INDEX && camp_block_changes(data)) {
        u32 box = GLOBAL(GOT_EQUIP_BOX);
        u32 item = box ? FN(u32 (*)(u32, u32, u32), BOX_ITEM)(
                             box, *(u8 *)(data + DATA_WEAPON_TYPE) == WEAPON_TYPE_PROWLER, index) : 0;
        if (item && camp_other_weapon(data, *(u16 *)(item + ITEM_KIND))) {
            camp_refuse("a weapon of another type");
            return 0;
        }
    }
    return ORIGINAL(u32 (*)(u32, u32, u32), g_block_index_hook)(data, index, live);
}

static u32 block_equip_item(u32 data, u32 item, u32 index, u32 live) {
    if (live == 1 && item && camp_block_changes(data) && camp_other_weapon(data, *(u16 *)(item + ITEM_KIND))) {
        camp_refuse("a weapon of another type");
        return 0;
    }
    return ORIGINAL(u32 (*)(u32, u32, u32, u32), g_block_item_hook)(data, item, index, live);
}

static void block_loadout(u32 box, u32 loadout) {
    u32 hunter = local_hunter();
    u32 data = hunter ? *(u32 *)(hunter + HUNTER_DATA) : 0;
    if (box && loadout <= LOADOUT_MAX && camp_block_changes(data)) {
        u32 record = box + loadout * LOADOUT_SIZE, weapon = *(u16 *)(record + LOADOUT_WEAPON);
        bool other = weapon != NO_INDEX &&
                     camp_other_weapon(data, *(u16 *)(box + BOX_ITEMS + weapon * BOX_ITEM_SIZE + ITEM_KIND));
        if (other || *(u8 *)(record + LOADOUT_STYLE) != *(u8 *)(data + DATA_STYLE)) {
            camp_refuse("an equipment loadout with another weapon type or Style");
            return;
        }
    }
    ORIGINAL(void (*)(u32, u32), g_block_loadout_hook)(box, loadout);
}

static void init_camp_rebuild(void) {
    static const u32 expected[][3] = {
        {REBUILD_RECREATE, 0xE92D47F0, 0xE24DDF5A}, {REBUILD_CREATE, 0xE92D47F0, 0xE1A07002},
        {HUD_SETUP_CPANELS, 0xE92D48F0, 0xE24DD078}, {DATA_CONSTRUCT, 0xE92D4010, 0xE1A04000},
        {DATA_COPY, 0xE92D4070, 0xE1A05001}, {DATA_DESTRUCT, 0xE92D4010, 0xE1A04000},
        {FILE_LOADER_LOAD, 0xE92D4FF0, 0xE24DD014}, {ART_GAUGE_SET_SLOT, 0xE92D48F0, 0xE1A04000},
    };
    for (u32 i = 0; i < sizeof expected / sizeof *expected; i++) {
        if (!code_is(expected[i][0], expected[i][1], expected[i][2])) {
            forge_log(LOG_WARN, "personal-gathering: camp rebuild signature differs at %x; weapon type and Style changes"
                      " in the camp stay as in the game", expected[i][0]);
            return;
        }
    }
    g_rebuild_ready = hook(&g_rebuild_create_hook, REBUILD_CREATE, rebuild_create) &&
                      hook(&g_rebuild_recreate_hook, REBUILD_RECREATE, rebuild_recreate) &&
                      hook(&g_rebuild_cpanels_hook, HUD_SETUP_CPANELS, rebuild_cpanels);
    forge_log(g_rebuild_ready ? LOG_INFO : LOG_WARN, "personal-gathering: camp rebuild %s",
              g_rebuild_ready ? "ready" : "hooks failed");
    // Without these, a multiplayer quest's camp box changes weapon types and loadouts as the game does (as before)
    bool blocks = code_is(EQUIP_BY_INDEX, 0xE92D4FF0, 0xE24DD02C) && code_is(EQUIP_ITEM, 0xE92D4BF0, 0xE24DD030) &&
                  code_is(EQUIP_LOADOUT, 0xE92D4FF0, 0xE24DDF6F) && code_is(BOX_ITEM, 0xE92D4BF0, 0xE1A08000) &&
                  code_is(KIND_WEAPON_TYPE, 0xE59F1008, 0xE08F1001) &&
                  hook(&g_block_index_hook, EQUIP_BY_INDEX, block_equip_by_index) &&
                  hook(&g_block_item_hook, EQUIP_ITEM, block_equip_item) &&
                  hook(&g_block_loadout_hook, EQUIP_LOADOUT, block_loadout);
    forge_log(blocks ? LOG_INFO : LOG_WARN, "personal-gathering: camp box multiplayer equipment blocks %s",
              blocks ? "ready" : "unavailable");
}
