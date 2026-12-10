/*
 * video.c
 * 
 * Video test pattern.
 * 
 * Written & released by Keir Fraser <keir.xen@gmail.com>
 * 
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#include "testkit.h"

/* Test screens also exit on a left mouse (or fire) button press. The
 * button that started the test must be released first (*armed). */
static bool_t clicked(bool_t *armed)
{
    const uint8_t fire = CIAAPRA_FIR0 | CIAAPRA_FIR1;

    if (!(~ciaa->pra & fire))
        *armed = TRUE; /* all buttons released */
    else if (*armed)
        return TRUE; /* new press */
    return FALSE;
}

/* Full-field tests exit on any key or a click. */
static void wait_key_or_click(void)
{
    bool_t armed = FALSE;

    while (!do_exit && (keycode_buffer == 0) && !clicked(&armed))
        continue;
}

static void gradients(void)
{
    uint16_t *p, *cop, wait;
    unsigned int i, j, k;
    uint32_t bpl3;
    bool_t armed = FALSE;

    /* This test has two uses: 
     * (1) It show a colour gradient for each of R, G, B components. 
     *     This will show up any errors that affect a particular component, 
     *     including any bit failures in any of {R,G,B}[3:0]. 
     * (2) Boundary lines are drawn for standard NTSC and PAL playfields. 
     *     These are useful for calibrating the TV or monitor. */

    cop = p = allocmem(16384 /* plenty */);

    /* First line of gradient. */
    wait = 0x4401;

    /* Top border black. */
    *p++ = 0x0180;
    *p++ = 0x0000;

    /* Reduce to 2-plane depth as otherwise copper timings are slowed.  */
    *p++ = 0x0100; /* bplcon0 */
    *p++ = 0xa200; /* hires, 2 planes */

    /* Adjust bitplane 3 start for when we re-enable third bitplane at 
     * bottom of screen. */
    bpl3 = (uint32_t)bpl[2];
    bpl3 += 158 * xres/8;
    *p++ = 0x00e8; /* bpl3pth */
    *p++ = bpl3 >> 16;
    *p++ = 0x00ea; /* bpl3ptl */
    *p++ = bpl3;

    /* Change diwstrt/diwstop for standard PAL display. Repeat the same
     * bitplane line repeatedly at top section of display to achieve the
     * left/right boundary lines. */
    *p++ = 0x008e; *p++ = 0x2c81; /* diwstrt */
    *p++ = 0x0090; *p++ = 0x2cc1; /* diwstop */
    *p++ = 0x0108; *p++ = -(xres/8); /* bpl1mod: same line repeatedly */
    *p++ = 0x010a; *p++ = -(xres/8); /* bpl2mod: same line repeatedly */

    /* Horizontal line at the top of the normal (NTSC or PAL) playfield. */
    *p++ = 0x2c41; *p++ = 0xfffe;
    *p++ = 0x0180; *p++ = 0x0ddd;
    *p++ = 0x2cdd; *p++ = 0xfffe;
    *p++ = 0x0180; *p++ = 0x0000;

    /* Create a vertical gradient of red, green, blue (across screen). 
     * Alternate white/black markers to indicate gradient changes. */
    for (i = 0; i < 16; i++) {
        for (j = 0; j < 10; j++) {
            /* WAIT line */
            *p++ = wait | 0x06;
            *p++ = 0xfffe;
            /* color = black or white */
            *p++ = 0x0180;
            *p++ = (i & 1) ? 0x0000 : 0x0fff;

            /* At our normal playfield start position un-kludge the 
             * bitplane modulos. */
            if (wait == ((diwstrt_v<<8)|1)) {
                *p++ = 0x0108; *p++ = 0; /* bpl1mod */
                *p++ = 0x010a; *p++ = 0; /* bpl2mod */
            }

            for (k = 0; k < 4; k++) {
                /* WAIT horizontal */
                *p++ = wait | (0x50 + k*0x28);
                *p++ = 0xfffe;
                /* color = black or white */
                *p++ = 0x0180;
                *p++ = (i & 1) ? 0x0000 : 0x0fff;
                if (k == 3) break;
                /* color = red, green or blue gradients */
                *p++ = 0x0180;
                *p++ = i << (8 - k*4);
            }

            wait += 1<<8;
        }
    }

    /* WAIT line, then re-enable third bitplane. */
    *p++ = wait | 0x06;
    *p++ = 0xfffe;
    *p++ = 0x0100; /* bplcon0 */
    *p++ = 0xb200; /* hires, 3 planes */

    /* End of our normal playfield: re-kludge the bitplane modulos to 
     * achieve the left/right playfield boundary lines. */
    *p++ = ((diwstrt_v+yres) << 8) | 7; *p++ = 0xfffe;
    *p++ = 0x0100; *p++ = 0x9200; /* bplcon0: 1 bitplane */
    *p++ = 0x0182; *p++ = 0x0ddd; /* color[1]: light grey */
    *p++ = 0x0108; *p++ = -(xres/8); /* bpl1mod: same line repeatedly */

    /* Horizontal line at bottom of normal NTSC playfield.  */
    *p++ = 0xf341; *p++ = 0xfffe;
    *p++ = 0x0180; *p++ = 0x0ddd;
    *p++ = 0xf3dd; *p++ = 0xfffe;
    *p++ = 0x0180; *p++ = 0x0000;

    /* Horizontal line at bottom of normal PAL playfield. */
    *p++ = 0xffdf; *p++ = 0xfffe;
    *p++ = 0x2b41; *p++ = 0xfffe;
    *p++ = 0x0180; *p++ = 0x0ddd;
    *p++ = 0x2bdd; *p++ = 0xfffe;
    *p++ = 0x0180; *p++ = 0x0000;

    /* End of copper list. */
    *p++ = 0xffff; *p++ = 0xfffe;

    copperlist_set(cop);

    print_menu_nav_line();

    /* Left/right boundary lines for a normal (NTSC or PAL) playfield. */
    fill_rect(0, 0, 10, yres, 3);
    fill_rect(xres-10, 0, 10, yres, 3);

    /* All work is done by the copper. Just wait for Esc or a click. */
    while (!do_exit && (keycode_buffer != K_ESC) && !clicked(&armed))
        continue;
}

