from __future__ import annotations

import argparse
import json
import struct
import sys
from dataclasses import asdict, dataclass
from pathlib import Path


HEADER_SIZE = 544
DEMO_INFO_SIZE = 436
SEQUENCE_INFO_SIZE = 28
NET_PREFIX_SIZE = DEMO_INFO_SIZE + SEQUENCE_INFO_SIZE + 4
MAX_NET_MESSAGE = 65536
MAX_VOICE_PAYLOAD = 8192


@dataclass
class VoiceSegment:
    tick: int
    time: float
    player_index: int
    bytes: int
    frame_offset: int
    message_offset: int


@dataclass
class VoiceCodec:
    tick: int
    time: float
    codec: str
    quality: int
    frame_offset: int
    message_offset: int


def read_cstr(raw: bytes) -> str:
    end = raw.find(b"\x00")
    if end == -1:
        end = len(raw)
    return raw[:end].decode("latin1", errors="replace")


def u32(raw: bytes, offset: int) -> int:
    return struct.unpack_from("<I", raw, offset)[0]


def i32(raw: bytes, offset: int) -> int:
    return struct.unpack_from("<i", raw, offset)[0]


def f32(raw: bytes, offset: int) -> float:
    return struct.unpack_from("<f", raw, offset)[0]


def parse_header(raw: bytes) -> dict[str, object]:
    if len(raw) < HEADER_SIZE or raw[:8] != b"HLDEMO\x00\x00":
        raise ValueError("not a GoldSrc HLDEMO file")

    return {
        "demo_protocol": i32(raw, 8),
        "network_protocol": i32(raw, 12),
        "map": read_cstr(raw[16:276]),
        "game": read_cstr(raw[276:536]),
        "directory_offset": i32(raw, 540),
    }


def scan_voice_messages(chunk: bytes, tick: int, time_value: float, frame_offset: int) -> tuple[list[VoiceCodec], list[VoiceSegment]]:
    codecs: list[VoiceCodec] = []
    segments: list[VoiceSegment] = []

    for pos in range(len(chunk)):
        msg_id = chunk[pos]

        if msg_id == 52:
            end = chunk.find(b"\x00", pos + 1, min(len(chunk), pos + 34))
            if end == -1 or end + 1 >= len(chunk):
                continue

            codec_raw = chunk[pos + 1 : end]
            if not codec_raw or any(byte < 32 or byte > 126 for byte in codec_raw):
                continue
            if not codec_raw.startswith(b"voice_"):
                continue

            quality = struct.unpack_from("<b", chunk, end + 1)[0]
            if -1 <= quality <= 10:
                codecs.append(
                    VoiceCodec(
                        tick=tick,
                        time=round(time_value, 4),
                        codec=codec_raw.decode("ascii", errors="replace"),
                        quality=quality,
                        frame_offset=frame_offset,
                        message_offset=pos,
                    )
                )

        elif msg_id == 53 and pos + 4 <= len(chunk):
            player_index = chunk[pos + 1]
            size = struct.unpack_from("<H", chunk, pos + 2)[0]
            end = pos + 4 + size
            if not (1 <= player_index <= 32):
                continue
            if not (0 < size <= MAX_VOICE_PAYLOAD and end <= len(chunk)):
                continue

            next_ok = end == len(chunk) or chunk[end] <= 58
            if next_ok:
                segments.append(
                    VoiceSegment(
                        tick=tick,
                        time=round(time_value, 4),
                        player_index=player_index,
                        bytes=size,
                        frame_offset=frame_offset,
                        message_offset=pos,
                    )
                )

    return codecs, segments


