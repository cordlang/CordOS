#include "../src/presentation/views/login/login.c"

static u32 width, height;
u32 fb_width(void) { return width; }
u32 fb_height(void) { return height; }

int main(void)
{
    struct login_geom g;
    for (height = 400; height <= 2160; height += 8) {
        width = height * 8 / 5;
        login_layout(&g);
        if (g.pass_y + g.pass_h > g.power_y || g.power_y + LOGIN_POWER > height ||
            g.pass_x + g.pass_w > width || g.pass_h < FONT_HEIGHT ||
            g.go_x + LOGIN_GO > g.pass_x + g.pass_w ||
            g.go_y + LOGIN_GO > g.pass_y + g.pass_h ||
            g.clock_y + FONT_TITLE_H > g.logo_y) return 1;
    }
    return 0;
}