static void checkerboard(bool_t alternating)
{
    uint32_t *b, pattern;
    uint16_t *p, *cop;
    unsigned int i, j;
    bool_t armed = FALSE;

    /* This test shows a per-pixel black-and-white checkerboard for
     * calibrating video scalers such as OSSC. */

    cop = p = allocmem(16384 /* plenty */);

    /* Black background, B&W checker pattern (colours 02 & 03). */
    *p++ = 0x0180; *p++ = 0x0000;
    *p++ = 0x0184; *p++ = 0x0000;
    *p++ = 0x0186; *p++ = 0x0fff;

    /* Colours back to normal for navigation text. */
    *p++ = 0xe407; *p++ = 0xfffe;
    *p++ = 0x0184; *p++ = 0x0ddd;
    *p++ = 0x0186; *p++ = 0x0ddd;

    /* Plane 2 is filled. Plane 1 alternates (checker pattern). */
    fill_rect(0, 0, xres, yres-11, 2);
    b = (uint32_t *)bpl[0];
    pattern = 0xaaaaaaaa;
    for (i = 0; i < yres-11; i++) {
        pattern = ~pattern;
        for (j = 0; j < xres/32; j++)
            *b++ = pattern;
    }

    /* End of copper list. */
    *p++ = 0xffff; *p++ = 0xfffe;

    copperlist_set(cop);

    /* Wait for exit; alternate checker pattern each frame (if requested). */
    pattern = 0;
    while (!do_exit && (keycode_buffer != K_ESC) && !clicked(&armed)) {
        if (!alternating)
            continue;
        wait_bos();
        cop[3] = pattern;
        cop[5] = pattern = ~pattern;
    }
}

static void uniform(int colour_index)
{
    uint16_t *p, *cop;

    const uint16_t colours[] = {
        0x0000, 0x0fff, 0x0f00, 0x00f0, 0x000f
    };

    /* This test shows full-screen solid colours, for adjusting purity on CRT
     * monitors and spotting dead pixels on LCDs. */

    cop = p = allocmem(16384 /* plenty */);

    /* Turn off all bitplanes, which also hides the pointer sprite. */
    *p++ = 0x0100; *p++ = 0x0200;

    /* Background colour. */
    *p++ = 0x0180;
    *p++ = colours[colour_index];

    /* End of copper list. */
    *p++ = 0xffff; *p++ = 0xfffe;

    copperlist_set(cop);

    /* Any key or mouse click exits. */
    wait_key_or_click();
}

