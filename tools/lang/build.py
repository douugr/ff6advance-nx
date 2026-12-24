#!/usr/bin/env python3
"""build.py ROM SRC_DIR OUT.bin: compile a translation for qol_lang.c.

SRC_DIR holds dialogue.txt (field, `#<index>` then the text) and battle.txt
(battle dialogue, same shape); extras.py compiles the menus, names,
descriptions and battle messages. A line break inside a field entry is only for
reading: the game wraps words itself, so use {n}. {mid} centres a line. OUT is a list of ROM pieces
(u32 offset, u32 length, bytes) after the magic "FF6L" and a count; the ROM
file itself is never changed. New dialogue goes to free banks, so the English
text stays in place.
"""
import re, struct, sys

rom_path, src, out_path = sys.argv[1:4]
rom = open(rom_path, "rb").read()
u16 = lambda a: rom[a] | rom[a + 1] << 8

# ── characters ──────────────────────────────────────────────────────────────
# Field codes. Battle code = field code + 0x60, glyph number = field code - 0x20.
ENC = {}
for i, c in enumerate("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!?/:"):
    ENC[c] = 0x20 + i
ENC.update({"”": 0x62, "'": 0x63, "-": 0x64, ".": 0x65, ",": 0x66, "…": 0x67, "(": 0x6B, ")": 0x6C,
            "♬": 0x71, "=": 0x72, "“": 0x73, " ": 0x7F})
# Slots the script does not use (or used once) become the accents.
ACCENTS = dict(zip("áàâãçéêíóôõúÉÁÀÓÇÃ",
                   [0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B, 0x7C, 0x7D, 0x7E,
                    0x68, 0x6A, 0x6E, 0x69, 0x6F, 0x70, 0x72]))
del ENC["="]
ENC["%"] = 0x6D        # only in descriptions; "+" and "×" gave their slots to accents
ENC.update(ACCENTS)
NAMES = "terra locke cyan shadow edgar sabin celes strago relm setzer mog gau gogo umaro".split()
CTRL = {"n": 1, "wait": 0x10, "key": 0x12, "page": 0x13, "choice": 0x15, "gp": 0x19, "item": 0x1A, "spell": 0x1B}
CTRL.update({n: 2 + i for i, n in enumerate(NAMES)})
CTRL_ARG = {"wait": 0x11, "tab": 0x14, "key": 0x16}
BATTLE = {"n": [1], "color": [4], "wait": [5], "key": [7]}
BATTLE.update({n: [2, i] for i, n in enumerate(NAMES)})
BATTLE.update({"v0": [0x10], "v1": [0x11], "who": [0x12, 0], "item": [0x12, 1], "spell": [0x12, 2]})

def tokens(text):
    for m in re.finditer(r"\{(\w+)(?::(\w+))?\}|(.)", text, re.S):
        yield m.group(1), m.group(2), m.group(3)

def enc_field(text):
    b = []
    for name, arg, ch in tokens(text):
        if name: b += [CTRL_ARG[name], int(arg, 16)] if arg else [CTRL[name]]
        else: b.append(ENC[ch])
    return b

def enc_battle(text):
    b = []
    for name, arg, ch in tokens(text):
        if name: b += BATTLE[name]
        else: b.append(0xFF if ch == " " else ENC[ch] + 0x60)
    return b

def load(path):
    entries, cur = {}, None
    for line in open(path, encoding="utf-8"):
        line = line.rstrip("\n")
        if line.startswith("//"): continue
        m = re.match(r"#(\d+)$", line)
        if m:
            cur = int(m.group(1)); assert cur not in entries, cur; entries[cur] = []
        elif cur is not None and line:
            entries[cur].append(line)
    return {k: "".join(v) for k, v in entries.items()}

pieces = []
def put(at, data): pieces.append((at, bytes(data)))

# ── glyphs ──────────────────────────────────────────────────────────────────
# Bodies are shorter than the plain letters, so the accent has room.
BODY = {
    "a": [".####.", "....##", ".#####", "##..##", ".#####"],
    "e": [".####.", "##..##", "######", "##....", ".####."],
    "o": [".####.", "##..##", "##..##", "##..##", ".####."],
    "u": ["##..##", "##..##", "##..##", "##..##", ".#####"],
    "i": ["##", "##", "##", "##", "##"],
    "A": [".####.", "##..##", "######", "##..##", "##..##", "##..##"],
    "E": ["######", "##....", "#####.", "##....", "##....", "######"],
    "O": [".####.", "##..##", "##..##", "##..##", "##..##", ".####."],
    "U": ["##..##", "##..##", "##..##", "##..##", "##..##", ".####."],
}
MARK = {"´": ["...##.", "..##.."], "`": [".##...", "..##.."], "^": ["..##..", ".#..#."], "~": [".##..#", "#..##."]}
CAP_MARK = {"´": ["....##", "...#.."], "`": ["##....", "..#..."], "~": [".##..#", "#..##."]}
SPLIT = {"á": "a´", "à": "a`", "â": "a^", "ã": "a~", "é": "e´", "ê": "e^", "í": "i´", "ó": "o´", "ô": "o^",
         "õ": "o~", "ú": "u´", "É": "E´", "Á": "A´", "À": "A`", "Ó": "O´", "Ú": "U´", "Ã": "A~"}

