#include "native-frame.h"

static int valid(const NativeLayer *layer) {
  const NativeSprite *s = &layer->sprite;
  const ScanImage *a = &s->image;
  return a->texels && a->palette &&
    !(((uintptr_t)a->texels | (uintptr_t)a->palette) & 3u) &&
    a->w && a->h && a->w <= 4096 && a->h <= 4096 &&
    s->w && s->h && s->w <= 4096 && s->h <= 4096 &&
    s->x >= -4096 && s->x <= 4096 && s->y >= -4096 && s->y <= 4096 &&
    layer->dx >= -8192 && layer->dx <= 8192 &&
    layer->dy >= -8192 && layer->dy <= 8192 &&
    layer->on < layer->off && s->light <= 256 && s->opacity <= 256;
}

int native_frame_prepare(NativeFrame *frame, const NativeSegment *segment, uint32_t audio_ms) {
  if (!frame || !segment || audio_ms < frame->ms ||
      audio_ms < segment->start || audio_ms >= segment->end ||
      segment->count > NATIVE_COMMANDS || (segment->count && !segment->layers)) return 0;
  for (uint32_t i = 0; i < segment->count; ++i)
    if (!valid(&segment->layers[i])) return 0;

  const uint32_t elapsed = audio_ms - segment->start, duration = segment->end - segment->start;
  frame->ms = audio_ms;
  frame->background = segment->background;
  frame->count = 0;
  for (uint32_t i = 0; i < segment->count; ++i) {
    const NativeLayer *layer = &segment->layers[i];
    if (audio_ms < layer->on || audio_ms >= layer->off || !layer->sprite.opacity) continue;
    NativeSprite s = layer->sprite;
    s.x += (int32_t)((int64_t)layer->dx * elapsed / duration);
    s.y += (int32_t)((int64_t)layer->dy * elapsed / duration);
    const int32_t bottom = s.y + (int32_t)s.h;
    if (bottom <= 0 || s.y >= (int32_t)SCAN_H ||
        s.x + (int32_t)s.w <= 0 || s.x >= (int32_t)SCAN_W) continue;
    NativeCommand *cmd = &frame->commands[frame->count++];
    cmd->sprite = s;
    cmd->first = s.y < 0 ? 0 : (uint32_t)s.y;
    cmd->limit = (uint32_t)bottom > SCAN_H ? SCAN_H : (uint32_t)bottom;
  }
  return 1;
}

int native_frame_row(const NativeFrame *frame, uint32_t y, ScanLine *line) {
  if (!frame || !line || y >= SCAN_H || frame->count > NATIVE_COMMANDS) return 0;
  scan_clear(line, frame->background);
  for (uint32_t i = 0; i < frame->count; ++i) {
    const NativeCommand *cmd = &frame->commands[i];
    if (y < cmd->first || y >= cmd->limit) continue;
    const NativeSprite *s = &cmd->sprite;
    scan_sprite(line, y, &s->image, s->x, s->y, s->w, s->h, s->mirror, s->light, s->opacity);
  }
  return 1;
}