static void grid(bool_t crosshatch)
{
    const int width = 384;
    const int height = 284;
    const int line_size = width / 8;
    const int bitplane_size = line_size * height;
    const int vpitch = 20;
    const int hpitch = vpitch;

    uint16_t *p, *cop;
    uint8_t *bitplane;
    uint16_t y, x;

    /* This test shows full-screen dots or crosshatch, for adjusting
     * convergence and linearity on CRT monitors. */

    bitplane = allocmem(bitplane_size);

    /* Draw the pattern. */
    memset(bitplane, 0, bitplane_size);
    if (crosshatch) {
        for (y = 0; y < height; y++) {
            uint8_t *line = &bitplane[line_size * y];
            for (x = hpitch / 2; x < width; x += hpitch)
                line[x / 8] |= 0x80 >> (x % 8);
        }
        for (y = vpitch / 2; y < height; y += vpitch) {
            memset(&bitplane[line_size * y], 0xff, line_size);
        }
    } else {
        for (y = vpitch / 2; y < height; y += vpitch) {
            uint8_t *line = &bitplane[line_size * y];
            for (x = hpitch / 2; x < width; x += hpitch)
                line[x / 8] |= 0x80 >> (x % 8);
        }
    }

    cop = p = allocmem(16384 /* plenty */);

    /* Disable sprite DMA to hide the pointer sprite. */
    *p++ = 0x0096; *p++ = DMA_SPREN;

    /* Black background, white foreground. */
    *p++ = 0x0180; *p++ = 0x0000;
    *p++ = 0x0182; *p++ = 0x0fff;

    /* Low res, one bitplane. */
    *p++ = 0x0100; *p++ = 0x1200;

    /* Bitplane 1 data. */
    *p++ = 0x00e0; *p++ = ((uint32_t) bitplane) >> 16;
    *p++ = 0x00e2; *p++ = ((uint32_t) bitplane) & 0xffff;

    /* Display window with maximum overscan. */
    *p++ = 0x008e; *p++ = 0x1b51;
    *p++ = 0x0090; *p++ = 0x37d1;

    /* Data fetch start and stop. */
    *p++ = 0x0092; *p++ = 0x0020;
    *p++ = 0x0094; *p++ = 0x00d8;

    /* End of copper list. */
    *p++ = 0xffff; *p++ = 0xfffe;

    copperlist_set(cop);

    /* Any key or mouse click exits. */
    wait_key_or_click();

    /* Reenable sprite DMA. */
    copperlist_default();
    wait_bos();
    cust->dmacon = DMA_SETCLR | DMA_SPREN;
}

/* This test shows full-screen EBU-style colour bars, for adjusting hue and
 * checking colour rendition generally. */
static void ebu_bars(int index)
{
    uint16_t *p, *cop;
    uint16_t y, i;

    const uint16_t ebu_100_0_100_0[] = {
        0x0fff, 0x0ff0, 0x00ff, 0x00f0, 0x0f0f, 0x0f00, 0x000f, 0x0000,
    };
    const uint16_t ebu_100_0_75_0[] = {
        0x0fff, 0x0bb0, 0x00bb, 0x00b0, 0x0b0b, 0x0b00, 0x000b, 0x0000,
    };
    const uint16_t ebu_75_0_75_0[] = {
        0x0bbb, 0x0bb0, 0x00bb, 0x00b0, 0x0b0b, 0x0b00, 0x000b, 0x0000,
    };
    const uint16_t greyscale[] = {
        0x0fff, 0x0ddd, 0x0bbb, 0x0999, 0x0777, 0x0555, 0x0333, 0x0111,
    };
    const uint16_t *colours = NULL;

    switch (index) {
    case 0: colours = ebu_100_0_100_0; break;
    case 1: colours = ebu_100_0_75_0; break;
    case 2: colours = ebu_75_0_75_0; break;
    case 3: colours = greyscale; break;
    }

    cop = p = allocmem(16384 /* plenty */);

    /* Turn off all bitplanes, which also hides the pointer sprite. */
    *p++ = 0x0100; *p++ = 0x0200;

    for (y = 1; y < 313; y++) {
        /* Bar 0 starts immediately after hsync. */
        uint16_t x = 3;

        for (i = 0; i < 8; i++) {
            /* Wait for the next bar and set the colour. */
            *p++ = ((y & 0xff) << 8) | (x << 1) | 1; *p++ = 0xfffe;
            *p++ = 0x0180; *p++ = colours[i];

            /* Space bars 1-7 evenly across a non-overscanned display. */
            if (i == 0)
                x = 26;
            x += 11;

            /* Before y wraps back to 0, wait for the end of the line. */
            if (y == 0xff && i == 7) {
                *p++ = 0xffdf; *p++ = 0xfffe;
            }
        }
    }

    /* End of copper list. */
    *p++ = 0xffff; *p++ = 0xfffe;

    copperlist_set(cop);

    /* Any key or mouse click exits. */
    wait_key_or_click();
}

/* Title strip for the full-screen patterns, in the normal screen font and
 * colours (hires, two bitplanes, ten lines per text line), centred on a
 * 640-pixel line. @sub is an optional second line. */
