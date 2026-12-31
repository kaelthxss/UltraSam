#!/usr/bin/env python3
"""Unity's sound (an FSB5 bank with one clip in it) to a WAV, by our own code and ffmpeg - no FMOD library in the setup
(D-052: FMOD's licence doesn't let it go inside a tool of someone else's).

What FSB5 is, by its public descriptions: a header (how many clips, their coding), a clip's two words packed in 64 bits (rate,
channels, where its data is, how many samples), chunks after it; then the data. Codings met in ULTRAKILL: PCM of 16 bits, and
Vorbis - ordinary Vorbis packets, each after its length, without the three headers an Ogg file starts with: the bank keeps
only a checksum of the third one (the codebooks). Those are libvorbis's own, one set for each quality at a rate and a
number of channels: made here by ffmpeg's libvorbis coding a moment of silence, the one with the bank's checksum taken. With the
headers back and the packets in Ogg pages it is a file any player reads; ffmpeg decodes it.

    from fsb5 import wav;  data = wav(clip)      - UnityPy's AudioClip -> a WAV's bytes, 16 bits
"""
import re
import struct
import subprocess
import zlib

RATES = {0: 4000, 1: 8000, 2: 11000, 3: 11025, 4: 16000, 5: 22050, 6: 24000, 7: 32000, 8: 44100, 9: 48000, 10: 96000}
CHANNELS = {0: 1, 1: 2, 2: 6, 3: 8}
PCM16, VORBIS = 2, 15
NAMES = {1: "PCM 8", 2: "PCM 16", 3: "PCM 24", 4: "PCM 32", 5: "PCM float", 6: "GC ADPCM", 7: "IMA ADPCM", 11: "MPEG", 15: "Vorbis",
         16: "FMOD ADPCM", 17: "Opus"}
CHUNK_CHANNELS, CHUNK_RATE, CHUNK_VORBIS = 1, 2, 11
_REV = bytes(int(f"{i:08b}"[::-1], 2) for i in range(256))
_setups = {}   # (rate, channels) -> {checksum: the setup header}


class Bank:
    """an FSB5 bank's first clip: its coding, rate, channels, samples, data"""

    def __init__(self, b: bytes):
        if b[:4] != b"FSB5":
            raise ValueError(f"not an FSB5 bank: {b[:4]!r}")
        version, count, headers, names, size, self.mode = struct.unpack_from("<6I", b, 4)
        at = 60 if version == 1 else 64
        lo, hi = struct.unpack_from("<II", b, at)
        self.rate = RATES.get(lo >> 1 & 15, 0)
        self.channels = CHANNELS[lo >> 5 & 3]
        offset = ((hi & 3) << 25 | lo >> 7) * 32
        self.samples = hi >> 2
        self.checksum = None
        more, p = lo & 1, at + 8
        while more:
            head, = struct.unpack_from("<I", b, p)
            more, length, kind = head & 1, head >> 1 & 0xFFFFFF, head >> 25
            if kind == CHUNK_CHANNELS:
                self.channels = b[p + 4]
            elif kind == CHUNK_RATE:
                self.rate, = struct.unpack_from("<I", b, p + 4)
            elif kind == CHUNK_VORBIS:
                self.checksum, = struct.unpack_from("<I", b, p + 4)
            p += 4 + length
        start = at + headers + names + offset
        # (one clip a bank, as Unity makes them: its data to the bank's end)
        self.data = b[start:at + headers + names + size]
        self.count = count


def _ffmpeg(args: list, data: bytes = b"") -> bytes:
    r = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error"] + args, input=data, capture_output=True,
                       creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if r.returncode:
        raise RuntimeError("ffmpeg: " + r.stderr.decode("utf-8", "replace")[:300])
    return r.stdout


def _packets(ogg: bytes, most: int) -> list:
    """an Ogg file's first packets"""
    out, part, p = [], b"", 0
    while p < len(ogg) and len(out) < most:
        n = ogg[p + 26]
        lengths, q = ogg[p + 27:p + 27 + n], p + 27 + n
        for k in lengths:
            part += ogg[q:q + k]
            q += k
            if k < 255:
                out.append(part)
                part = b""
        p = q
    return out[:most]


def _setup(rate: int, channels: int, checksum: int) -> bytes:
    """libvorbis's setup header with this checksum: its qualities coded in turn, till it's met"""
    known = _setups.setdefault((rate, channels), {})
    if checksum in known:
        return known[checksum]
    silence = bytes(2 * channels * 256)
    tried = known.setdefault("tried", set())
    # (the codebooks change with whole steps of the quality: the middles first, then what's between)
    for q in [x + 0.5 for x in range(-1, 10)] + [float(x) for x in range(-1, 11)] + [x / 10 for x in range(-10, 101)]:
        if q in tried:
            continue
        tried.add(q)
        try:
            ogg = _ffmpeg(["-f", "s16le", "-ar", str(rate), "-ac", str(channels), "-i", "-", "-c:a", "libvorbis", "-q:a", str(q),
                           "-f", "ogg", "-"], silence)
        except RuntimeError:
            continue
        head = _packets(ogg, 3)
        known[zlib.crc32(head[2])] = head[2]
        if checksum in known:
            return known[checksum]
    raise ValueError(f"Vorbis at {rate} Hz, {channels} channels: no setup with the checksum {checksum:08x}")


