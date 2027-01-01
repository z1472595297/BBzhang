#!/usr/bin/env python3
"""Pack Wall-E (mochan-v2) assets into a BundleFS v3 partition image.

Bundles: wake (esp_sr srmodels.bin), font (font.cbin), emoji (eyes GIFs),
skin (black bg / white text). Emoji emotion names share payload offsets
(dedup): the generic Bundle format allows multiple entries to reference
the same offset/size, and the firmware parser (bundle.c decode_entry)
only validates alignment and bounds, not overlap. Without dedup the
28 emotion names would duplicate GIF data past the 2 MiB partition.
"""
import hashlib
import json
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import bundlefs_packer as bp  # noqa: E402

EXTRACTED = os.path.join(ROOT, "assets-extracted")
FONT = os.path.join(EXTRACTED, "font_noto_sans_common_16_4.bin")
PARTITION_SIZE = 2 * 1024 * 1024  # partitions/v2/8m.csv assets 2M@0x600000
OUTPUT = os.path.join(ROOT, "assets", "assets-bundlefs-v3.bin")

# emotion name -> gif file (same mapping as legacy assets-merged.bin index.json)
EMOJI_MAP = [
    ("neutral", "eyes_nomal.gif"),
    ("happy", "happy_eyes.gif"),
    ("laughing", "happy_eyes.gif"),
    ("funny", "happy_eyes.gif"),
    ("loving", "happy_eyes.gif"),
    ("sad", "sad_eyes.gif"),
    ("crying", "sad_eyes.gif"),
    ("angry", "angry_eyes.gif"),
    ("surprised", "suspicious_eyes.gif"),
    ("shocked", "suspicious_eyes.gif"),
    ("thinking", "suspicious_eyes.gif"),
    ("confused", "suspicious_eyes.gif"),
    ("embarrassed", "eyes_shake.gif"),
    ("silly", "eyes_shake.gif"),
    ("sleepy", "eyes_nomal.gif"),
    ("relaxed", "eyes_nomal.gif"),
    ("confident", "happy_eyes.gif"),
    ("cool", "suspicious_eyes.gif"),
    ("kissy", "happy_eyes.gif"),
    ("winking", "happy_eyes.gif"),
    ("delicious", "happy_eyes.gif"),
    ("robot_2", "eyes_nomal.gif"),
    ("eyes_nomal", "eyes_nomal.gif"),
    ("happy_eyes", "happy_eyes.gif"),
    ("sad_eyes", "sad_eyes.gif"),
    ("angry_eyes", "angry_eyes.gif"),
    ("suspicious_eyes", "suspicious_eyes.gif"),
    ("eyes_shake", "eyes_shake.gif"),
    # original author emoji names, present in stock assets
    ("nhin duoi phai", "nhin duoi phai.gif"),
    ("nhin duoi trai", "nhin duoi trai.gif"),
    ("nhin tren phai", "nhin tren phai.gif"),
    ("nhin tren trai", "nhin tren trai.gif"),
]


def pack_bundle_dedup(name_to_path, meta):
    """Generic Bundle v1 with identical payloads stored once."""
    payload = bytearray()
    stored = {}  # sha256 -> (offset, size)
    entry_index = {}
    for name, path in name_to_path:
        with open(path, "rb") as f:
            raw = f.read()
        if raw.startswith(b"ZZ"):
            raw = raw[2:]
        digest = hashlib.sha256(raw).digest()
        if digest not in stored:
            offset = bp._round_up(len(payload), bp.BUNDLE_ALIGNMENT)
            payload.extend(b"\x00" * (offset - len(payload)))
            payload.extend(raw)
            stored[digest] = (offset, len(raw))
        offset, size = stored[digest]
        entry_index[name] = {"offset": offset, "size": size}
    header_obj = {"meta": meta, "entries": entry_index}
    json_bytes = json.dumps(header_obj, ensure_ascii=False, separators=(",", ":")).encode()
    padded = bp._round_up(len(json_bytes), bp.BUNDLE_ALIGNMENT)
    assert 0 < padded <= bp.BUNDLE_MAX_HEADER_SIZE, padded
    prefix = bp.BUNDLE_PREFIX.pack(bp.BUNDLE_MAGIC, bp.BUNDLE_VERSION, 0, padded)
    return prefix + json_bytes + b" " * (padded - len(json_bytes)) + bytes(payload)


def main():
    with open(os.path.join(EXTRACTED, "srmodels-complete.bin"), "rb") as f:
        srmodels = f.read()
    # Legacy assets carry a 2-byte "ZZ" prefix the old loader skipped;
    # BundleFS entries must be raw. The stock model is 291053 bytes and
    # must not be truncated (a 2-byte-short copy crashes WakeNet).
    if srmodels.startswith(b"ZZ"):
        srmodels = srmodels[2:]
    assert len(srmodels) == 291053, len(srmodels)
    with open(FONT, "rb") as f:
        font = f.read()

    bundles = {
        "wake": bp.pack_bundle(
            {"srmodels.bin": srmodels}, meta={"engine": "esp_sr"}
        ),
        "font": bp.pack_bundle(
            {"font.cbin": font},
            meta={"charset": "common", "size": 16, "bpp": 4, "bundle": "noto-v1"},
        ),
        "emoji": pack_bundle_dedup(
            [(name, os.path.join(EXTRACTED, gif)) for name, gif in EMOJI_MAP],
            meta={"collection": "wall-e-eyes"},
        ),
        "skin": bp.pack_bundle(
            {},
            meta={
                "light": {"text_color": "#FFFFFF", "background_color": "#000000"},
                "dark": {"text_color": "#FFFFFF", "background_color": "#000000"},
            },
        ),
    }
    for name, data in bundles.items():
        meta, entries = bp.read_bundle(data)  # validate round-trip
        print(f"{name}: {len(data)} bytes, meta={meta}, entries={len(entries)}")
        for entry_name, raw in entries.items():
            print(f"  {entry_name}: {len(raw)}")

    image = bp.make_bundlefs_image(
        bundles, partition_size=PARTITION_SIZE, entry_capacity=16, trimmed=True
    )
    assert len(image) <= PARTITION_SIZE
    os.makedirs(os.path.dirname(OUTPUT), exist_ok=True)
    with open(OUTPUT, "wb") as f:
        f.write(image)
    print(f"image: {OUTPUT} {len(image)} bytes (partition {PARTITION_SIZE})")
    print("sha256:", hashlib.sha256(image).hexdigest())


if __name__ == "__main__":
    main()