static uint8_t *title_bitmap(const char *title, const char *sub)
{
    uint16_t rows = sub ? 20 : 10;
    uint8_t *t = allocmem(2 * rows * (640/8));
    uint8_t *t1 = t + rows * (640/8);

    memset(t, 0, 2 * rows * (640/8));
    draw_text(t, t1, 640/8, 320 - 4*strlen(title), 0, title);
    if (sub)
        draw_text(t, t1, 640/8, 320 - 4*strlen(sub), 10, sub);
    return t;
}

/* Copper: show title bitmap @t (@rows lines) from @y0 lines below the top
 * of a standard display. It sets colours 0-3 and the bitplane 1-2 pointers
 * and modulos; the caller must set its own after this. When the title
 * ends, bplcon0 is set to @bplcon0_off and data fetch back to low res. */
static uint16_t *title_copper(uint16_t *p, uint8_t *t, uint16_t y0,
                              uint16_t rows, uint16_t bplcon0_off)
{
    uint32_t a = (uint32_t)t;
    uint16_t v = 0x2c + y0;

    *p++ = 0x0092; *p++ = 0x003c; /* ddfstrt: hires */
    *p++ = 0x0094; *p++ = 0x00d4; /* ddfstop */
    *p++ = 0x0108; *p++ = 0x0000; /* bpl1mod */
    *p++ = 0x010a; *p++ = 0x0000; /* bpl2mod */
    *p++ = 0x00e0; *p++ = a >> 16;
    *p++ = 0x00e2; *p++ = a;
    a += rows * (640/8);
    *p++ = 0x00e4; *p++ = a >> 16;
    *p++ = 0x00e6; *p++ = a;
    *p++ = 0x0180; *p++ = 0x0000; /* background black */
    *p++ = 0x0182; *p++ = 0x0222; /* outline */
    *p++ = 0x0184; *p++ = 0x0ddd; /* text */
    *p++ = 0x0186; *p++ = 0x0ddd;
    *p++ = (v << 8) | 0x07; *p++ = 0xfffe;
    *p++ = 0x0100; *p++ = 0xa200 | (bplcon0_off & 1); /* hires, 2 planes */
    v += rows;
    *p++ = (v << 8) | 0x07; *p++ = 0xfffe;
    *p++ = 0x0100; *p++ = bplcon0_off;
    *p++ = 0x0092; *p++ = 0x0038; /* ddfstrt: low res */
    *p++ = 0x0094; *p++ = 0x00d0; /* ddfstop */
    return p;
}

/* Extra Half-Brite (EHB): low-res, six bitplanes. Colours 32-63 are
 * colours 0-31 at half brightness (each of R, G, B shifted right by one).
 * Each pattern band is followed by the same band with bitplane 6 set, so a
 * Denise without EHB (early A1000), or a fault in bitplane 6 or in the
 * half-brite logic, shows up as a mismatch. A reference band shows the
 * expected half-brite bar colours, set directly in colours 9-16. */
#define EHB_W 320
#define EHB_X0 6 /* white frame (colour 1): x = 6-7 and 312-313 */
enum { EHB_BARS, EHB_REF, EHB_RAMP, EHB_SIDES, EHB_FRAME };
static void ehb_render_band(uint8_t **pl, uint16_t y, uint16_t h,
                            unsigned int type, uint8_t half)
{
    static uint8_t pix[EHB_W];
    uint8_t *q = pix + EHB_X0 + 2, c;
    unsigned int i, j, k;

    memset(pix, 0, sizeof(pix));
    if (type == EHB_FRAME) {
        /* Top or bottom of the frame. */
        memset(pix + EHB_X0, 1, 304 + 4);
    } else if (type == EHB_RAMP) {
        /* 16 steps of 19 pixels: colour 0 (black), then colours 17-31. */
        for (i = 0; i < 16; i++) {
            c = (i ? 16 + i : 0) | half;
            for (j = 0; j < 19; j++)
                *q++ = c;
        }
    } else if (type != EHB_SIDES) {
        /* 8 bars of 38 pixels: colours 1-8 (or 9-16 for reference). */
        for (i = 0; i < 8; i++) {
            c = ((type == EHB_REF) ? 9 + i : 1 + i) | half;
            for (j = 0; j < 38; j++)
                *q++ = c;
        }
    }
    /* Sides of the frame. */
    pix[EHB_X0] = pix[EHB_X0+1] = 1;
    pix[EHB_X0+306] = pix[EHB_X0+307] = 1;

    for (k = 0; k < 6; k++) {
        uint8_t *row = pl[k] + y * (EHB_W/8);
        for (i = 0; i < EHB_W/8; i++) {
            uint8_t b = 0;
            for (j = 0; j < 8; j++)
                b = (b << 1) | ((pix[i*8+j] >> k) & 1);
            row[i] = b;
        }
        for (j = 1; j < h; j++)
            memcpy(row + j * (EHB_W/8), row, EHB_W/8);
    }
}

