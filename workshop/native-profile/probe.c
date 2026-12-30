// Host-only observer. No framebuffer: validate each transaction in wire order.
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "tft.h"
#include "scanline.h"

volatile uint32_t test_registers[0x1000/4];
uint32_t cycles(void) {
    static uint32_t tick;
    return tick += 997;
}

static uint64_t cpu(void) {
    struct timespec ts;
    assert(clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts) == 0);
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

// Serialize transactions on a virtual 40 MHz bus. Only CPU time since
// the last event can overlap an outstanding transfer.
static uint64_t last_cpu, now, busy_until, wire, last_poll, max_gap;
static unsigned polls, packets, overhead, pixel_bytes, stamp, stride, first;
static int active;

static void advance(void) {
    uint64_t t = cpu();
    now += t - last_cpu;
    last_cpu = t;
}

static void service(void) {
    advance();
    if (now - last_poll > max_gap) max_gap = now - last_poll;
    last_poll = now;
}

void demo_poll(void) {
    if (active) {
        service();
        ++polls;
    }
    tft_poll();
}

// Unique row/column signatures including horizontal changes across byte boundaries.
static unsigned color(unsigned x, unsigned y, unsigned tick) {
    return (x * 257u + y * 123u + tick * 17u) & 65535u;
}

enum phase { COLUMN, WIDTH, PAGE, HEIGHT, WRITE, PAYLOAD, DONE };
static enum phase phase;
static unsigned row;

void tft_wire(const uint8_t *b, uint32_t n, uint32_t data) {
    if (!active) return; // startup clear
    advance();
    if (now < busy_until) now = busy_until;
    busy_until = now + n * 200u;
    wire += n * 200u;
    ++packets;
    if (phase != PAYLOAD) overhead += n;
    switch (phase) {
    case COLUMN:
    case PAGE:
    case WRITE:
        assert(!data && n == 1);
        assert(b[0] == (phase == COLUMN ? 0x2a : phase == PAGE ? 0x2b : 0x2c));
        phase++;
        break;
    case WIDTH:
    case HEIGHT: {
        unsigned lo = phase == WIDTH ? 0 : row;
        unsigned hi = phase == WIDTH ? 319 : stride == 1 ? 239 : row;
        assert(data && n == 4);
        assert(b[0] * 256u + b[1] == lo && b[2] * 256u + b[3] == hi);
        phase++;
        break;
    }
    case PAYLOAD:
        assert(data && n == 64);
        for (unsigned i = 0; i < n; i += 2) {
            unsigned x = pixel_bytes / 2 % 320;
            assert(b[i] * 256u + b[i+1] == color(x, row, stamp));
            pixel_bytes += 2;
            if (x == 319) {
                row += stride;
                if (row >= 240) phase = DONE;
                else if (stride == 2) phase = PAGE;
            }
        }
        break;
    case DONE:
        assert(0 && "traffic after final pixel");
    }
}

static void picture(unsigned step, unsigned parity, unsigned tick, unsigned expected) {
    ScanLine line = {0};
    active = 1;
    first = row = parity;
    stride = step;
    phase = COLUMN;
    polls = packets = overhead = pixel_bytes = 0;
    wire = max_gap = 0;
    uint64_t start = last_poll = now;
    uint64_t begin = last_cpu = cpu();
    stamp = tick;
    unsigned shown = tft_shown;
#ifdef WITH_FIELDS
    unsigned fields = tft_fields, pairs = tft_pairs;
    if (step == 2) {
        assert(tft_field_begin(first, tick, &stamp));
    } else
#endif
    {
        assert(tft_native_begin());
    }
    assert(stamp == expected && stamp <= tick);
    uint64_t render = 0;
    for (unsigned y = first; y < 240; y += step) {
        uint64_t t = cpu();
        for (unsigned x = 0; x < 320; ++x)
            scan_put(&line, x, color(x, y, expected));
        render += cpu() - t;
#ifdef WITH_FIELDS
        if (step == 2) {
            assert(tft_field_row(line.pair, y));
            assert(tft_fields == fields && tft_pairs == pairs);
        } else
#endif
        {
            assert(tft_native_strip(line.pair, y, 1));
        }
        memset(&line, 0, sizeof line);
    }
    assert(tft_shown == shown);
#ifdef WITH_FIELDS
    if (step == 2) {
        assert(tft_field_end());
        assert(tft_fields == fields + 1 && tft_pairs == pairs + (fields % 2));
    } else
#endif
    {
        assert(tft_native_end() && tft_shown == shown + 1);
    }
    assert(!tft_busy() && phase == DONE && pixel_bytes == 153600 / step);
    assert(overhead == (step == 1 ? 11 : 725));
    if (now < busy_until) now = busy_until;
    service(); // include tail to flush
    active = 0;
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%llu,%llu,%llu,%llu,%llu,%llu\n",
           step, first, tick, stamp, pixel_bytes, overhead, packets, polls,
           (unsigned long long)(last_cpu - begin), (unsigned long long)render,
           (unsigned long long)wire, (unsigned long long)(now - start - wire),
           (unsigned long long)max_gap, (unsigned long long)(now - start));
}

int main(void) {
    tft_start();
    puts("stride,parity,audio_us,snapshot_us,payload_B,control_B,transactions,polls,"
         "host_cpu_ns,render_ns,wire_ns,model_idle_ns,model_max_poll_gap_ns,model_elapsed_ns");
    picture(1, 0, 0, 0);
#ifdef WITH_FIELDS
    for (unsigned temporal = 0; temporal < 2; ++temporal) {
        unsigned base = 40000 + temporal * 200000;
        assert(tft_field_config(temporal ? FIELD_TEMPORAL : FIELD_COHERENT, temporal));
        picture(1, 0, base, base);
        for (unsigned i = 0; i < 6; ++i) {
            unsigned tick = base + 40000 + 20000 * i;
            picture(2, temporal ^ (i % 2), tick, tick - (!temporal && i % 2 ? 20000 : 0));
        }
    }
#endif
}
