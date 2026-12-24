"""Everything except the field dialogue: menus, fixed lists, descriptions and battle text.

Text the code reaches through a pointer table can move inside its bank; text the
code points at directly must stay at its address and fit in the English length.
"""
import re, struct

# ── small 8x8 font (menus and battle lists) ─────────────────────────────────
# These tiles are blank in the ROM. So are EE, FE and FF, but the game draws them
# as blanks: EE fills the border of the battle windows, FE is a space in names.
SMALL_ACCENTS = dict(zip("áãçéêóÇíú", [0xD0, 0xD1, 0xEB, 0xEC, 0xED, 0xEF, 0xFB, 0xFC, 0xFD]))
SMALL = {c: 0x80 + i for i, c in enumerate("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!?/:")}
SMALL.update({"'": 0xC3, "-": 0xC4, ".": 0xC5, ",": 0xC6, "…": 0xC7, "+": 0xCA, "(": 0xCB, ")": 0xCC, "%": 0xCD, " ": 0xFF})
SMALL.update(SMALL_ACCENTS)
A = [".####.", "##..##", ".#####", "##..##", ".#####"]
E = [".####.", "##..##", "######", "##....", ".####."]
C = [".####.", "##..##", "##....", "##..##", ".####."]
O = [".####.", "##..##", "##..##", "##..##", ".####."]
ACUTE, TILDE, HAT = "...##.", [".##..#", "#..##."], "..##.."
SMALL_GLYPHS = {
    "á": [ACUTE, ""] + A, "ã": TILDE + ["", ".#####", "##..##", "##..##", ".#####"], "é": [ACUTE, ""] + E, "ê": [HAT, ""] + E, "ó": [ACUTE, ""] + O,
    "í": ["...##.", "", "..##..", "..##..", "..##..", "..##..", "..##.."],
    "ú": [ACUTE, "", "##..##", "##..##", "##..##", "##..##", ".#####"],
    "ç": [""] + C + ["...#..", "..##.."],
    "Ç": [".#####.", "##...##", "##.....", "##.....", "##...##", ".#####.", "...##..", "..##..."],
}

def small_tile(rows):
    """2bpp tile: text pixels are 3, their shadow (right, down, diagonal) is 1."""
    on = {(x, y) for y, row in enumerate(rows) for x, p in enumerate(row) if p == "#"}
    lo = on | {(x + a, y + b) for x, y in on for a, b in ((1, 0), (0, 1), (1, 1))}
    bits = lambda s, y: sum(0x80 >> x for x in range(8) if (x, y) in s)
    return bytes(v for y in range(8) for v in (bits(lo, y), bits(on, y)))