static void ehb_test(void)
{
    static const uint16_t bars[] = {
        0x0fff, 0x0ff0, 0x00ff, 0x00f0, 0x0f0f, 0x0f00, 0x000f, 0x0888,
    };
    /* Band order: bars, bars at half-brite, expected half-brite bars,
     * then grey/red/green/blue ramps, each followed by its half-brite. */
    static const struct { uint8_t type, half; uint16_t ramp; } band[] = {
        { EHB_BARS, 0, 0 }, { EHB_BARS, 32, 0 }, { EHB_REF, 0, 0 },
        { EHB_RAMP, 0, 0x111 }, { EHB_RAMP, 32, 0 },
        { EHB_RAMP, 0, 0x100 }, { EHB_RAMP, 32, 0 },
        { EHB_RAMP, 0, 0x010 }, { EHB_RAMP, 32, 0 },
        { EHB_RAMP, 0, 0x001 }, { EHB_RAMP, 32, 0 },
    };
    static const char title[] = "Extra Half-Brite (EHB)";
    static const char sub[] = 
        "Row 2 (EHB) must match row 3 (reference), except A1000 Denise (no EHB)";
    bool_t pal = (vbl_hz == 50);
    uint16_t h = pal ? 256 : 200;
    uint16_t bh = pal ? 18 : 14, gap = pal ? 3 : 2, top = pal ? 23 : 22;
    uint16_t *p, *cop, y, v, i, k;
    bool_t wrapped = FALSE;
    uint8_t *pl[6], *t;
    uint32_t a;

    for (i = 0; i < 6; i++) {
        pl[i] = allocmem(h * (EHB_W/8));
        memset(pl[i], 0, h * (EHB_W/8));
    }
    /* White frame tight around all bands; the rows between bands carry
     * the frame sides. */
    ehb_render_band(pl, top, 2, EHB_FRAME, 0);
    for (i = 0, y = top + 2; i < ARRAY_SIZE(band); i++, y += bh + gap) {
        ehb_render_band(pl, y, bh, band[i].type, band[i].half);
        if (i + 1 < ARRAY_SIZE(band))
            ehb_render_band(pl, y + bh, gap, EHB_SIDES, 0);
    }
    ehb_render_band(pl, y - gap, 2, EHB_FRAME, 0);
    t = title_bitmap(title, sub);

    cop = p = allocmem(16384 /* plenty */);

    /* Disable sprite DMA to hide the pointer sprite. */
    *p++ = 0x0096; *p++ = DMA_SPREN;

    /* Standard low-res PAL/NTSC playfield. */
    *p++ = 0x008e; *p++ = 0x2c81; /* diwstrt */
    *p++ = 0x0090; *p++ = pal ? 0x2cc1 : 0xf4c1; /* diwstop */
    *p++ = 0x0100; *p++ = 0x0200; /* bplcon0: no bitplanes yet */
    *p++ = 0x0102; *p++ = 0x0000; /* bplcon1 */
    *p++ = 0x0104; *p++ = 0x0024; /* bplcon2 (AGA: KILLEHB clear) */
    if (chipset_type == CHIPSET_aga) {
        *p++ = 0x0106; *p++ = 0x0c00; /* bplcon3: palette bank 0 */
        *p++ = 0x010c; *p++ = 0x0011; /* bplcon4: no bitplane colour XOR */
        *p++ = 0x01fc; *p++ = 0x0000; /* fmode */
    }

    /* Title, then point the six bitplanes at the first band. */
    p = title_copper(p, t, top - 21, 20, 0x0200);
    for (i = 0; i < 6; i++) {
        a = (uint32_t)(pl[i] + top * (EHB_W/8));
        *p++ = 0x00e0 + i*4; *p++ = a >> 16;
        *p++ = 0x00e2 + i*4; *p++ = a;
    }

    /* Colour 0 black; 1-8 bars; 9-16 bars at half brightness. */
    *p++ = 0x0180; *p++ = 0x0000;
    for (i = 0; i < 8; i++) {
        *p++ = 0x0182 + i*2; *p++ = bars[i];
        *p++ = 0x0192 + i*2; *p++ = (bars[i] >> 1) & 0x777;
    }
    if (chipset_type == CHIPSET_aga) {
        /* AGA halves the 8-bit components: 0xff -> 0x7f, not 0x77. Set the
         * low nibbles of the reference colours to match. Each low nibble
         * is (n&1)<<3 | n>>1 for 4-bit component n. */
        *p++ = 0x0106; *p++ = 0x0e00; /* bplcon3: LOCT */
        for (i = 0; i < 8; i++) {
            uint16_t c = bars[i];
            *p++ = 0x0192 + i*2;
            *p++ = ((c & 0x111) << 3) | ((c >> 1) & 0x777);
        }
        *p++ = 0x0106; *p++ = 0x0c00;
    }

    /* Six bitplanes, low res, from the first band. */
    *p++ = ((0x2c + top) << 8) | 0x07; *p++ = 0xfffe;
    *p++ = 0x0100; *p++ = 0x6200;

    /* Load colours 17-31 with each ramp, in the gap above its band. */
    for (i = 0, y = top + 2; i < ARRAY_SIZE(band); i++, y += bh + gap) {
        if (!band[i].ramp)
            continue;
        v = 0x2c + y - gap;
        if ((v >= 0x100) && !wrapped) {
            *p++ = 0xffdf; *p++ = 0xfffe;
            wrapped = TRUE;
        }
        *p++ = ((v & 0xff) << 8) | 0x07; *p++ = 0xfffe;
        for (k = 1; k < 16; k++) {
            *p++ = 0x01a0 + k*2; *p++ = k * band[i].ramp;
        }
    }

    /* End of copper list. */
    *p++ = 0xffff; *p++ = 0xfffe;

    copperlist_set(cop);

    /* Any key or mouse click exits. */
    wait_key_or_click();

    /* Reenable sprite DMA. */
    copperlist_default();
    wait_bos();
    cust->dmacon = DMA_SETCLR | DMA_SPREN;
}

