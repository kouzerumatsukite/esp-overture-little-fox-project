#!/usr/bin/env python3
"""CI-local recording patch for pinned espemu. Sample virtual panel in virtual time."""
import pathlib, sys
root = pathlib.Path(sys.argv[1])
p = root / "src/main.c"
s = p.read_text()
anchor = "static uint32_t emu_ipf;\nvoid host_service(void)\n{"
assert s.count(anchor) == 1
s = s.replace(anchor, r'''#ifndef __EMSCRIPTEN__
static void ci_capture_panel(void) {
    static int initialized, w0, h0, oled;
    static uint64_t next_us;
    static FILE *out;
    static uint32_t argb[TFT_MAX_W * TFT_MAX_H];
    static unsigned char rgb[TFT_MAX_W * TFT_MAX_H * 3];
    if (!initialized) {
        initialized = 1;
        const char *path = getenv("TLFS_CAPTURE_PPM");
        if (path && *path) {
            // espemu always enables its virtual TFT, even for an OLED run.
            // Select the actual requested output, not the first enabled panel.
            oled = ssd1306_out_path != NULL;
            if (oled == (st7735_out_path != NULL)) {
                fprintf(stderr, "CI capture requires exactly one panel output\n"); exit(2);
            }
            w0 = oled ? ssd1306_w : st7735_h;
            h0 = oled ? ssd1306_h : st7735_w;
            if (w0 <= 0 || h0 <= 0 || w0 > TFT_MAX_W || h0 > TFT_MAX_H) exit(2);
            fprintf(stderr, "CI capture: %s %dx%d\n", oled ? "OLED" : "TFT", w0, h0);
            out = fopen(path, "wb");
            if (!out) { perror(path); exit(2); }
        }
    }
    if (!out || total_us() < next_us) return;
    int w = 0, h = 0;
    if (oled) soc_ssd1306_render_argb(argb, &w, &h);
    else soc_st7735_render_argb(argb, &w, &h);
    if (w <= 0 || h <= 0 || w > TFT_MAX_W || h > TFT_MAX_H) {
        fprintf(stderr, "CI capture: invalid panel %dx%d\n", w, h); exit(2);
    }
    // TFT firmware sets MADCTL.MV during initialization. The model's view
    // changes from portrait to landscape. Keep a fixed landscape video;
    // letterbox any temporary portrait view without distorting the picture.
    int dw = w0, dh = h0;
    if ((uint64_t)w * h0 > (uint64_t)h * w0) dh = h*w0/w;
    else dw = w*h0/h;
    memset(rgb, 0, (size_t)w0*h0*3);
    for (int y = 0; y < dh; ++y) for (int x = 0; x < dw; ++x) {
        uint32_t px = argb[(y*h/dh)*w+x*w/dw];
        int i = ((y+(h0-dh)/2)*w0+x+(w0-dw)/2)*3;
        rgb[i] = (unsigned char)(px >> 16);
        rgb[i+1] = (unsigned char)(px >> 8);
        rgb[i+2] = (unsigned char)px;
    }
    while (next_us <= total_us()) {
        if (fprintf(out, "P6\n%d %d\n255\n", w0, h0) < 0 ||
            fwrite(rgb, 3, (size_t)w0*h0, out) != (size_t)w0*h0) {
            perror("CI capture"); exit(2);
        }
        next_us += 40000;
    }
}
#endif
static uint32_t emu_ipf;
void host_service(void)
{
#ifndef __EMSCRIPTEN__
    ci_capture_panel();
#endif''')
p.write_text(s)
p = root / "src/components/i2s_slc.c"
s = p.read_text()
anchor = "        if (out_file) fwrite(&w, 4, 1, out_file);"
assert s.count(anchor) == 1
s = s.replace(anchor, r'''        if (out_file) {
            if (I2S_STATS.tx_words == 1)
                fprintf(stderr, "TLFS_I2S_START_US=%llu\n",
                        (unsigned long long)((when >= E.tick_first ? when-E.tick_first : 0)/160));
            fwrite(&w, 4, 1, out_file);
        }''')
p.write_text(s)