def large_plain(ch):
    g = 0x490C0 + (ENC[ch] - 0x20) * 22
    return [rom[g + 2 * y] | rom[g + 2 * y + 1] << 8 for y in range(11)]

for ch, code in ACCENTS.items():
    if ch in "çÇ":
        base = "c" if ch == "ç" else "C"
        rows, width = large_plain(base), rom[0x48FC0 + ENC[base]]
        rows[8:10] = [0x0300, 0x0600]
    else:
        b, m = SPLIT[ch]
        body, mark = BODY[b], MARK[m]
        if b == "i": mark, width = [".##", "##."], 5
        else: width = rom[0x48FC0 + ENC[b]]
        # Left margin of the plain letter.
        plain = 0
        # Small letters get a blank row under the accent, capitals do not.
        mark = mark + [""] if b.islower() else CAP_MARK.get(m, mark)
        for r in large_plain(b): plain |= r
        left = next(x for x in range(16) if plain >> (15 - x) & 1)
        rows = []
        for line in mark + body + [""] * (11 - len(mark) - len(body)):
            v = 0
            for x, p in enumerate(line):
                if p == "#": v |= 0x8000 >> (x + left)
            rows.append(v)
    put(0x490C0 + (code - 0x20) * 22, struct.pack("<11H", *rows))
    put(0x48FC0 + code, [width])

# ── field dialogue ──────────────────────────────────────────────────────────
N = 3084
field = load(f"{src}/dialogue.txt")
english_dte = rom[0xDFA0:0xE0A0]

def english(i):
    """English entry i as plain codes, digram bytes expanded."""
    a = 0xD0000 + (0x10000 if i >= u16(0xCE600) else 0) + u16(0xCE602 + 2 * i)
    b = []
    while rom[a]:
        c = rom[a]; a += 1
        if c >= 0x80: b += [x for x in english_dte[2 * (c - 0x80):2 * (c - 0x80) + 2]]
        else:
            b.append(c)
            if c in (0x11, 0x14, 0x16): b.append(rom[a]); a += 1
    return b
# The romhack's own dialogue (dragon cave, Soul Shrine, sword auction...) has two
# more tables: first index, count, pointer table, text start, text end.
MORE = [(0xF20, 44, 0x300000, 0x300058, 0x30076A), (0xF4C, 132, 0x326A9D, 0x326BA5, 0x327F43)]
MORE_IDS = [first + i for first, count, *_ in MORE for i in range(count)]
for first, count, table_at, lo, hi in MORE:
    assert all(lo <= (table_at & ~0xFFFF) + u16(table_at + 2 * i) < hi for i in range(count))
    missing = [first + i for i in range(count) if first + i not in field]
    assert not missing, f"untranslated romhack dialogue {missing}"
assert set(field) <= {*range(N), *MORE_IDS}
def middle(text):
    """{mid} at the start of a line centres it with leading spaces."""
    def one(m):
        line = m.group(1)
        w = sum(WIDTH[ENC[ch]] for _, _, ch in tokens(line.rstrip()) if ch)
        n = max(0, round((216 - w) / 2 / WIDTH[ENC[" "]]))
        return (f"{{tab:{n:02x}}}" if n else "") + line
    return re.sub(r"\{mid\}(.*?)(?=\{n\}|\{page\}|$)", one, text)
WIDTH = bytearray(rom[0x48FC0:0x490C0])
for a, d in pieces:
    if 0x48FC0 <= a < 0x490C0: WIDTH[a - 0x48FC0] = d[0]
field = {i: middle(t) for i, t in field.items()}
texts = [enc_field(field[i]) if i in field else english(i) for i in range(N)] + [enc_field(field[i]) for i in MORE_IDS]

def split(b):
    """Runs of plain letters (packable) and control codes (kept)."""
    runs, i, cur = [], 0, []
    while i < len(b):
        c = b[i]
        if c < 0x20:
            n = 2 if c in (0x11, 0x14, 0x16) else 1
            if cur: runs.append((1, cur)); cur = []
            runs.append((0, b[i:i + n])); i += n
        else: cur.append(c); i += 1
    if cur: runs.append((1, cur))
    return runs

