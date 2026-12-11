// ================================================================== The full item box's camera (issue #12)
//
// The full item box zooms in on the hunter as it opens: its open method (uUIItemBox vtable +0x18, 0x7130B0) starts
// the village script script\facility_camera_motion (rCommonScript 0xE34B in loc\arc\village\common.arc) with a
// FACILITY_TYPE, [ITEM_BOX] (1) in mode 0, the full box, and [MINI_ITEM_BOX] (2) in the other modes. Only [ITEM_BOX]
// has a camera: a close-up of the hunter set for each village (the home box's). Stopping the script ends it, which the
// box's close does. The camp box never zoomed: quests don't load that archive, and their camera (uQuestCamera) isn't
// one the script's camera moves. docs/item-box-camera.md has the rest.
//
// A full box (the mod's at the village boxes, the game's own at home and in the hub) starts the script as
// [MINI_ITEM_BOX] instead, as the village's small box does: no close-up in any of its menus, as at the camp. It is part
// of Full item box (better_box.inc's g_full_box): switched off, the boxes are the game's own, their zoom included.
//
// Moving the camera (box state 4, from the button guide) moves the uVillageCamera the box takes while a camera
// transition runs (+0x1154), and only then: without the close-up it never does. Its button would be in the guide all
// the same (+0xB8 doesn't look at +0x1154), and do nothing, so it is taken out for these boxes.

enum {
    ZOOM_SCRIPT_START = 0x3D7630,    // start a facility camera script (scripts, handle, facility type); first stops
                                     // the handle's script (0x3D71E8)
    ZOOM_CAN_MOVE = 0x72D75C,        // uUIItemBox: whether the camera can be moved now, to +0xB8 (box) (states 1, 3)
    ZOOM_BOX_VTABLE = 0x177DC28,     // uUIItemBox
    ZOOM_GOT_CAMERAS = 0x1838D90,    // sFestaCamera...
    ZOOM_CAMERAS_CURRENT = 0x54,     // ...its current camera
    ZOOM_DTI_VILLAGE_CAMERA = 0x1839268, // (GOT) uVillageCamera's class (DTI)
    ZOOM_GET_DTI = 0x14,             // (vtable) an object's class; a class's id at +4, its parent class at +0x10
    ZOOM_BOX_CAN_MOVE = 0xB8,        // (u8) the camera can be moved: its button is in the guide
    ZOOM_BOX_SCRIPT = 0x114C,        // the script's handle
    ZOOM_ITEM_BOX = 1,
    ZOOM_MINI_ITEM_BOX = 2,
};

typedef u32 (*ZoomScriptStart)(u32 scripts, u32 handle, u32 type);
static ForgeHook g_zoom_script_hook, g_zoom_can_move_hook;
static bool g_zoom_ready;  // (else the Full item box line says part of it is unavailable)
static u8 *g_zoom_box;     // the full box last opened without its close-up (until the next box opens)

// The current camera is a uVillageCamera, the box's own test (only it takes the close-up)
static bool zoom_village_camera(void) {
    u32 cameras = GLOBAL(ZOOM_GOT_CAMERAS);
    u32 camera = cameras ? *(u32 *)(cameras + ZOOM_CAMERAS_CURRENT) : 0;
    if (!camera) return false;
    u32 village = *(u32 *)(*(u32 *)(g_main + ZOOM_DTI_VILLAGE_CAMERA) + 4);
    Is get_class = *(Is *)(*(u32 *)camera + ZOOM_GET_DTI);
    for (u32 dti = get_class(camera); dti; dti = *(u32 *)(dti + 0x10))
        if (*(u32 *)(dti + 4) == village) return true;
    return false;
}

static u32 zoom_script_hook(u32 scripts, u32 handle, u32 type) {
    // (only the item box's open starts [ITEM_BOX] or [MINI_ITEM_BOX]; the two other callers start 3 and 4)
    if (type == ZOOM_ITEM_BOX || type == ZOOM_MINI_ITEM_BOX) {
        u8 *box = (u8 *)(handle - ZOOM_BOX_SCRIPT);
        g_zoom_box = NULL; // (another box opens)
        if (type == ZOOM_ITEM_BOX && g_full_box && *(u32 *)box == g_main + ZOOM_BOX_VTABLE && zoom_village_camera()) {
            g_zoom_box = box;
            type = ZOOM_MINI_ITEM_BOX;
        }
    }
    return ORIGINAL(ZoomScriptStart, g_zoom_script_hook)(scripts, handle, type);
}

static u32 zoom_can_move_hook(u8 *box) {
    u32 can = ORIGINAL(Is, g_zoom_can_move_hook)((u32)box);
    if (box && box == g_zoom_box) box[ZOOM_BOX_CAN_MOVE] = 0, can = 0;
    return can;
}

static void init_box_zoom(void) {
    if (code_is(ZOOM_SCRIPT_START, 0xE92D4070, 0xE24DD028) && code_is(ZOOM_CAN_MOVE, 0xE92D4070, 0xE1A04000)) {
        bool can_move_ok = hook(&g_zoom_can_move_hook, ZOOM_CAN_MOVE, zoom_can_move_hook);
        g_zoom_ready = can_move_ok && hook(&g_zoom_script_hook, ZOOM_SCRIPT_START, zoom_script_hook);
    }
    forge_log(g_zoom_ready ? LOG_INFO : LOG_WARN, "personal-gathering: %s",
              g_zoom_ready ? "full item box camera: no close-up in any menu, as at the camp"
                           : "full item box camera unavailable (box code differs or hooks failed); it zooms in as it opens");
}
