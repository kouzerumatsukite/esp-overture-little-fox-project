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
    static int initialized, w0, h0;
    static uint64_t next_us;
    static FILE *out;
    static uint32_t argb[TFT_MAX_W * TFT_MAX_H];
    static unsigned char rgb[TFT_MAX_W * TFT_MAX_H * 3];
    if (!initialized) {
        initialized = 1;
        const char *path = getenv("TLFS_CAPTURE_PPM");
        if (path && *path) {
            out = fopen(path, "wb");
            if (!out) { perror(path); exit(2); }
        }
    }
    if (!out || total_us() < next_us) return;
    int w = 0, h = 0;
    if (soc_st7735_is_enabled()) soc_st7735_render_argb(argb, &w, &h);
    else if (soc_ssd1306_is_enabled()) soc_ssd1306_render_argb(argb, &w, &h);
    else { fprintf(stderr, "CI capture: no panel\n"); exit(2); }
    if (w <= 0 || h <= 0 || w > TFT_MAX_W || h > TFT_MAX_H) exit(2);
    if (!w0) { w0 = w; h0 = h; }
    if (w != w0 || h != h0) exit(2);
    for (int i = 0; i < w*h; ++i) {
        rgb[i*3] = (unsigned char)(argb[i] >> 16);
        rgb[i*3+1] = (unsigned char)(argb[i] >> 8);
        rgb[i*3+2] = (unsigned char)argb[i];
    }
    while (next_us <= total_us()) {
        if (fprintf(out, "P6\n%d %d\n255\n", w, h) < 0 ||
            fwrite(rgb, 3, (size_t)w*h, out) != (size_t)w*h) {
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