def skip_frame(raw: bytes, offset: int) -> tuple[int, dict[str, object] | None]:
    if offset + 9 > len(raw):
        return len(raw), None

    frame_offset = offset
    frame_type = raw[offset]
    time_value = f32(raw, offset + 1)
    tick = i32(raw, offset + 5)
    offset += 9

    if frame_type == 2 or frame_type == 5:
        return offset, {"type": frame_type, "tick": tick, "time": time_value, "offset": frame_offset}
    if frame_type == 3:
        return offset + 64, {"type": frame_type, "tick": tick, "time": time_value, "offset": frame_offset}
    if frame_type == 4:
        return offset + 32, {"type": frame_type, "tick": tick, "time": time_value, "offset": frame_offset}
    if frame_type == 6:
        return offset + 78, {"type": frame_type, "tick": tick, "time": time_value, "offset": frame_offset}
    if frame_type == 7:
        return offset + 8, {"type": frame_type, "tick": tick, "time": time_value, "offset": frame_offset}
    if frame_type == 8:
        if offset + 8 > len(raw):
            return len(raw), None
        sample_len = u32(raw, offset + 4)
        return offset + 8 + sample_len + 16, {"type": frame_type, "tick": tick, "time": time_value, "offset": frame_offset}
    if frame_type == 9:
        if offset + 4 > len(raw):
            return len(raw), None
        buffer_len = u32(raw, offset)
        return offset + 4 + buffer_len, {"type": frame_type, "tick": tick, "time": time_value, "offset": frame_offset}

    if offset + NET_PREFIX_SIZE > len(raw):
        return len(raw), None

    message_len = u32(raw, offset + DEMO_INFO_SIZE + SEQUENCE_INFO_SIZE)
    if message_len > MAX_NET_MESSAGE:
        return len(raw), None

    chunk_start = offset + NET_PREFIX_SIZE
    chunk_end = chunk_start + message_len
    if chunk_end > len(raw):
        return len(raw), None

    return chunk_end, {
        "type": frame_type,
        "tick": tick,
        "time": time_value,
        "offset": frame_offset,
        "net_chunk": raw[chunk_start:chunk_end],
    }


def iter_frame_offsets(raw: bytes, header: dict[str, object]) -> list[int]:
    directory_offset = int(header["directory_offset"])
    if directory_offset <= 0:
        return [HEADER_SIZE]

    if directory_offset + 4 > len(raw):
        raise ValueError("directory offset is outside file")

    entries = u32(raw, directory_offset)
    offsets: list[int] = []
    cursor = directory_offset + 4
    for _ in range(entries):
        if cursor + 92 > len(raw):
            break
        offsets.append(i32(raw, cursor + 84))
        cursor += 92
    return offsets or [HEADER_SIZE]


def inspect_demo(path: Path) -> dict[str, object]:
    raw = path.read_bytes()
    header = parse_header(raw)

    codecs: list[VoiceCodec] = []
    segments: list[VoiceSegment] = []
    frame_count = 0
    network_frames = 0
    seen_offsets: set[int] = set()

    for start in iter_frame_offsets(raw, header):
        offset = start
        while 0 <= offset < len(raw) and offset not in seen_offsets:
            seen_offsets.add(offset)
            next_offset, frame = skip_frame(raw, offset)
            if frame is None or next_offset <= offset or next_offset > len(raw):
                break

            frame_count += 1
            if "net_chunk" in frame:
                network_frames += 1
                found_codecs, found_segments = scan_voice_messages(
                    frame["net_chunk"],
                    int(frame["tick"]),
                    float(frame["time"]),
                    int(frame["offset"]),
                )
                codecs.extend(found_codecs)
                segments.extend(found_segments)

            if int(frame["type"]) == 5:
                break
            offset = next_offset

    total_voice_bytes = sum(item.bytes for item in segments)
    return {
        "file": str(path),
        "size": len(raw),
        "format": "goldsrc-hldemo",
        "header": header,
        "frames": frame_count,
        "network_frames": network_frames,
        "voice_codecs": [asdict(item) for item in codecs],
        "voice_segments": [asdict(item) for item in segments],
        "total_voice_segments": len(segments),
        "total_voice_bytes": total_voice_bytes,
        "has_voice": len(segments) > 0,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Inspect a GoldSrc/CS 1.6 .dem for voice chat payloads.")
    parser.add_argument("demo", type=Path)
    parser.add_argument("--require-voice", action="store_true", help="return non-zero if no SVC_VOICEDATA payloads are found")
    args = parser.parse_args()

    try:
        result = inspect_demo(args.demo)
    except Exception as exc:
        print(f"[error] {exc}", file=sys.stderr)
        return 2

    print(json.dumps(result, indent=2, ensure_ascii=False))
    if args.require_voice and not result["has_voice"]:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
