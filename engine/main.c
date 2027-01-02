#include "renderer-choice.h"
// Music, pictures and greys on a bare ESP8266. The sound is always 70 ms ahead, so drawing only has to look
// after it now and then: demo_poll() is called from all over the scenes.
#include "audio.h"
#include "board.h"
#if TFT
#include "tft.h"
#if DOUBLE_ART
#include "detail.h"
#endif
#else
#include "grey.h"
#include "oled.h"
#endif
#include "story.h"
#include "sync.h"
#include "sounds.h"
#if MOVIE
#include "movie.h"
#if CACHE_MOVIE
#if FS_MOVIE
int tlfs_boot_movie(uint32_t *work, uint32_t bytes);
#else
int tlfs_boot_movie(void); // read-only preprovisioned cache
#endif
#else
extern const uint32_t movie_pack[], movie_pack_bytes;   // the movie inside, made by studio/export-movie.mjs --c
#endif
#endif

#define NOTES 16u                                       // more than the sound is ahead
static Player player;
static int32_t mix[SIDES][AUDIO_BLOCK];
static Sync notes[NOTES], now;                          // now = the block rendered last
#if FS_MOVIE
// LittleFS only borrows this storage before audio/display start. Clear it
// after unmounting; the renderer then owns exactly the original pixel buffer.
static union { uint32_t work[PICTURE_WORDS]; DemoPixel pixels[W * H]; } boot_picture;
#define px boot_picture.pixels
#else
static DemoPixel px[W * H] __attribute__((aligned(4)));
#endif
static uint32_t rows[16][4], silence = 100, worst_sound, busy_sound;

