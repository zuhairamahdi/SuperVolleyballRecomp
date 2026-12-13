#pragma once

#include <stdbool.h>

struct GVDP;
struct GameVideo;

extern const struct GameVideo super_volleyball_video;

bool super_volleyball_sprite_bounds(const struct GVDP *vdp, int camera_x,
                                    int *first, int *past);