def _page(packets: list, granule: int, serial: int, number: int, flags: int) -> bytes:
    """an Ogg page of whole packets (255 of their pieces at most - the caller's to see to)"""
    lacing = bytearray()
    for p in packets:
        lacing += b"\xff" * (len(p) // 255) + bytes([len(p) % 255])
    body = b"".join(packets)
    head = struct.pack("<4sBBqIII", b"OggS", 0, flags, granule, serial, number, 0) + bytes([len(lacing)]) + bytes(lacing)
    # (Ogg's checksum is zlib's with every byte and the answer read backwards, from 0)
    c = zlib.crc32((head + body).translate(_REV), 0xFFFFFFFF) ^ 0xFFFFFFFF
    c = int(f"{c:032b}"[::-1], 2)
    return head[:22] + struct.pack("<I", c) + head[26:] + body


def _modes(setup: bytes) -> list:
    """a setup header's modes, which of them are long blocks. They stand at its end: 6 bits of how many less one, then for each
    a bit of its block's size, two 16-bit zeros and 8 bits of its mapping; one set bit closes it all. libvorbis makes two (one)"""
    bits = "".join(f"{x:08b}"[::-1] for x in setup).rstrip("0")
    end = len(bits) - 1
    for n in (2, 1):
        at = end - 41 * n
        if int(bits[at - 6:at][::-1], 2) + 1 == n and all("1" not in bits[at + 41 * i + 1:at + 41 * i + 33] for i in range(n)):
            return [bits[at + 41 * i] == "1" for i in range(n)]
    raise ValueError("a Vorbis setup's modes not understood")


def ogg(bank: Bank) -> bytes:
    """the bank's Vorbis clip as an Ogg file"""
    setup = _setup(bank.rate, bank.channels, bank.checksum)
    # (libvorbis's block sizes: 256 and 2048 samples from 26 kHz up, 512 and 1024 or less below - the coder's own say)
    ident = _ident(bank)
    comment = b"\x03vorbis" + struct.pack("<I", 0) + struct.pack("<I", 0) + b"\x01"
    short, long_ = 1 << (ident[28] & 15), 1 << (ident[28] >> 4)
    longs = _modes(setup)
    mode_bits = (len(longs) - 1).bit_length()
    serial, number = 0x55534D31, 2
    out = [_page([ident], 0, serial, 0, 2), _page([comment, setup], 0, serial, 1, 0)]
    b, p, was, granule = bank.data, 0, 0, 0
    page, pieces = [], 0
    while p + 2 <= len(b):
        n = b[p] | b[p + 1] << 8
        if n == 0 or p + 2 + n > len(b):
            break
        packet = b[p + 2:p + 2 + n]
        p += 2 + n
        block = long_ if longs[packet[0] >> 1 & ((1 << mode_bits) - 1)] else short
        # (the first two blocks a page of their own: of a clip all in one page ffmpeg cut 128 samples)
        if len(page) and (pieces + n // 255 + 1 > 254 or len(page) >= (2 if number == 2 else 32)):
            out.append(_page(page, granule, serial, number, 0))
            number, page, pieces = number + 1, [], 0
        # (each packet gives a quarter of its block and of the one before)
        granule += (was + block) // 4 if was else 0
        was = block
        page.append(packet)
        pieces += n // 255 + 1
    # (the last block's second half belongs to the clip too: an empty short block after it plays it out)
    if granule < bank.samples and was:
        page.append(bytes([longs.index(False) << 1, 0]))
        granule += (was + short) // 4
    # (all its blocks give, past the clip's end too: bank_wav cuts there)
    out.append(_page(page, granule, serial, number, 4))
    return b"".join(out)


def _ident(bank: Bank) -> bytes:
    """the first header: rate, channels, block sizes - as libvorbis writes it at this rate"""
    key = (bank.rate, bank.channels)
    known = _setups.setdefault(key, {})
    if "ident" not in known:
        o = _ffmpeg(["-f", "s16le", "-ar", str(bank.rate), "-ac", str(bank.channels), "-i", "-", "-c:a", "libvorbis", "-q:a", "5",
                     "-f", "ogg", "-"], bytes(2 * bank.channels * 256))
        known["ident"] = _packets(o, 1)[0]
    return known["ident"]


def _wav(pcm: bytes, rate: int, channels: int) -> bytes:
    return (struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", 36 + len(pcm), b"WAVE", b"fmt ", 16, 1, channels, rate, rate * channels * 2,
                        channels * 2, 16, b"data", len(pcm)) + pcm)


def bank_wav(b: bytes) -> bytes:
    """an FSB5 bank's clip as a WAV of 16 bits"""
    k = Bank(b)
    if k.mode == PCM16:
        pcm = k.data[:k.samples * k.channels * 2]
    elif k.mode == VORBIS:
        pcm = _ffmpeg(["-f", "ogg", "-i", "-", "-f", "s16le", "-c:a", "pcm_s16le", "-"], ogg(k))
        want = k.samples * k.channels * 2
        pcm = pcm[:want] + bytes(max(0, want - len(pcm)))
    else:
        raise ValueError(f"a clip coded in {NAMES.get(k.mode, k.mode)}: not one of those this reads")
    return _wav(pcm, k.rate, k.channels)


def raw(clip) -> bytes:
    """UnityPy's AudioClip's bank as it is in the game's files"""
    if clip.m_AudioData:
        return bytes(clip.m_AudioData)
    from UnityPy.helpers.ResourceReader import get_resource_data
    r = clip.m_Resource
    return bytes(get_resource_data(r.m_Source, clip.object_reader.assets_file, r.m_Offset, r.m_Size))


def wav(clip) -> bytes:
    """UnityPy's AudioClip as a WAV of 16 bits"""
    b = raw(clip)
    if re.match(rb"RIFF....WAVE", b[:12], re.S):
        return b
    return bank_wav(b)