#define NOTHING 0xFFFFFF00u                             // a row after every song: a dark picture
static uint32_t block;
#if defined(FRAME_PROFILE) || TFT_MONITOR
static uint32_t pa, pd;
#endif
#ifdef FRAME_PROFILE
static uint32_t seq;
#endif                                  // since the show began
static void start(void) { block = 0; player_start(&player, show_song(0), AUDIO_RATE_NUM, AUDIO_RATE_DEN, audio_volume); cues_start(AUDIO_RATE_NUM, AUDIO_RATE_DEN, audio_volume); sync_start(&now); }
#if TLFS_FIELD_RENDERER
#if SERIAL_CONTROL
#include "filter.h"
static uint32_t serial_on, pause_requested, paused, restart_requested;
#if ST_STRIPS
#ifndef ST_FULLSCREEN
#define ST_FULLSCREEN 0
#endif
#ifndef ST_INTERLACE
#define ST_INTERLACE 0
#endif
#ifndef ST_CLASSIC
#define ST_CLASSIC 0
#endif
static unsigned classic_requested=ST_CLASSIC;
static unsigned scan_mode=ST_FULLSCREEN | (ST_INTERLACE<<1);
#elif DOUBLE_ART
#ifndef ILI_INTERLACE
#define ILI_INTERLACE 0
#endif
static unsigned scan_mode=ILI_INTERLACE<<1;
#endif
#if SCENE_STRIPS
static uint32_t strips_enabled = 1, scan_refresh;
#endif
static uint32_t requested_dither = 1;
static uint32_t requested_filter = FILTER_DEFAULT;
static void button(void);
static void controls(void) {
  // Queue sampling changes until the next picture. Drain at most one FIFO per turn.
  for (unsigned i = 0; serial_on && i < 128 && (REG(0x01C) & 255u); ++i) {
    const char key = (char)REG(0x000);
    switch (key) {
#if ST_STRIPS
      case 'c': classic_requested ^= 1; break;
      case 'f': scan_mode ^= 1; break;
#endif
#if SCENE_STRIPS
      case 'i': scan_mode ^= 2; break;
      case 's': strips_enabled ^= 1; break;
#endif
      case 'a': requested_filter ^= FILTER_AA; break;
      case 'b': requested_filter ^= FILTER_LINEAR; break;
      case 'd': requested_dither ^= 1; break;
      case 'n': requested_filter = 0; break;
      case 'p': pause_requested ^= 1; break;
      case 'r': restart_requested = 1; pause_requested = 0; break;
      case '?': break;
      default: continue;
    }
#if SCENE_STRIPS
    if (key=='r') scan_refresh=1;
#if ST_STRIPS
    if (key=='f' || key=='i' || key=='s') classic_requested=0;
#endif
#endif
    print("AA="); print_number(!!(requested_filter & FILTER_AA),1);
    print(" bilinear="); print_number(requested_filter & FILTER_LINEAR,1);
    print(" pause="); print_number(pause_requested,1);
    if (restart_requested) print(" restart");
    print(" dither="); print_number(requested_dither,1);
#if ST_STRIPS
    print(" classic="); print_number(classic_requested,1);
    print(" full="); print_number(classic_requested ? 0 : scan_mode&1,1);
    if (classic_requested) print(" interlace=0 strips=0");
    else
#endif
#if SCENE_STRIPS
    {
      print(" interlace="); print_number(scan_mode>>1,1);
      print(" strips="); print_number(strips_enabled,1);
    }
#endif
    print("\r\n");
  }
}
#endif
#else
#if SERIAL_CONTROL
#include "filter.h"
static uint32_t serial_on, pause_requested, paused, restart_requested;
#if DOUBLE_ART
static uint32_t strips_enabled = 1;
#endif
static uint32_t requested_dither = 1;
static uint32_t requested_filter = FILTER_DEFAULT;
static void button(void);
static void controls(void) {
  // Queue sampling changes until the next picture. Drain at most one FIFO per turn.
  for (unsigned i = 0; serial_on && i < 128 && (REG(0x01C) & 255u); ++i) {
    const char key = (char)REG(0x000);
    switch (key) {
#if DOUBLE_ART
      case 's': strips_enabled ^= 1; break;
#endif
      case 'a': requested_filter ^= FILTER_AA; break;
      case 'b': requested_filter ^= FILTER_LINEAR; break;
      case 'd': requested_dither ^= 1; break;
      case 'n': requested_filter = 0; break;
      case 'p': pause_requested ^= 1; break;
      case 'r': restart_requested = 1; pause_requested = 0; break;
      case '?': break;
      default: continue;
    }
    print("AA="); print_number(!!(requested_filter & FILTER_AA),1);
    print(" bilinear="); print_number(requested_filter & FILTER_LINEAR,1);
    print(" pause="); print_number(pause_requested,1);
    if (restart_requested) print(" restart");
    print(" dither="); print_number(requested_dither,1);
#if DOUBLE_ART
    print(" strips="); print_number(strips_enabled,1);
#endif
    print("\r\n");
  }
}
#endif
#endif
static void sound(uint32_t *out) {                      // a quarter of a block at a time: sixteen voices take a while
  static uint32_t quarter;
  if (!out) return;
  const uint32_t from = cycles();
#if SERIAL_CONTROL
  if (!quarter) {
    if (restart_requested) {
      restart_requested = 0;
      silence = 0;
      start();
    }
    paused = pause_requested;
  }
  if (paused) {
    for (uint32_t i = 0; i < AUDIO_BLOCK / 4u; ++i) mix[0][quarter * (AUDIO_BLOCK / 4u) + i] = 0;
  } else
#endif
  if (silence) {
    for (uint32_t i = 0; i < AUDIO_BLOCK / 4u; ++i) mix[0][quarter * (AUDIO_BLOCK / 4u) + i] = 0;
  } else {
    int32_t (*const to)[AUDIO_BLOCK] = (int32_t (*)[AUDIO_BLOCK])(void *)&mix[0][quarter * (AUDIO_BLOCK / 4u)];
    if (!quarter) {
      const int32_t song = cues_block(block++);
      if (song >= 0) { player_start(&player, show_song((uint32_t)song), AUDIO_RATE_NUM, AUDIO_RATE_DEN, audio_volume); sync_song(); }
    }
    if (song_rests) for (uint32_t i = 0; i < AUDIO_BLOCK / 4u; ++i) to[0][i] = 0;
    else player_render(&player, to, AUDIO_BLOCK / 4u);
    sounds_add(to, AUDIO_BLOCK / 4u);
  }
  if (++quarter == 4u) {
    quarter = 0;
#if SERIAL_CONTROL
    if (!paused) {
#endif
      if (silence) { if (!--silence) start(); else now.row256 = NOTHING; }
      else {
        sync_note(&now, &player);
        if (player.ended && now.ms > DEMO_MS) silence = 200;
      }
#if SERIAL_CONTROL
    }
#endif
    audio_encode(out, mix);
    notes[audio_written() % NOTES] = now;
    audio_commit();
  }
  const uint32_t took = cycles() - from;
#if defined(FRAME_PROFILE) || TFT_MONITOR
  pa += took;
#endif
  busy_sound += took >> 10;
  if (took > worst_sound) worst_sound = took;
}
#if HOT_AUDIO_POLL >= 2
HOT
#endif
void demo_poll(void) {                                  // the panel first; sound has seven blocks of time
#if TFT                                                 // a TFT can wait: it keeps its picture by itself
#if defined(FRAME_PROFILE) || TFT_MONITOR
  const uint32_t t = cycles();
#endif
  tft_poll();
#if defined(FRAME_PROFILE) || TFT_MONITOR
  pd += cycles() - t;
#endif
#if COLOR_ART
  // A filtered picture can outlast a complete button press.
#if SERIAL_CONTROL
  static uint32_t last_button;
  const uint32_t poll_at = cycles();
  if (poll_at - last_button >= 10000u * CPU_MHZ) {
    last_button = poll_at;
    button();
    controls();
    uart_pump();
  }
#endif
  // Only audio_next_buffer refreshes DMA progress. A filtered frame may
  // outlast the queue, so service audio even during a busy transfer.
  sound(audio_next_buffer());
#else
  // Poll DMA even while the display is busy; the queued count is otherwise stale.
  uint32_t *out = audio_next_buffer();
  if (!tft_busy() || audio_written() - audio_played() < 5u) sound(out);
#endif
#else
#ifdef FRAME_PROFILE
  const uint32_t t = cycles();
#endif
  grey_poll();
#ifdef FRAME_PROFILE
  pd += cycles() - t;
#endif
  // Refresh completed descriptors before testing the queue depth. A slow
  // filtered picture can keep the display busy and starve an unpolled ring.
  uint32_t *out = audio_next_buffer();
  if (grey_pause() > SOUND_US || audio_written() - audio_played() < 4u) sound(out);
#endif
}