from collections import Counter
pairs = Counter()
runs = [split(t) for t in texts]
work = [r for t in runs for k, r in t if k]
table = []
# Greedy: take the best pair, remove its occurrences, repeat.
def count(ws):
    c = Counter()
    for w in ws:
        i = 0
        while i < len(w) - 1:
            if w[i] >= 0 and w[i + 1] >= 0:
                c[w[i], w[i + 1]] += 1
                if i < len(w) - 2 and w[i] == w[i + 1] == w[i + 2]: i += 1
            i += 1
    return c
c = count(work)
occ = {}
while len(table) < 128:
    (p, n) = c.most_common(1)[0]
    code = len(table); table.append(p)
    a, b = p
    for w in work:
        i = 0
        while i < len(w) - 1:
            if w[i] == a and w[i + 1] == b:
                if i and w[i - 1] >= 0: c[w[i - 1], a] -= 1
                if i + 2 < len(w) and w[i + 2] >= 0: c[b, w[i + 2]] -= 1
                w[i:i + 2] = [-1 - code]
            i += 1
    c[p] = 0
packed = [bytes(x if x >= 0 else 0x80 + (-1 - x) for k, r in t for x in r) + b"\0" for t in runs]
put(0xDFA0, bytes(x for p in table for x in p))

FREE = [(0x3D0000, 0x3E0000), (0x3E0000, 0x3F0000)]   # FD, FE; FC holds the bank table
more, packed = packed[N:], packed[:N]
for first, count, table_at, lo, hi in MORE:
    # These keep their tables and banks, so they stay in the space of the English text.
    at, table_ptrs, blob = lo, [], b""
    for p in more[:count]: table_ptrs.append(at & 0xFFFF); at += len(p); blob += p
    more = more[count:]
    assert at <= hi, f"romhack dialogue {first:x}: {at - hi} bytes too long"
    put(table_at, struct.pack(f"<{count}H", *table_ptrs)); put(lo, blob)
ptrs, banks, blobs, bank, buf = [], [], [], 0, bytearray()
for p in packed:
    if FREE[bank][0] + len(buf) + len(p) > FREE[bank][1]:
        blobs.append(bytes(buf)); buf = bytearray(); bank += 1
        assert bank < len(FREE), "dialogue does not fit"
    ptrs.append(len(buf)); banks.append(0xC0 + (FREE[bank][0] >> 16)); buf += p
blobs.append(bytes(buf))
for i, b in enumerate(blobs):
    assert set(rom[FREE[i][0]:FREE[i][0] + len(b)]) == {0xFF}
    put(FREE[i][0], b)
put(0xCE602, struct.pack(f"<{N}H", *ptrs))
put(0x3C0000, struct.pack(f"<{N}H", *banks))

# ── battle text, menus, names and descriptions ─────────────────────────────
from extras import Extras
extras = Extras(rom, src, put, enc_battle, tokens, ENC, WIDTH, NAMES)
problems = extras.build(load(f"{src}/battle.txt"))

# ── layout checks ───────────────────────────────────────────────────────────
def pages(t):
    """Lines per page after the game's word wrap: it starts at 4 and stays under 224."""
    out = []
    for page in t.split("{page}"):
        lines = 1; x = 4
        for part in re.split(r"(\{n\}| )", page):
            if part == "{n}": lines += 1; x = 4; continue
            w = sum(WIDTH[ENC[ch]] if ch else {"choice": 6}.get(name, 48 if name in NAMES else int(arg, 16) * 5 if name == "tab" else 0)
                    for name, arg, ch in tokens(part))
            if x + w >= 224 and part != " ": lines += 1; x = 4
            x += w
        out.append(lines)
    return out
long_pages = {i: pages(t) for i, t in field.items() if max(pages(t)) > 4}
for i, p in long_pages.items(): problems.append(f"dialogue {i}: lines per page {p}")
for i, t in field.items():
    for line in re.split(r"\{n\}|\{page\}", t):   # the cursor cannot follow a choice that wraps
        if "{choice}" in line and pages(line)[0] > 1: problems.append(f"dialogue {i}: choice wraps: {line}")

with open(out_path, "wb") as f:
    f.write(b"FF6L" + struct.pack("<I", len(pieces)))
    for a, d in pieces: f.write(struct.pack("<II", a, len(d)) + d)
spans = sorted((a, a + len(d)) for a, d in pieces)
for (a, b), (c, d) in zip(spans, spans[1:]): assert b <= c, f"pieces overlap at {c:x}"
print(extras.report)
print(f"dialogue {len(field)}/{N + len(MORE_IDS)}; packed {sum(map(len, packed))} bytes of {sum(b - a for a, b in FREE)}, "
      f"{len(pieces)} pieces")
print("\n".join(problems) or "layout ok")
