#include "game_spec.h"
#include "genesis_runtime.h"
#include "m68k_interp.h"
#include "super_volleyball_video.h"
#include "video/genesis_machine.h"

#include <stdio.h>
#include <stdlib.h>

static int entering_task_dispatcher;

static void widen_sprite_cull(uint32_t pc)
{
    int first, past;
    const int camera_x = glue_peek16(0xff901cu);
    if (!super_volleyball_sprite_bounds(&g_machine.vdp, camera_x, &first, &past))
        return;

    /* The object visibility checks compare the object's origin. Its tiles
     * have signed offsets, so retain a guard band for partially visible actors. */
    const int x = (int)glue_peek16(g_cpu.A[0] + 6u) - camera_x;
    const int sprite_guard = 32;
    if (x < first - sprite_guard || x >= past + sprite_guard)
        return;

    /* 3CDA: BCS skips objects left of the screen. 3D06: BCC skips objects
     * right of it. Leave the original vertical and object checks in place. */
    if (pc == 0x003cdau && x < 0)
        g_cpu.SR &= (uint16_t)~1u;
    if (pc == 0x003d06u && x >= 256)
        g_cpu.SR |= 1u;
    /* The SAT builder separately rejects sprite X words >= $200. The wide
     * host slice can draw those words when a sprite reaches the right margin. */
    const int sprite_x_word = (int16_t)g_cpu.D[3];
    if (pc == 0x000b20u && sprite_x_word >= 512 && sprite_x_word - 128 < past)
        g_cpu.SR |= 8u; /* N != V keeps BGE from branching (V is clear here). */
}

static int title_instruction_hook(uint32_t pc)
{
    if (pc == 0x003cdau || pc == 0x003d06u || pc == 0x000b20u) {
        widen_sprite_cull(pc);
        return 0;
    }
    if (!entering_task_dispatcher || pc != 0x000906u)
        return 0;

    entering_task_dispatcher = 0;
    /*
     * Task switches restore a different task's A7 and jump through its
     * saved return address. Keep the guest PC live across those switches.
     */
    g_cpu.PC = pc;
    while (m68k_interp_step() == M68KI_OK) {
    }
    fprintf(stderr, "Super Volleyball stopped at $%06X (opcode $%04X)\n",
            g_m68ki_bad_pc, g_m68ki_bad_op);
    exit(EXIT_FAILURE);
}

static void title_entry(void)
{
    entering_task_dispatcher = 1;
    recomp_call_addr(0x000206u);
    entering_task_dispatcher = 0;
}
static void title_vblank(void) { recomp_call_addr(0x000694u); }
static void title_hblank(void) { recomp_call_addr(0x00039Eu); }

const GameSpec g_game_spec = {
    .video = &super_volleyball_video,
    .display_name = "Super Volleyball",
    .short_name = "SUPER_VOLLEYBALL",
    .boxart = "logo.png",
    .expected_rom_crc32 = 0x85102799u,
    .expected_rom_size = 262144u,
    .call_entry_point = title_entry,
    .call_vblank = title_vblank,
    .call_hblank = title_hblank,
    .instruction_hook = title_instruction_hook,
};
