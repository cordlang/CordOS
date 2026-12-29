/* Compare span coverage with the original per-pixel distance function. */
#include "../src/presentation/graphics/draw/draw.c"

static u8 opacity[80][96];
static u32 singles;
u32 fb_width(void) { return 96; }
u32 fb_height(void) { return 80; }

static void put(u32 x, u32 y, u8 a)
{
    if (x >= fb_width() || y >= fb_height()) return;
    if (opacity[y][x]) __builtin_trap();
    opacity[y][x] = a;
}

void fb_blend_pixel(u32 x, u32 y, u8 r, u8 g, u8 b, u8 a)
{
    (void)r; (void)g; (void)b;
    ++singles;
    put(x, y, a);
}

void fb_blend_rect(u32 x, u32 y, u32 w, u32 h, u8 r, u8 g, u8 b, u8 a)
{
    (void)r; (void)g; (void)b;
    for (u32 i = y; i < y+h; ++i)
        for (u32 j = x; j < x+w; ++j) put(j, i, a);
}

/* A culled pixel must be completely hidden by the final panel fill. */
static int check_rim(u32 w, u32 h, u32 rad, u32 spread, u32 drop)
{
    u32 x = 5u, y = 2u;
    u32 rw = w + spread*2;
    u32 rr = clamp_rad(rw, h, rad + spread);
    u32 inner = clamp_rad(w-2, h-2, rad ? rad-1 : 0);
    round_spans(x-spread, y+drop, rw, h, rr, THEME_SHADOW, 165, false, true);
    for (u32 row = 0; row < fb_height(); ++row) {
        for (u32 col = 0; col < fb_width(); ++col) {
            u8 before = cover_from_d88(sdf_round_box_88(col, row, x-spread, y+drop, rw, h, rr));
            u8 cover = cover_from_d88(sdf_round_box_88(col, row, x+1, y+1, w-2, h-2, inner));
            if (cover != 255 && opacity[row][col] != before * 165 / 255) return 1;
            opacity[row][col] = 0;
        }
    }
    return 0;
}

int main(void)
{
    for (u32 n = 0; n < 512; ++n) {
        u32 x = n % 17, y = n % 11;
        u32 w = n * 47 % 103, h = n * 13 % 89;
        u32 radius = clamp_rad(w, h, n % 31);
        bool hard = n & 1;
        u8 alpha = (n & 2) ? 255 : 129;
        singles = 0;
        round_fill_ex(x, y, w, h, radius, THEME_GLASS, alpha, hard);
        if (singles > 4 * radius * radius) return 1;
        for (u32 i = 0; i < fb_height(); ++i) {
            for (u32 j = 0; j < fb_width(); ++j) {
                u8 c = 0;
                if (j >= x && j < x+w && i >= y && i < y+h) {
                    c = cover_from_d88(sdf_round_box_88(j,i,x,y,w,h,radius));
                    if (hard) c = c >= 128 ? 255 : 0;
                }
                if (opacity[i][j] != c * alpha / 255) return 2;
                opacity[i][j] = 0;
            }
        }
    }
    for (u32 n = 0; n < 128; ++n) {
        u32 w = 8 + (n * 29) % 103, h = 8 + (n * 13) % 89, rad = n % 32;
        if (check_rim(w,h,rad,0,0) || check_rim(w,h,rad,1,2) ||
            check_rim(w,h,rad,3,4)) return 3;
    }
    return 0;
}
