#include "surface.h"
#include "string.h"

#define SURF_MAX 8u

static struct ui_surface s_surf[SURF_MAX];

void surface_init(void)
{
    memset(s_surf, 0, sizeof(s_surf));
}

void surface_bind(u32 win_id, u32 w, u32 h)
{
    u32 i;
    struct ui_surface *free_s = NULL;

    for (i = 0; i < SURF_MAX; i++) {
        if (s_surf[i].win_id == win_id && s_surf[i].width != 0) {
            s_surf[i].width = w;
            s_surf[i].height = h;
            return;
        }
        if (s_surf[i].width == 0 && free_s == NULL) {
            free_s = &s_surf[i];
        }
    }
    if (free_s == NULL) {
        return;
    }
    free_s->win_id = win_id;
    free_s->width = w;
    free_s->height = h;
    free_s->dirty = 0;
}

void surface_unbind(u32 win_id)
{
    u32 i;

    for (i = 0; i < SURF_MAX; i++) {
        if (s_surf[i].win_id == win_id) {
            memset(&s_surf[i], 0, sizeof(s_surf[i]));
        }
    }
}

void surface_damage(u32 win_id, u32 x, u32 y, u32 w, u32 h)
{
    u32 i;

    for (i = 0; i < SURF_MAX; i++) {
        if (s_surf[i].win_id == win_id && s_surf[i].width != 0) {
            s_surf[i].damage_x = x;
            s_surf[i].damage_y = y;
            s_surf[i].damage_w = w;
            s_surf[i].damage_h = h;
            s_surf[i].dirty = 1;
            return;
        }
    }
}

int surface_take_damage(u32 win_id, struct ui_surface *out)
{
    u32 i;

    if (out == NULL) {
        return 0;
    }
    for (i = 0; i < SURF_MAX; i++) {
        if (s_surf[i].win_id == win_id && s_surf[i].dirty) {
            *out = s_surf[i];
            s_surf[i].dirty = 0;
            return 1;
        }
    }
    return 0;
}