// notes[] is indexed by committed audio blocks. Do not read an unwritten
// future block if an expensive picture has drained the audio queue.
static Sync picture_sync(uint32_t lead_us) {
  const uint32_t played = audio_played(), written = audio_written();
  const int32_t ahead = (int32_t)(written - played);
  if (ahead <= 0) return now;
  uint32_t lead = (lead_us + 4992u) / 9984u;
  if (lead >= (uint32_t)ahead) lead = (uint32_t)ahead - 1u;
  return notes[(played + lead) % NOTES];
}
static void button(void) {                              // tap: 4, 8 or 16 shades. Hold: the time of a plane, for panels with another clock
  static uint32_t armed, since, down;                   // on a TFT, a tap gives other colours
  const uint32_t pressed = board_button(), at = cycles();
#if TLFS_FIELD_RENDERER
#if TFT
  if (!pressed && down && armed && at - since > 30000u * CPU_MHZ) {
#if SERIAL_CONTROL
    if (at - since >= 800000u * CPU_MHZ) {
      serial_on ^= 1;
      if (serial_on) {
        REG(0x814) = 1u << 7; // GPIO3 as U0RXD, pull-up
        for (unsigned i=0; i<128 && (REG(0x01C)&255u); ++i) (void)REG(0x000);
#if ST_STRIPS
        print("c classic canvas, f fullscreen, i interlace, s native strips\r\n");
#elif DOUBLE_ART
        print("i interlace, s native strips\r\n");
#endif
        print("USB 115200: a AA, b bilinear, d dither, n nearest, p pause/resume, r restart, ? status\r\n");
      } else {
        REG(0x814) = (REG(0x814) & ~0x130u) | 0x10u;
        pause_requested = 0;
        print("Speaker restored\r\n");
      }
    } else
#endif
    {
      tft_set_look(tft_look + 1u);
      print("  colours: "); print(tft_look_names[tft_look]); print("\r\n");
    }
  }
#else
  if (!pressed && down && armed && at - since > 30000u * CPU_MHZ) {
    if (at - since < 600000u * CPU_MHZ) grey_set(grey_bits >= 4u ? 2u : grey_bits + 1u);
    else grey_plane_us = grey_plane_us >= 12900u ? 7984u : grey_plane_us + 500u;
    print("  "); print_number(1u << grey_bits, 1); print(" shades, "); print_number(grey_plane_us, 1); print(" us per plane\r\n");
  }
#endif
#else
#if TFT
  if (!pressed && down && armed && at - since > 30000u * CPU_MHZ) {
#if SERIAL_CONTROL
    if (at - since >= 800000u * CPU_MHZ) {
      serial_on ^= 1;
      if (serial_on) {
        REG(0x814) = 1u << 7; // GPIO3 as U0RXD, pull-up
        for (unsigned i=0; i<128 && (REG(0x01C)&255u); ++i) (void)REG(0x000);
#if DOUBLE_ART
        print("s toggles native strips in nearest mode\r\n");
#endif
        print("USB 115200: a AA, b bilinear, d dither, n nearest, p pause/resume, r restart, ? status\r\n");
      } else {
        REG(0x814) = (REG(0x814) & ~0x130u) | 0x10u;
        pause_requested = 0;
        print("Speaker restored\r\n");
      }
    } else
#endif
    {
      tft_set_look(tft_look + 1u);
      print("  colours: "); print(tft_look_names[tft_look]); print("\r\n");
    }
  }
#else
  if (!pressed && down && armed && at - since > 30000u * CPU_MHZ) {
    if (at - since < 600000u * CPU_MHZ) grey_set(grey_bits >= 4u ? 2u : grey_bits + 1u);
    else grey_plane_us = grey_plane_us >= 12900u ? 7984u : grey_plane_us + 500u;
    print("  "); print_number(1u << grey_bits, 1); print(" shades, "); print_number(grey_plane_us, 1); print(" us per plane\r\n");
  }
#endif
#endif
  if (!pressed) armed = 1;                              // GPIO0 is also the boot pin
  if (pressed != down) { down = pressed; since = at; }
}

