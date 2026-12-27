// Exercise every frame, including art that the current story does not use.
// The production renderer is included here so its private samplers stay private.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scenes.c"

void demo_poll(void) {}

static uint8_t got[H*W], want[H*W];

static void check(const char *test, int sheet, int frame) {
  if (memcmp(got, want, sizeof got)) {
    fprintf(stderr, "%s failed at sheet %d, frame %d\n", test, sheet, frame);
    exit(1);
  }
}

static void check_jump(const char *test) {
  check(test, mirror, 11);
  for (size_t i = 0; i < sizeof want; ++i) if (want[i]) return;
  fprintf(stderr, "%s drew an empty fox (mirror %d)\n", test, mirror);
  exit(1);
}

int main(int argc, char **argv) {
  if (argc != 2) return 2;
  // Zero is the default (no local ceiling). Moving the camera down must
  // produce the same image as drawing at the translated origin, also when
  // the entire untransformed sprite lies above row zero.
  for (mirror = 0; mirror < 2; ++mirror) {
    memset(got, 0, sizeof got); memset(want, 0, sizeof want);
    const Art *fox = mirror ? &cutiedot_poses : &kouzy_poses;
    eye_set(256, 0, 46 * 256);
    place(got, fox, 11, 64, 0, 256);
    eye_set(256, 0, 0);
    place(want, fox, 11, 64, 46, 256);
    check_jump("translated jump");
    // The finale uses an anchor at the paws and a smaller scale.
    memset(got, 0, sizeof got); memset(want, 0, sizeof want);
    eye_set(199, 64 * 256, 46 * 256);
    place(got, fox, 11, 0, 0, 256);
    eye_set(199, 64 * 256, 46 * 256 - 48 * 199);
    place(want, fox, 11, 0, 48, 256);
    check_jump("scaled jump");
  }
  eye_set(256, 0, 0); mirror = 0;
  for (int id = 0; id < atoi(argv[1]); ++id) {
    const Art *a = all_arts[id];
    const int w = (int)a->w, h = (int)a->h;
    for (uint32_t frame = 0; frame < a->frames; ++frame) {
      for (int y = -1; y <= h; ++y) {
        const Row row = row_of(a, frame, y);
        for (int x = -1; x <= w; ++x) putchar((int)dot_of(&row, x));
      }
      // Check clipping against the point sampler with a shifted, non-black canvas.
      for (mirror = 0; mirror <= 1; ++mirror) {
        const int left = mirror ? W - w / 2 : -w / 3;
        memset(got, 63, sizeof got); memset(want, 63, sizeof want);
        ceiling = 3;
        blit(got, a, frame, left, -2, 219, 4, W-4);
        for (int y = ceiling; y < H; ++y) {
          const Row row = row_of(a, frame, y+2);
          for (int x = 4; x < W-4; ++x) {
            const int u = x-left;
            const uint32_t c = dot_of(&row, mirror ? w-1-u : u);
            if (c > 15) dab(&want[y*W+x], c, 219);
          }
        }
        check("blit", id, frame);
      }
    }
    mirror = ceiling = 0;
    for (int start = -1; start <= 1; ++start) {
      const int scroll = start*w - 8;
      memset(got, 87, sizeof got); memset(want, 87, sizeof want);
      strip(got, a, scroll, -1, 200, scroll+5, scroll+W-3);
      for (int y = 0; y < H; ++y) {
        const Row row = row_of(a, 0, y+1);
        for (int x = 5; x < W-3; ++x) {
          const uint32_t c = dot_of(&row, ((scroll+x)%w+w)%w);
          if (c > 15) dab(&want[y*W+x], c, 200);
        }
      }
      check("strip", id, 0);
    }
  }
  return ferror(stdout) ? 1 : 0;
}