/* AGA only: 8 bits per component grey, red, green and blue ramps, one
 * pixel per step (01-ff), inside one white frame. Low-res, eight bitplanes.
 * All 256 colours are in use, so: colour 0 is the frame (white inside the
 * frame, black elsewhere), pixels outside the frame use colour 1 (step 01,
 * near black), and step 00 is not shown. The copper reloads all 256
 * colours, high and low nibbles, between bands; those rows show only one
 * bitplane, which leaves the copper free. A stuck or missing low bit shows
 * up as banding or repeated steps. Border blank (bplcon3 BRDRBLNK, with
 * ECSENA set) keeps the overscan border black while colour 0 is white. */
#define AGA_X0 30 /* frame: x = 30-31 and 287-288; steps 01-ff at 32-286 */
static uint16_t aga_ramp_val(uint8_t comp, uint16_t idx, uint16_t lo)
{
    uint16_t n = lo ? (idx & 15) : (idx >> 4);
    return (((comp & 4) ? n << 8 : 0) | ((comp & 2) ? n << 4 : 0)
            | ((comp & 1) ? n : 0));
}

static uint16_t *aga_load_ramp(uint16_t *p, uint8_t comp, uint16_t c0)
{
    uint16_t b, lo, j;

    for (b = 0; b < 8; b++) {
        for (lo = 0; lo < 2; lo++) {
            /* bplcon3: palette bank b; LOCT selects the low nibbles. */
            *p++ = 0x0106; *p++ = (b << 13) | 0x0c20 | (lo << 9);
            for (j = 0; j < 32; j++) {
                *p++ = 0x0180 + j*2;
                *p++ = (b|j) ? aga_ramp_val(comp, b*32+j, lo) : c0;
            }
        }
    }
    *p++ = 0x0106; *p++ = 0x0c20;
    return p;
}

static uint16_t *aga_wait(uint16_t *p, uint16_t y, bool_t *wrapped)
{
    uint16_t v = 0x2c + y;

    if ((v >= 0x100) && !*wrapped) {
        *p++ = 0xffdf; *p++ = 0xfffe;
        *wrapped = TRUE;
    }
    *p++ = ((v & 0xff) << 8) | 0x07; *p++ = 0xfffe;
    return p;
}

