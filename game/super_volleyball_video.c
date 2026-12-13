#include "game_video.h"
#include "super_volleyball_video.h"
#include "video/genesis_dac.h"
#include "video/genesis_vdp.h"

#include <stdbool.h>

enum {
    WIDE_WIDTH = 398,            /* round(224 * 16 / 9), with symmetric margins */
    H32_SCREEN_SAMPLES = 256,
    COURT_MARGIN_SAMPLES = (WIDE_WIDTH - H32_SCREEN_SAMPLES) / 2,
    SCOREBOARD_HEIGHT = 40,
    ARENA_MAP_COLUMNS = 128,
    ARENA_MAP_ROWS = 32,
    ARENA_LEFT = 256,
    ARENA_RIGHT = ARENA_MAP_COLUMNS * 8,
};

static int widescreen;

static int configure(const char *mode)
{
    if (!strcmp(mode, "off")) {
        widescreen = 0;
        return 1;
    }
    if (!strcmp(mode, "16:9") || !strcmp(mode, "fit")) {
        widescreen = 1;
        return 1;
    }
    return 0;
}

static int enabled(void)
{
    return widescreen;
}

static int width(int drawable_width, int drawable_height, int native_width, int native_height)
{
    (void)drawable_width;
    (void)drawable_height;
    (void)native_width;
    (void)native_height;
    return WIDE_WIDTH;
}

static int capture_native(const GVDP *vdp)
{
    (void)vdp;
    return 1;
}

static bool court_active(const GVDP *vdp)
{
    /* The court uses the 128-column shared plane map, with Plane B's
     * vertical origin at $118. The boot, menus and team screens use other
     * scroll origins. Keep the original scoreboard area centered. */
    return gvdp_screen_width(vdp) == H32_SCREEN_SAMPLES
        && gvdp_display_enabled(vdp) && !gvdp_interlace_double(vdp)
        && (vdp->reg[11] & 7) == 0
        && (vdp->reg[2] & 0x38) == 0 && (vdp->reg[4] & 7) == 0
        && (vdp->reg[16] & 0x33) == 3 && (vdp->vsram[1] & 0x3ff) == 0x118;
}

static int court_left_margin(int native_left)
{
    /* The first 32 tile columns are reserved for the fixed foreground.
     * At an arena edge, put the extra view on the side with arena tiles. */
    if (native_left < ARENA_LEFT || native_left + H32_SCREEN_SAMPLES > ARENA_RIGHT)
        return -1;
    if (native_left - COURT_MARGIN_SAMPLES < ARENA_LEFT)
        return native_left - ARENA_LEFT;
    if (native_left - COURT_MARGIN_SAMPLES + WIDE_WIDTH > ARENA_RIGHT)
        return native_left + WIDE_WIDTH - ARENA_RIGHT;
    return COURT_MARGIN_SAMPLES;
}

bool super_volleyball_sprite_bounds(const GVDP *vdp, int camera_x, int *first, int *past)
{
    if (!widescreen || !court_active(vdp))
        return false;

    /* The cartridge's camera starts at the arena's first world column. */
    const int left = court_left_margin(ARENA_LEFT + camera_x);
    if (left < 0)
        return false;
    *first = -left;
    *past = WIDE_WIDTH - left;
    return true;
}

static uint32_t margin_color(const GVDP *vdp, uint8_t index)
{
    if (index >= GVDP_TOTAL_PALETTE)
        return 0xff000000u;
    return genesis_dac_cram_to_argb(vdp->cram[index % GVDP_CRAM_ENTRIES],
                                   index / GVDP_CRAM_ENTRIES);
}

static bool arena_margin_tile(void *context, unsigned plane, int screen_x, int screen_y,
                              int plane_x, int plane_y, uint16_t *tile)
{
    (void)screen_x;
    (void)screen_y;
    /* Plane A is fixed to the screen and shares VRAM with the arena map.
     * Beyond the native view its coordinates alias unrelated arena tiles. */
    if (plane != 1)
        return false;

    const GVDP *vdp = context;
    /* The VDP supplies coordinates with the live Plane B scroll applied.
     * court_active() already checks the map base and geometry. */
    const unsigned column = ((unsigned)plane_x & (ARENA_MAP_COLUMNS * 8 - 1)) / 8;
    const unsigned row = ((unsigned)plane_y & (ARENA_MAP_ROWS * 8 - 1)) / 8;
    const unsigned address = 2 * (row * ARENA_MAP_COLUMNS + column);
    *tile = (uint16_t)((vdp->vram[address] << 8) | vdp->vram[address + 1]);
    return true;
}

static void draw_row(const GVDP *vdp, int line, int native_width, uint32_t *out, int output_width,
                     GameVideoNativeRow native_row, void *native_context,
                     const GVDPRasterRow *native_raster)
{
    int left = -1;
    if (line >= SCOREBOARD_HEIGHT && native_width == H32_SCREEN_SAMPLES && court_active(vdp)) {
        const unsigned table = (vdp->reg[13] & 63) << 10;
        const int scroll = (vdp->vram[table + 2] << 8) | vdp->vram[table + 3];
        left = court_left_margin((-scroll) & (ARENA_RIGHT - 1));
    }
    GVDPRasterRow slice;
    uint8_t indices[GVDP_MAX_WIDTH];
    GVDP *live_vdp = (GVDP *)vdp;
    const GVDPExpandedView view = {
        .tiles = arena_margin_tile,
        .tile_user = live_vdp,
    };
    /* Keep the same sprite evaluation across the full panorama. The slice
     * leaves guest sprite flags from the native pass intact. */
    const bool expanded = left >= 0 && native_raster
        && native_raster->width == H32_SCREEN_SAMPLES && !native_raster->private_planes
        && gvdp_capture_scanline_slice(live_vdp, line, &slice,
                                      -left, WIDE_WIDTH, &view);

    if (expanded) {
        /* Keep menus and other Plane A graphics centered while the arena
         * and sprites move together when the wide camera reaches either edge. */
        memset(slice.plane_a, 0, WIDE_WIDTH);
        memcpy(slice.plane_a + COURT_MARGIN_SAMPLES, native_raster->plane_a, H32_SCREEN_SAMPLES);
        gvdp_compose_captured(&slice, indices);

        /* Each VDP sample occupies one pixel of the widescreen canvas. */
        for (int x = 0; x < output_width; ++x)
            out[x] = margin_color(vdp, indices[x]);
    } else {
        const uint32_t *original = native_row(native_context);
        const int margin = (output_width - native_width) / 2;
        for (int x = 0; x < output_width; ++x)
            out[x] = 0xff000000u;
        memcpy(out + margin, original, (size_t)native_width * sizeof *out);
    }
}

const GameVideo super_volleyball_video = {
    .configure = configure,
    .enabled = enabled,
    .width = width,
    .raster_enabled = capture_native,
    .scanline_presented = draw_row,
};
