#pragma once
// Compile-time renderer selection, not a runtime branch in the hot path.
// ST and legacy ILI fields retain the tested dynamic strip geometry;
// optimized ILI uses stage/extended modes and its fixed native row geometry.
// Non-double-art builds retain the original compatibility/canvas path.
#if TFT == 2 || !DOUBLE_ART || ILI_LEGACY_FIELDS || ILI_INTERLACE
#define TLFS_FIELD_RENDERER 1
#else
#define TLFS_FIELD_RENDERER 0
#endif