static void aga_ramps(void)
{
    static const char title[] = "AGA 8-bit ramps (01-FF)";
    static const uint8_t comp[4] = { 7, 4, 2, 1 }; /* grey, R, G, B */
    bool_t pal = (vbl_hz == 50);
    uint16_t bh = pal ? 48 : 36, gap = 12, top = pal ? 24 : 16;
    uint16_t *p, *cop, y, i, j, k, lo;
    bool_t wrapped = FALSE;
    uint8_t *ramp, *gapl, *frame, *t, c;
    uint32_t a;

    /* Bitmaps, one line each, repeated via negative modulos: the ramp
     * (eight planes), and one plane each for rows between bands (frame
     * sides only) and for the top and bottom of the frame. */
    ramp = allocmem(10 * (EHB_W/8));
    memset(ramp, 0, 10 * (EHB_W/8));
    gapl = ramp + 8 * (EHB_W/8);
    frame = gapl + (EHB_W/8);
    for (j = 0; j < EHB_W; j++) {
        if ((j < AGA_X0) || (j > AGA_X0+258))
            c = 1; /* outside the frame */
        else if ((j < AGA_X0+2) || (j > AGA_X0+256))
            c = 0; /* frame */
        else
            c = j - (AGA_X0+1); /* steps 01-ff */
        for (k = 0; k < 8; k++)
            if ((c >> k) & 1)
                ramp[k * (EHB_W/8) + (j >> 3)] |= 0x80 >> (j & 7);
        if (c != 0)
            gapl[j >> 3] |= 0x80 >> (j & 7);
        if (c == 1 && ((j < AGA_X0) || (j > AGA_X0+258)))
            frame[j >> 3] |= 0x80 >> (j & 7);
    }

    t = title_bitmap(title, NULL);

    cop = p = allocmem(16384 /* plenty */);

    /* Disable sprite DMA to hide the pointer sprite. */
    *p++ = 0x0096; *p++ = DMA_SPREN;

    *p++ = 0x0100; *p++ = 0x0201; /* bplcon0: no bitplanes yet */
    *p++ = 0x008e; *p++ = 0x2c81; /* diwstrt */
    *p++ = 0x0090; *p++ = pal ? 0x2cc1 : 0xf4c1; /* diwstop */
    *p++ = 0x0102; *p++ = 0x0000; /* bplcon1 */
    *p++ = 0x0104; *p++ = 0x0024; /* bplcon2 */
    *p++ = 0x010c; *p++ = 0x0011; /* bplcon4: no bitplane colour XOR */
    *p++ = 0x01fc; *p++ = 0x0000; /* fmode */

    /* First ramp, loaded during vertical blank. */
    p = aga_load_ramp(p, comp[0], 0x0000);

    /* Title (uses colours 0-3), then restore colours 1-3 of the ramp. */
    p = title_copper(p, t, (top - 10) / 2, 10, 0x0201);
    for (lo = 0; lo < 2; lo++) {
        *p++ = 0x0106; *p++ = 0x0c20 | (lo << 9);
        for (j = 1; j < 4; j++) {
            *p++ = 0x0180 + j*2; *p++ = aga_ramp_val(comp[0], j, lo);
        }
    }
    *p++ = 0x0106; *p++ = 0x0c20;
    *p++ = 0x0108; *p++ = -(EHB_W/8); /* bpl1mod: same line repeatedly */
    *p++ = 0x010a; *p++ = -(EHB_W/8); /* bpl2mod */
    for (k = 1; k < 8; k++) {
        a = (uint32_t)(ramp + k * (EHB_W/8));
        *p++ = 0x00e0 + k*4; *p++ = a >> 16;
        *p++ = 0x00e2 + k*4; *p++ = a;
    }

#define BPL1(_b) do {                                   \
        a = (uint32_t)(_b);                             \
        *p++ = 0x00e0; *p++ = a >> 16;                  \
        *p++ = 0x00e2; *p++ = a;                        \
    } while (0)

    /* Top of the frame: colour 0 white from here. */
    y = top;
    p = aga_wait(p, y, &wrapped);
    *p++ = 0x0180; *p++ = 0x0fff;
    BPL1(frame);
    *p++ = 0x0100; *p++ = 0x1201; /* one plane */
    y += 2;

    for (i = 0; i < 4; i++) {
        if (i != 0) {
            /* Between bands: frame sides only; load the next ramp. */
            p = aga_wait(p, y, &wrapped);
            BPL1(gapl);
            *p++ = 0x0100; *p++ = 0x1201;
            p = aga_load_ramp(p, comp[i], 0x0fff);
            y += gap;
        }
        /* Band: eight bitplanes. */
        p = aga_wait(p, y, &wrapped);
        BPL1(ramp);
        *p++ = 0x0100; *p++ = 0x0211; /* bplcon0: 8 planes (BPU3) */
        y += bh;
    }

    /* Bottom of the frame, then colour 0 black again. */
    p = aga_wait(p, y, &wrapped);
    BPL1(frame);
    *p++ = 0x0100; *p++ = 0x1201;
    p = aga_wait(p, y + 2, &wrapped);
    *p++ = 0x0100; *p++ = 0x0201;
    *p++ = 0x0180; *p++ = 0x0000;