class Extras:
    def __init__(self, rom, src, put, enc_battle, tokens, enc, width, names):
        self.rom, self.src, self.put, self.enc, self.tokens = rom, src, put, enc_battle, tokens
        self.codes, self.width, self.names = enc, width, names
        self.problems, self.report = [], ""

    # ── helpers ──
    def small(self, text): return bytes(SMALL[c] for c in text)
    def u16(self, a): return self.rom[a] | self.rom[a + 1] << 8
    def lines(self, name):
        for line in open(f"{self.src}/{name}", encoding="utf-8"):
            line = line.rstrip("\n")
            if line and not line.startswith("//"): yield line
    def px(self, text):
        return sum(self.width[self.codes[c]] if c else 48 if n in self.names or n == "who" else 80 if n in ("item", "spell")
                   else 40 if n in ("v0", "v1") else 0 for n, _, c in self.tokens(text))
    def raw(self, a):
        """English bytes at a, without the terminator; commands with an argument stay whole."""
        s = a
        while self.rom[a]: a += 2 if self.rom[a] in (2, 0x12) else 1
        return self.rom[s:a]

    def pack(self, items, pool, what):
        """Place {key: bytes} in the pool, equal strings once. Returns {key: offset}."""
        at, where, used, total = {}, {}, 0, sum(b - a for a, b in pool)
        spans, blobs = [list(p) for p in pool], [bytearray() for _ in pool]
        for key, data in sorted(items.items(), key=lambda kv: -len(kv[1])):
            if data not in where:
                for (a, b), blob in zip(spans, blobs):
                    if a + len(blob) + len(data) <= b:
                        where[data] = a + len(blob); blob += data; used += len(data); break
                else: raise SystemExit(f"{what}: no room ({total} bytes)")
            at[key] = where[data]
        for (a, _), blob in zip(spans, blobs):
            if blob: self.put(a, blob)
        self.report += f"{what} {used}/{total}; "
        return at

    # ── menus in bank C3 ──
    def menus(self):
        rom, bank = self.rom, self.rom[0x30000:0x40000]
        # Word tables of label addresses: these labels can move.
        tables = [(0x3724, 38), (0x4904, 4), (0x4994, 7), (0x4A1D, 11), (0x5C99, 7), (0x5CE0, 3), (0x64B0, 15), (0x7A28, 3),
                  (0x8D6E, 3), (0x8DA3, 22), (0xA336, 10), (0xA3DD, 18), (0xAD14, 3), (0xC0A4, 5)]
        slots = {}
        for t, n in tables:
            for i in range(n): slots.setdefault(self.u16(0x30000 + t + 2 * i), []).append(t + 2 * i)
        direct = {m.start() for m in re.finditer(rb"\xa0", bank)}
        direct = {bank[m + 1] | bank[m + 2] << 8 for m in direct if m < 0xFFFE}
        moved, free = {}, [(0x3F9FA, 0x3FB40)]
        assert set(rom[0x3F9FA:0x3FB40]) == {0xFF}
        rows = []
        for line in self.lines("menu.txt"):
            at, en, pt = line.split("|")
            rows.append((int(at, 16), en, pt))
        grown = []
        for at, en, pt in rows:
            old, new = self.small(en), self.small(pt)
            assert bank[at:at + len(old)] == old, f"menu {at:x}: {en}"
            table = at - 2 in slots and at - 2 not in direct
            if len(new) <= len(old):
                self.put(0x30000 + at, new.ljust(len(old), b"\xff"))
            elif table: moved[at] = bank[at - 2:at] + new + b"\0"
            else:
                self.put(0x30000 + at, new + b"\0"); grown.append((at, at + len(old) + 1, at + len(new) + 1))
        # A direct label may only grow over labels that moved away.
        for at, start, end in grown:
            gone = {a for m in moved for a in range(m - 2, bank.index(0, m) + 1)}
            for a in range(start, end):
                if a not in gone: self.problems.append(f"menu {at:x}: too long by {end - a}"); break
        where = self.pack(moved, free, "menu")
        for at, to in where.items():
            for ref in slots[at - 2]: self.put(0x30000 + ref, struct.pack("<H", to & 0xFFFF))

    # ── fixed-width lists ──
    def fixed(self):
        rom = self.rom
        areas = {"command": (0x18CEA0, 7, 32), "kind": (0x126F00, 7, 18), "bonus": (0xFFEAE, 9, 17), "status": (0x2ADE1, 10, 32)}
        words, cur = {}, None
        for line in self.lines("names.txt"):
            if line[0] == "[": cur = words.setdefault(line[1:-1], {}); continue
            en, pt = line.split("|"); cur[en] = pt
        for name, (at, size, n) in areas.items():
            left = set(words[name])
            for i in range(n):
                old = rom[at + i * size:at + (i + 1) * size].replace(b"\xfe", b"\xff")   # FE and FF are both blank
                for en, pt in words[name].items():
                    if self.small(en).ljust(size, b"\xff") == old:
                        new = self.small(pt)
                        if len(new) > size: self.problems.append(f"{name}: {pt} is longer than {size}")
                        self.put(at + i * size, new.ljust(size, b"\xff")); left.discard(en)
            if left: self.problems.append(f"{name}: not found {left}")
        for en, pt in words["battle"].items():
            old, new = self.small(en), self.small(pt)
            at = rom.find(old, 0x2E180, 0x2E1A6)
            assert at > 0 and len(new) <= len(old), en
            self.put(at, new.ljust(len(old), b"\xff"))

    # ── descriptions ──
    def wrap(self, text, limit, last, what):
        """At most two lines; the second one ends before the window (or number) at its right."""
        out = []
        for part in text.split("{n}"):
            line = ""
            for word in part.split(" "):
                if line and self.px(f"{line} {word}") > limit: out.append(line); line = word
                else: line = f"{line} {word}" if line else word
            out.append(line)
        if len(out) > 2 or max(map(self.px, out)) > limit or len(out) == 2 and self.px(out[1]) > last: self.problems.append(f"{what}: {out}")
        return "{n}".join(out)

    def descriptions(self):
        # name: pointer table, text base, entries, pool
        ed, cf = "items", "skills"
        tables = {"item": (0x2D7AA0, 0x2D6400, 256, ed), "lore": (0x2D7A70, 0x2D77A0, 24, ed), "bonus": (0x2DFFD0, 0x2DFE00, 17, ed),
                  "magic": (0x305913, 0x18C9A0, 85, "magic"), "blitz": (0xFFF9E, 0xFFC00, 16, cf), "esper": (0xFFE40, 0xF3940, 32, cf),
                  "rare": (0xEFB60, 0xEFCB0, 22, "rare")}
        pools = {ed: [(0x2D6400, 0x2D7A70), (0x2DFE00, 0x2DFFD0), (0x2D82F0, 0x2D8E40)], "magic": [(0x18C9A0, 0x18CEA0), (0x18EE50, 0x18F000)],
                 cf: [(0xFFC00, 0xFFE00), (0xF3940, 0xF3C3E)], "rare": [(0xEFCB0, 0xEFFF0)]}
        for a, b in ((0x2D82F0, 0x2D8E40), (0x18EE50, 0x18F000), (0xEFF01, 0xEFFF0), (0xF3BFE, 0xF3C3E), (0xFFDA0, 0xFFE00)):
            assert set(self.rom[a:b]) == {0xFF}, hex(a)
        texts, cur = {}, None
        for line in self.lines("descriptions.txt"):
            if line[0] == "[": cur = texts.setdefault(line[1:-1], {}); continue
            ids, text = line.split(" ", 1)
            if texts.get("weapon") is cur: cur[int(ids, 16)] = text; continue
            for part in ids.split(","):
                a, _, b = part.partition("-")
                for i in range(int(a), int(b or a) + 1):
                    assert i not in cur, (line, i); cur[i] = text
        limit = 214
        out = {p: {} for p in pools}
        for name, (ptrs, base, n, pool) in tables.items():
            for i in range(n):
                english = self.raw(base + self.u16(ptrs + 2 * i))
                if name == "magic" and 54 <= i < 82: continue
                if name in ("blitz",) and i >= 8: english = self.raw(0xFFC00 + 0x100 + self.u16(ptrs + 2 * i))
                if i in texts[name]:
                    if not english: self.problems.append(f"{name} {i}: English is empty")
                    data = bytes(self.enc(self.wrap(texts[name][i], limit, 200 if name in ("item", "rare") else 156, f"{name} {i}"))) + b"\0"
                else:
                    if english: self.problems.append(f"{name} {i}: not translated")
                    data = b"\0"
                out[pool][name, i] = data
        for pool, items in out.items():
            for (name, i), at in self.pack(items, pools[pool], pool).items():
                ptrs, base, _, _ = tables[name]
                if name == "blitz" and i >= 8: base += 0x100
                self.put(ptrs + 2 * i, struct.pack("<H", at - base & 0xFFFF))
        for at, text in texts["weapon"].items():
            old, new = self.raw(0x30000 + at), bytes(self.enc(text))
            if len(new) > len(old): self.problems.append(f"weapon {at:x}: {len(new)} > {len(old)}")
            self.put(0x30000 + at, new + b"\0")

    # ── battle text ──
    def entries(self, name, pause):
        out, extra, cur = {}, {}, None
        for line in self.lines(name):
            m = re.match(r"#(\d+)(?:-(\d+))?$", line)
            if m: cur = range(int(m[1]), int(m[2] or m[1]) + 1); continue
            if line[0] == "@": extra[int(line[1:5], 16)] = line[6:]; continue
            t = line.replace("|", pause + "{n}").replace("~", "{n}")
            t = t[:-1] if t.endswith("\\") else t + pause
            for i in cur: assert i not in out, i; out[i] = t
        return out, extra

    def check_lines(self, what, text, english, limit=224):
        for line in text.split("{n}"):
            if self.px(line) > limit: self.problems.append(f"{what}: {self.px(line)} px: {line}")
        # Same number of lines as the English: the window scrolls by them.
        if text.count("{n}") != english: self.problems.append(f"{what}: {text.count('{n}') + 1} lines, English {english + 1}")

    def battle(self, story):
        def newlines(raw):
            n = i = 0
            while i < len(raw): n += raw[i] == 1; i += 2 if raw[i] in (2, 0x12) else 1
            return n
        def section(what, texts, ptrs, bank, pool, n=256):
            items = {}
            for i in range(n):
                english = self.raw(bank + self.u16(ptrs + 2 * i))
                if i in texts:
                    self.check_lines(f"{what} {i}", texts[i], newlines(english)); items[i] = bytes(self.enc(texts[i])) + b"\0"
                else:
                    if len(english) > 3: self.problems.append(f"{what} {i}: not translated")
                    items[i] = english + b"\0"
            for i, at in self.pack(items, pool, what).items(): self.put(ptrs + 2 * i, struct.pack("<H", at & 0xFFFF))
        more, _ = self.entries("battle_story.txt", "{key}")
        assert not set(more) & set(story)
        section("battle", {**story, **more}, 0x10D000, 0x350000, [(0x35AC80, 0x35FFF0)])
        attack = {}
        for i, t in self.entries("attack.txt", "\\")[0].items(): attack[i] = t.rstrip("\\")
        section("attack", attack, 0x11F7A0, 0x110000, [(0x11F000, 0x11F7A0)])
        monster, extra = self.entries("monster.txt", "{wait}")
        section("monster", monster, 0x3B0000, 0x3B0000, [(0x3B0200, 0x3B16ED), (0x3B17CC, 0x3B2800)])
        for at, item in extra.items():
            old, new = self.raw(0x3B0000 + at), bytes(self.enc(f"Obteve {item}!{{key}}"))
            assert len(new) <= len(old), item
            self.put(0x3B0000 + at, new + b"\0")

    def build(self, story):
        assert not {0xEE, 0xFE, 0xFF} & {*SMALL_ACCENTS.values()}
        for ch, code in SMALL_ACCENTS.items():
            assert not any(self.rom[0x47FC0 + code * 16:0x47FC0 + code * 16 + 16]), ch
            self.put(0x47FC0 + code * 16, small_tile(SMALL_GLYPHS[ch]))
        self.menus(); self.fixed(); self.descriptions(); self.battle(story)
        return self.problems