#if MOVIE_COPY
void screen_loading(const char *title, const char *name, uint32_t part);
void screen_loading(const char *title, const char *name, uint32_t part) {   // loader/tlfs-device.c asks for it
#if TFT
  tft_loading(title, name, part);
#else
  grey_loading(title, name, part);
#endif
}
#endif

void main_loop(void) {
  board_start();
#if MOVIE
#if CACHE_MOVIE
#if FS_MOVIE
#if MOVIE_COPY                                          // the screen first, so that it can say what is going on
#if TFT
  tft_start();
#else
  const uint32_t panel = grey_start();
#endif
  if (!tlfs_boot_movie(boot_picture.work, sizeof boot_picture.work)) { screen_loading("No show here", "put a folder at /show", 0); for (;;) uart_pump(); }
  screen_loading(0, "", 0);
#else
  if (!tlfs_boot_movie(boot_picture.work, sizeof boot_picture.work)) { for (;;) uart_pump(); }
#endif
  for (uint32_t i=0; i<sizeof boot_picture.work/sizeof boot_picture.work[0]; ++i) boot_picture.work[i]=0;
#else
  if (!tlfs_boot_movie()) { for (;;) uart_pump(); }
#endif
#else
  const uint32_t bad = movie_open(movie_pack, movie_pack_bytes);
  if (bad) { print("The movie cannot be played: "); print(movie_error(bad)); print("\r\n"); for (;;) uart_pump(); }
#endif
  // The package's validated title is word-packed in mapped flash.
  char title[81]; uint32_t i = 0;
  for (; i < 80u; ++i) {
    title[i] = (char)(movie.title[i >> 2] >> ((i & 3u)*8u) & 255u);
    if (!title[i]) break;
  }
  title[i] = 0; print("\r\n\r\n"); print(title);
#else
  print("\r\n\r\n" DEMO_NAME);
#endif
#if TFT
  print(", a demo for ESP8266 and a colour TFT (" TFT_NAME "), no SDK. Sound on GPIO3 (RX).\r\nGPIO0: tap = other colours.\r\n");
#if SERIAL_CONTROL
  print("Hold FLASH 0.8 s and release to switch speaker / USB controls.\r\n");
#endif
#if !MOVIE_COPY
  tft_start();
#endif
  print("TFT: SCK GPIO14 (D5), MOSI GPIO13 (D7), CS GPIO15 (D8), " TFT_PINS "\r\n  colours: ");
  print(tft_look_names[tft_look]); print("\r\n");
#else
  print(", a demo for ESP8266 and SSD1306, no SDK. Sound on GPIO3 (RX).\r\nGPIO0: tap = 4, 8, 16 shades, hold = time per plane.\r\n");
#if !MOVIE_COPY
  const uint32_t panel = grey_start();
#endif
  print(panel == OLED_SPI ? "OLED: SDA GPIO13 (D7), SCL GPIO12 (D6), real greys\r\n"
      : panel == OLED_GPIO ? "OLED: SDA GPIO4 (D2), SCL GPIO5 (D1): too slow for greys, so only dots. Move it to D7 (SDA) and D6 (SCL)!\r\n"
      : "No OLED found\r\n");
#endif
  sync_start(&now);
  now.row256 = NOTHING;
  for (uint32_t i = 0; i < NOTES; ++i) notes[i] = now;
  audio_encode_start();
  audio_start();
#if TLFS_FIELD_RENDERER
#if TFT
  uint32_t shown = 0, gaps = 0, report = cycles(), slowest = 0, longest = 0;
#if SCENE_STRIPS
  uint32_t native_frames=0, compatibility_frames=0;
  unsigned updates=0;
#if ST_STRIPS
  unsigned classic_frames=0;
#endif
#endif
#if TFT_MONITOR
  uint32_t draw_cycles = 0, last_display = pd;
#endif
  for (;;) {                                            // draw the next picture while the last one is on its way
#ifdef FRAME_PROFILE
    const uint32_t frame0 = cycles(), af = pa, df = pd;
#endif
    demo_poll(); uart_pump(); button();
#if SERIAL_CONTROL
    controls();
    filter_mode = requested_filter;
    tft_dither = requested_dither;
#endif
    const uint32_t from = cycles();
#if defined(FRAME_PROFILE) || TFT_MONITOR
    const uint32_t a0 = pa, d0 = pd;
#endif
    Sync s = picture_sync(19968u);                     // existing TFT lookahead, bounded to committed sound
    board_led(DEMO_LED(s));
#if ST_STRIPS
    // Latch once: demo_poll can receive serial commands during drawing.
    if (classic_requested) {
      ++classic_frames;
      demo_picture(px,&s);
      demo_scroller(rows,&s);
#if defined(FRAME_PROFILE) || TFT_MONITOR
      const uint32_t t=cycles(), a=pa, d=pd;
#endif
      tft_st_classic(px,rows);
#if defined(FRAME_PROFILE) || TFT_MONITOR
      pd+=(cycles()-t)-(pa-a)-(pd-d);
#endif
    } else {
      demo_scroller(rows,&s);
#if defined(FRAME_PROFILE) || TFT_MONITOR
      const uint32_t init=cycles(), ia=pa, id=pd;
#endif
      tft_st_begin(scan_mode | strips_enabled<<2 | filter_mode<<3 | tft_dither<<5,scan_refresh,rows);
      scan_refresh=0;
#if defined(FRAME_PROFILE) || TFT_MONITOR
      pd+=(cycles()-init)-(pa-ia)-(pd-id);
#endif
      int planned=strips_enabled && demo_plan(px,&s,tft_masks());
      if (planned) ++native_frames;
      else { ++compatibility_frames; demo_picture(px,&s); }
      for (int y=0;y<STRIP_HEIGHT;y+=strip_span()) {
        if (planned) demo_strip(px,y);
#if defined(FRAME_PROFILE) || TFT_MONITOR
        const uint32_t t=cycles(), a=pa, d=pd;
#endif
        tft_st_strip(px,rows,y,!planned);
#if defined(FRAME_PROFILE) || TFT_MONITOR
        pd+=(cycles()-t)-(pa-a)-(pd-d);
#endif
      }
    }
#elif DOUBLE_ART
    demo_scroller(rows, &s);
    int planned=strips_enabled && demo_plan(px,&s,tft_masks());
    tft_scan_begin(scan_mode | planned<<2 | filter_mode<<3 | tft_dither<<5,scan_refresh || !planned);
    scan_refresh=0;
    if (planned) {
      ++native_frames;
      for (int y = 0; y < STRIP_HEIGHT; y += strip_span()) {
        demo_strip(px, y);
#if defined(FRAME_PROFILE) || TFT_MONITOR
        const uint32_t t = cycles(), a = pa, d = pd;
#endif
        tft_strip(px, rows, y);
#if defined(FRAME_PROFILE) || TFT_MONITOR
        pd += (cycles()-t) - (pa-a) - (pd-d);
#endif
      }
    } else {
    ++compatibility_frames;
    // Freeze the audio timestamp across the 2x2 sample positions.
    for (detail_phase=0; detail_phase<4; ++detail_phase) {
      demo_picture(px, &s);
      if (!(detail_phase & 1)) tft_save_phase(px, detail_phase >> 1);
      else {
#if defined(FRAME_PROFILE) || TFT_MONITOR
        const uint32_t t = cycles(), a = pa, d = pd;
#endif
        tft_show_double(px, rows, detail_phase >> 1);
#if defined(FRAME_PROFILE) || TFT_MONITOR
        pd += (cycles()-t) - (pa-a) - (pd-d);
#endif
      }
    }
    }
#else
#if MOVIE_DOUBLE
    static uint32_t field;                                 // even rows, odd rows, even rows: twice as many pictures, each half of the rows
    const int big = demo_can_double(&s); if (MOVIE_FIELDS) field = field == 1u ? 2u : 1u;
    if (big) {
      demo_scroller(rows, &s);
      for (uint32_t k = 0; k < (field ? 2u : 4u); ++k) {
        demo_double(px, &s, k, field);
#if defined(FRAME_PROFILE) || TFT_MONITOR
        const uint32_t t = cycles(), a = pa, d = pd;
#endif
        if (!k) tft_big_begin(rows, field);
        tft_big_strip(px, k);
#if defined(FRAME_PROFILE) || TFT_MONITOR
        pd += (cycles() - t) - (pa - a) - (pd - d);
#endif
      }
    } else
#endif
    { demo_picture(px, &s); demo_scroller(rows, &s); }
#endif
    const uint32_t took = cycles() - from;
    if (took > longest) { longest = took; slowest = s.ms / 1000u; }
#if defined(FRAME_PROFILE) || TFT_MONITOR
    const uint32_t render = took - (pa - a0) - (pd - d0);
#endif
#if !SCENE_STRIPS
#if defined(FRAME_PROFILE) || TFT_MONITOR
    const uint32_t send0 = cycles(), as = pa, ds = pd;
#endif
#if MOVIE_DOUBLE
    if (!big)
#endif
#if COLOR_ART
    tft_show_rgb888(px, rows);
#else
    tft_show(px, rows);
#endif
#if defined(FRAME_PROFILE) || TFT_MONITOR
    // tft_show waits for the preceding transfer, polling it and feeding sound.
    // Count the remaining blocked/copy/submit time as display, without double-counting.
    pd += (cycles() - send0) - (pa - as) - (pd - ds);
#endif
#endif
#if TFT_MONITOR
    draw_cycles += render;
#endif
#ifdef FRAME_PROFILE
    const uint32_t elapsed = cycles() - frame0;
    if (s.row256 != NOTHING && s.ms <= DEMO_MS) {
      // An uncapped TFT is benchmarked against the same 3-plane OLED budget (33.38675 fps).
      print("FP,"); print_number(seq++, 1); print(","); print_number(s.ms, 1);
      print(","); print_number(render, 1); print(","); print_number(pa - af, 1);
      print(","); print_number(pd - df, 1); print(","); print_number(elapsed, 1);
      print(","); print_number(CPU_MHZ * 29952u, 1); print("\r\n");
    }
#endif
    if (cycles() - report > 2750u * 1000u * CPU_MHZ) {  // half a part of the song
      const uint32_t ms = (cycles() - report) / (1000u * CPU_MHZ);
      print("  "); print_number(now.ms / 1000u, 2); print(" s  pictures "); print_number((tft_shown - shown) * 1000u / ms, 1);
      print("/s, slowest picture "); print_number(longest / CPU_MHZ, 1); print(" us (at "); print_number(slowest, 1);
      print(" s), sound "); print_number(busy_sound / (ms * CPU_MHZ / 100u), 1); print("%, at most "); print_number(worst_sound / CPU_MHZ, 1);
#if TFT_MONITOR
      const uint32_t unit = ms * (1000u * CPU_MHZ / 100u);
      const uint32_t draw = (draw_cycles + unit/2) / unit;
      const uint32_t display = (pd - last_display + unit/2) / unit;
      const uint32_t fps = (tft_shown - shown) * 1000u / ms;
      print(" us, draw CPU "); print_number(draw, 1);
      print("%, TFT CPU "); print_number(display, 1); print("%");
      last_display = pd;
      draw_cycles = 0;
      print(", gaps ");
#else
      print(" us, gaps ");
#endif
      print_number(audio_underruns - gaps, 1);
#if SCENE_STRIPS
      print(", updates/s=");print_number((tft_updates-updates)*1000u/ms,1);
      updates=tft_updates;
      print(", native=");print_number(native_frames,1);
      print(" fallback=");print_number(compatibility_frames,1);
#if ST_STRIPS
      print(" classic_frames=");print_number(classic_frames,1);
#endif
#endif
      print("\r\n");
      shown = tft_shown; gaps = audio_underruns; longest = busy_sound = worst_sound = 0; report = cycles();
#if TFT_MONITOR
      // Account for the HUD and any pending transfer in the next interval.
      const uint32_t hud0 = cycles(), audio0 = pa;
      tft_monitor(fps, draw, display);
      pd = last_display + (cycles() - hud0) - (pa - audio0);
#endif
    }
  }
#else
  uint32_t shown = 0, sent = 0, gaps = 0, late = 0, report = cycles(), slowest = 0, longest = 0;
  for (;;) {
    demo_poll(); uart_pump(); button();
    Planes *next = grey_next();
    if (next) {
      const uint32_t from = cycles();
#if defined(FRAME_PROFILE) && !TFT
      const uint32_t a0=pa, d0=pd;
      static uint32_t ap, dp;
#endif
      Sync s = picture_sync(grey_present_us());        // follow actual full-picture cadence, keep music speed
      board_led(DEMO_LED(s));
      demo_picture(px, &s);
      demo_scroller(rows, &s);
      demo_poll();
      quant_picture(next, px);
      quant_scroller(next, rows);
      grey_commit();
      const uint32_t took = cycles() - from;
#if defined(FRAME_PROFILE) && !TFT
      const uint32_t render = took - (pa-a0) - (pd-d0), audio = pa-ap, display = pd-dp;
      ap=pa; dp=pd;
      if (s.row256 != NOTHING && s.ms <= DEMO_MS) {
        print("FP,"); print_number(seq++,1); print(","); print_number(s.ms,1);
        print(","); print_number(render,1); print(","); print_number(audio,1);
        print(","); print_number(display,1); print(","); print_number(took,1);
        print(","); print_number(CPU_MHZ*29952u,1); print("\r\n");
      }
#endif
      if (took > longest) { longest = took; slowest = s.ms / 1000u; }
    }
    if (cycles() - report > 2750u * 1000u * CPU_MHZ) {  // half a part of the song
      const uint32_t ms = (cycles() - report) / (1000u * CPU_MHZ);
      print("  "); print_number(now.ms / 1000u, 2); print(" s  pictures "); print_number((grey_shown - shown) * 1000u / ms, 1);
      print("/s, planes "); print_number((grey_sent - sent) * 1000u / ms, 1);
      print("/s ("); print_number(grey_late - late, 1); print(" late), slowest picture "); print_number(longest / CPU_MHZ, 1); print(" us (at "); print_number(slowest, 1);
      print(" s), sound "); print_number(busy_sound / (ms * CPU_MHZ / 100u), 1); print("%, at most "); print_number(worst_sound / CPU_MHZ, 1);
      print(" us, gaps "); print_number(audio_underruns - gaps, 1); print("\r\n");
      shown = grey_shown; sent = grey_sent; late = grey_late; gaps = audio_underruns; longest = busy_sound = worst_sound = 0; report = cycles();
    }
  }
#endif
#else
#if TFT
  uint32_t shown = 0, gaps = 0, report = cycles(), slowest = 0, longest = 0;
#if DOUBLE_ART && ILI_FULLSCREEN
  uint32_t native_frames=0, compatibility_frames=0;
#if ILI_STAGE
  unsigned field_parity=0;
#endif
#endif
#if TFT_MONITOR
  uint32_t draw_cycles = 0, last_display = pd;
#endif
  for (;;) {                                            // draw the next picture while the last one is on its way
#ifdef FRAME_PROFILE
    const uint32_t frame0 = cycles(), af = pa, df = pd;
#endif
    demo_poll(); uart_pump(); button();
#if SERIAL_CONTROL
    controls();
    filter_mode = requested_filter;
    tft_dither = requested_dither;
#endif
    const uint32_t from = cycles();
#if defined(FRAME_PROFILE) || TFT_MONITOR
    const uint32_t a0 = pa, d0 = pd;
#endif
    Sync s = notes[(audio_played() + 2u) % NOTES];      // it will be seen a moment from now
    board_led(DEMO_LED(s));
#if DOUBLE_ART
    demo_scroller(rows, &s);
    if (strips_enabled && demo_plan(px, &s, tft_masks())) {
#if ILI_FULLSCREEN
      ++native_frames;
#endif
#if ILI_STAGE
      const int step=INTERLACE?2:1;
      for (int y=field_parity;y<STRIP_HEIGHT;y+=STRIP_ROWS*step) {
        demo_stage_strip(px,y,step);
#else
      for (int y = 0; y < STRIP_HEIGHT; y += STRIP_ROWS) {
        demo_strip(px, y);
#endif
#if defined(FRAME_PROFILE) || TFT_MONITOR
        const uint32_t t = cycles(), a = pa, d = pd;
#endif
#if ILI_STAGE
        tft_stage_strip(px,y,step);
#else
        tft_strip(px, rows, y);
#endif
#if defined(FRAME_PROFILE) || TFT_MONITOR
        pd += (cycles()-t) - (pa-a) - (pd-d);
#endif
      }
    } else {
#if ILI_FULLSCREEN
    ++compatibility_frames;
#endif
    // Freeze the audio timestamp across the 2x2 sample positions.
#if ILI_STAGE && INTERLACE
    const unsigned last_phase=2*field_parity+2;
    for(detail_phase=2*field_parity;detail_phase<last_phase;++detail_phase) {
#else
    for (detail_phase=0; detail_phase<4; ++detail_phase) {
#endif
      demo_picture(px, &s);
      if (!(detail_phase & 1)) tft_save_phase(px, detail_phase >> 1);
      else {
#if defined(FRAME_PROFILE) || TFT_MONITOR
        const uint32_t t = cycles(), a = pa, d = pd;
#endif
        tft_show_double(px, rows, detail_phase >> 1);
#if defined(FRAME_PROFILE) || TFT_MONITOR
        pd += (cycles()-t) - (pa-a) - (pd-d);
#endif
      }
    }
    }
#if ILI_STAGE
#if defined(FRAME_PROFILE) || TFT_MONITOR
    const uint32_t ct=cycles(),ca=pa,cd=pd;
#endif
    tft_stage_caption(rows);
#if defined(FRAME_PROFILE) || TFT_MONITOR
    pd+=(cycles()-ct)-(pa-ca)-(pd-cd);
#endif
    if(INTERLACE)field_parity^=1;
#endif
#else
    demo_picture(px, &s);
    demo_scroller(rows, &s);
#endif
    const uint32_t took = cycles() - from;
    if (took > longest) { longest = took; slowest = s.ms / 1000u; }
#if defined(FRAME_PROFILE) || TFT_MONITOR
    const uint32_t render = took - (pa - a0) - (pd - d0);
#endif
#if !DOUBLE_ART
#if defined(FRAME_PROFILE) || TFT_MONITOR
    const uint32_t send0 = cycles(), as = pa, ds = pd;
#endif
#if COLOR_ART
    tft_show_rgb888(px, rows);
#else
    tft_show(px, rows);
#endif
#if defined(FRAME_PROFILE) || TFT_MONITOR
    // tft_show waits for the preceding transfer, polling it and feeding sound.
    // Count the remaining blocked/copy/submit time as display, without double-counting.
    pd += (cycles() - send0) - (pa - as) - (pd - ds);
#endif
#endif
#if TFT_MONITOR
    draw_cycles += render;
#endif
#ifdef FRAME_PROFILE
    const uint32_t elapsed = cycles() - frame0;
    if (s.row256 != NOTHING && s.ms <= DEMO_MS) {
      // An uncapped TFT is benchmarked against the same 3-plane OLED budget (33.38675 fps).
      print("FP,"); print_number(seq++, 1); print(","); print_number(s.ms, 1);
      print(","); print_number(render, 1); print(","); print_number(pa - af, 1);
      print(","); print_number(pd - df, 1); print(","); print_number(elapsed, 1);
      print(","); print_number(CPU_MHZ * 29952u, 1); print("\r\n");
    }
#endif
    if (cycles() - report > 2750u * 1000u * CPU_MHZ) {  // half a part of the song
      const uint32_t ms = (cycles() - report) / (1000u * CPU_MHZ);
      print("  "); print_number(now.ms / 1000u, 2);
#if ILI_STAGE && INTERLACE
      print(" s  fields ");
#else
      print(" s  pictures ");
#endif
      print_number((tft_shown - shown) * 1000u / ms, 1);
      print("/s, slowest picture "); print_number(longest / CPU_MHZ, 1); print(" us (at "); print_number(slowest, 1);
      print(" s), sound "); print_number(busy_sound / (ms * CPU_MHZ / 100u), 1); print("%, at most "); print_number(worst_sound / CPU_MHZ, 1);
#if TFT_MONITOR
      const uint32_t unit = ms * (1000u * CPU_MHZ / 100u);
      const uint32_t draw = (draw_cycles + unit/2) / unit;
      const uint32_t display = (pd - last_display + unit/2) / unit;
      const uint32_t fps = (tft_shown - shown) * 1000u / ms;
      print(" us, draw CPU "); print_number(draw, 1);
      print("%, TFT CPU "); print_number(display, 1); print("%");
      last_display = pd;
      draw_cycles = 0;
      print(", gaps ");
#else
      print(" us, gaps ");
#endif
      print_number(audio_underruns - gaps, 1);
#if DOUBLE_ART && ILI_FULLSCREEN
      print(", native=");print_number(native_frames,1);
      print(" fallback=");print_number(compatibility_frames,1);
#endif
      print("\r\n");
      shown = tft_shown; gaps = audio_underruns; longest = busy_sound = worst_sound = 0; report = cycles();
#if TFT_MONITOR
      // Account for the HUD and any pending transfer in the next interval.
      const uint32_t hud0 = cycles(), audio0 = pa;
      tft_monitor(fps, draw, display);
      pd = last_display + (cycles() - hud0) - (pa - audio0);
#endif
    }
  }
#else
  uint32_t shown = 0, sent = 0, gaps = 0, late = 0, report = cycles(), slowest = 0, longest = 0;
  for (;;) {
    demo_poll(); uart_pump(); button();
    Planes *next = grey_next();
    if (next) {
      const uint32_t from = cycles();
#if defined(FRAME_PROFILE) && !TFT
      const uint32_t a0=pa, d0=pd;
      static uint32_t ap, dp;
#endif
      Sync s = notes[(audio_played() + 2u) % NOTES];    // it will be seen a moment from now
      board_led(DEMO_LED(s));
      demo_picture(px, &s);
      demo_scroller(rows, &s);
      demo_poll();
      quant_picture(next, px);
      quant_scroller(next, rows);
      grey_commit();
      const uint32_t took = cycles() - from;
#if defined(FRAME_PROFILE) && !TFT
      const uint32_t render = took - (pa-a0) - (pd-d0), audio = pa-ap, display = pd-dp;
      ap=pa; dp=pd;
      if (s.row256 != NOTHING && s.ms <= DEMO_MS) {
        print("FP,"); print_number(seq++,1); print(","); print_number(s.ms,1);
        print(","); print_number(render,1); print(","); print_number(audio,1);
        print(","); print_number(display,1); print(","); print_number(took,1);
        print(","); print_number(CPU_MHZ*grey_plane_us*grey_bits,1); print("\r\n");
      }
#endif
      if (took > longest) { longest = took; slowest = s.ms / 1000u; }
    }
    if (cycles() - report > 2750u * 1000u * CPU_MHZ) {  // half a part of the song
      const uint32_t ms = (cycles() - report) / (1000u * CPU_MHZ);
      print("  "); print_number(now.ms / 1000u, 2); print(" s  pictures "); print_number((grey_shown - shown) * 1000u / ms, 1);
      print("/s, planes "); print_number((grey_sent - sent) * 1000u / ms, 1);
      print("/s ("); print_number(grey_late - late, 1); print(" late), slowest picture "); print_number(longest / CPU_MHZ, 1); print(" us (at "); print_number(slowest, 1);
      print(" s), sound "); print_number(busy_sound / (ms * CPU_MHZ / 100u), 1); print("%, at most "); print_number(worst_sound / CPU_MHZ, 1);
      print(" us, gaps "); print_number(audio_underruns - gaps, 1); print("\r\n");
      shown = grey_shown; sent = grey_sent; late = grey_late; gaps = audio_underruns; longest = busy_sound = worst_sound = 0; report = cycles();
    }
  }
#endif
#endif
}