#undef BPL1

    /* End of copper list. */
    *p++ = 0xffff; *p++ = 0xfffe;

    copperlist_set(cop);

    /* Any key or mouse click exits. */
    wait_key_or_click();

    /* Reenable sprite DMA. */
    copperlist_default();
    wait_bos();
    cust->dmacon = DMA_SETCLR | DMA_SPREN;
}

static void full_field_tests(void)
{
    char s[80];
    struct char_row r = { .s = s };
    void *alloc_s;
    uint8_t key = 0;

    while (!do_exit) {

        print_menu_nav_line();

        r.x = 5;
        r.y = 0;
        sprintf(s, "-- Full-Field: Uniform & Bars --");
        print_line(&r);

        r.x = 3;
        r.y = 2;
        sprintf(s, "$1 Black$");
        print_line(&r);
        r.y++;
        sprintf(s, "$2 White$");
        print_line(&r);
        r.y++;
        sprintf(s, "$3 Red$");
        print_line(&r);
        r.y++;
        sprintf(s, "$4 Green$");
        print_line(&r);
        r.y++;
        sprintf(s, "$5 Blue$");
        print_line(&r);
        r.y += 2;
        sprintf(s, "$6 EBU 100/0/100/0 Bars (100%% colour)$");
        print_line(&r);
        r.y++;
        sprintf(s, "$7 EBU 100/0/75/0 Bars (75%% colour)$");
        print_line(&r);
        r.y++;
        sprintf(s, "$8 EBU 75/0/75/0 Bars (75%% variant)$");
        print_line(&r);
        r.y++;
        sprintf(s, "$9 Greyscale Bars$");
        print_line(&r);

        do {
            while (!do_exit && !(key = keycode_buffer))
                continue;
            keycode_buffer = 0;
            if (key == K_ESC)
                break;
            key -= K_F1;
        } while (!do_exit && (key >= 9));

        if (do_exit || (key == K_ESC))
            break;

        alloc_s = start_allocheap_arena();
        clear_text_rows(0, 13);
        switch (key) {
        case 0 ... 4:
            uniform(key);
            break;
        case 5 ... 8:
            ebu_bars(key-5);
            break;
        }
        clear_whole_screen();
        keycode_buffer = 0;
        copperlist_default();
        end_allocheap_arena(alloc_s);

    }
}

void videocheck(void)
{
    char s[80];
    struct char_row r = { .s = s };
    void *alloc_s;
    uint8_t key = 0;

    while (!do_exit) {

        print_menu_nav_line();

        r.x = 16;
        r.y = 0;
        sprintf(s, "-- Video --");
        print_line(&r);

        r.x = 3;
        r.y = 1;
        sprintf(s, "$1 RGB gradients & PAL/NTSC extents$");
        print_line(&r);
        r.y++;
        sprintf(s, "$2 Pixel checkerboard (static)$");
        print_line(&r);
        r.y++;
        sprintf(s, "$3 Pixel checkerboard (alternating)$");
        print_line(&r);

        r.y += 2;

        sprintf(s, "Full-field tests:");
        print_line(&r);
        r.y++;
        sprintf(s, "$4 Uniform & Bars$");
        print_line(&r);
        r.y++;
        sprintf(s, "$5 Extra Half-Brite (EHB) bars & ramps$");
        print_line(&r);
        r.y++;
        sprintf(s, (chipset_type == CHIPSET_aga)
                ? "$6 AGA 8-bit ramps$"
                : "F6: AGA 8-bit ramps (AGA chipset only)");
        print_line(&r);
        r.y++;
        sprintf(s, "$7 Dots (convergence)$");
        print_line(&r);
        r.y++;
        sprintf(s, "$8 Crosshatch (linearity)$");
        print_line(&r);

        r.y += 2;
        sprintf(s, "Any key or click exits each test.");
        print_line(&r);

        do {
            while (!do_exit && !(key = keycode_buffer))
                continue;
            keycode_buffer = 0;
            if (key == K_ESC)
                do_exit = 1;
            key -= K_F1;
        } while (!do_exit && ((key >= 8)
                              || ((key == 5)
                                  && (chipset_type != CHIPSET_aga))));

        if (do_exit)
            break;

        alloc_s = start_allocheap_arena();
        clear_text_rows(0, 13);
        switch (key) {
        case 0:
            gradients();
            break;
        case 1:
            checkerboard(FALSE);
            break;
        case 2:
            checkerboard(TRUE);
            break;
        case 3:
            full_field_tests();
            break;
        case 4:
            ehb_test();
            break;
        case 5:
            aga_ramps();
            break;
        case 6:
            grid(FALSE);
            break;
        case 7:
            grid(TRUE);
            break;
        }
        clear_whole_screen();
        keycode_buffer = 0;
        copperlist_default();
        end_allocheap_arena(alloc_s);

    }
}
