"""Choose a smaller, random-access layout per sheet. All offsets are local."""
import struct


def pack_rows(data, boxes):
    # Original three-word boxes still locate the frame. Bit 31 marks a
    # word index into a row directory, instead of a byte index into pixels.
    # Each directory entry is [pixel offset:16, left:8, length:8], low first.
    # Keep wide panoramas, oversized pools and already compact sheets raw.
    entries, starts, spans = [], {}, set()
    result = list(boxes)
    for i in range(0, len(boxes), 3):
        offset, across, down = boxes[i:i+3]
        width, height = across >> 16, down >> 16
        if width > 255:
            return data, boxes
        key = offset, width, height
        if key not in starts:
            starts[key] = len(entries)
            for y in range(height):
                p = offset + y * width
                row = data[p:p + width]
                left = len(row) - len(row.lstrip(b'\0'))
                span = row.strip(b'\0')
                entries.append((left, span))
                spans.add(span)
        result[i] = 0x80000000 | starts[key]

    # Longer spans first so shorter ones can point inside them. Ties are
    # deterministic even with a different Python hash seed.
    header = 4 * len(entries)
    if header >= min(len(data), 65536):
        return data, boxes
    pool, offsets = bytearray(), {}
    for span in sorted(spans, key=lambda s: (-len(s), s)):
        pos = pool.find(span)
        if pos < 0:
            pos = len(pool)
            pool.extend(span)
            if header + len(pool) > 65536:
                return data, boxes
        offsets[span] = header + pos
    size = header + len(pool)
    if (size + 3) // 4 >= (len(data) + 3) // 4:
        return data, boxes
    directory = b''.join(struct.pack('<HBB', offsets[s], x, len(s)) for x, s in entries)
    return directory + pool, result
