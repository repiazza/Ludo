"""Independent replay of a timeout-driven LAN/AI pair."""
import re
import sys
from pathlib import Path
from collections import Counter

colors = "BGYR"
pieces = {c+str(i): -1 for c in colors for i in range(1, 5)}
stats = {c: Counter() for c in colors}
path = Path(sys.argv[1])
lan = path.read_text()
ai = path.with_suffix(".ai.log").read_text()
assert 'RESULT=FINISHED' in lan and '[Result "FINISHED"]' in ai
assert '[RiskWeight "0.750000"]' in ai
decisions = iter(re.findall(r'MOVE=(\d+) PLAYER=(.) DICE=(.) .*?SELECTED=(\w+)', ai, re.S))
player, sixes = 'B', 0

def cell(piece):
    pos = pieces[piece]
    return (pos + 13 * "GYRB".index(piece[0])) % 52 if 0 <= pos <= 50 else None

def name(pos):
    if pos == -1: return 'B'
    if pos == 56: return 'F'
    return f'H{pos-50}' if pos > 50 else f'{pos:02}'

events = re.findall(r'^(\d+)\. (.+)$', lan, re.M)
for n, (idx, text) in enumerate(events, 1):
    assert int(idx) == n
    c, num, value, tail = re.fullmatch(r'([BGYR])([1-4]?)\[([1-6])\](.+)', text).groups()
    assert c == player
    d = int(value)
    s = stats[c]
    s["ROLLS"] += 1
    s["SIXES"] += d == 6
    s["TIMEOUT_ROLLS"] += c == "B"
    sixes = sixes + 1 if d == 6 else 0
    legal = [k for k, v in pieces.items() if k[0] == c and (d == 6 if v < 0 else v+d <= 56)]
    extra = False
    if sixes == 3 or not legal:
        assert not num
        s["THIRD_SIXES" if sixes == 3 else "NO_MOVES"] += 1
        expected = "!6" if sixes == 3 else "--"
    else:
        k = c+num
        assert k in legal and next(decisions) == (idx, c, value, k)
        s["MOVES"] += 1
        s["TIMEOUT_MOVES"] += c == "B"
        old = pieces[k]
        pieces[k] = dest = 0 if old < 0 else old + d
        expected = name(old)+">"+name(dest)
        spot = cell(k)
        others = [p for p in pieces if p != k and cell(p) == spot]
        safe = spot is None or spot % 13 in (0, 8)
        capture = not safe and len(others) == 1 and others[0][0] != c
        if capture:
            victim = others.pop()
            pieces[victim] = -1
            expected += "x"+victim
            s["CAPTURES"] += 1
            stats[victim[0]]["CAPTURED"] += 1
        if dest != 56 and (safe or others): expected += "*"
        s["FINISHED"] += dest == 56
        extra = capture or dest == 56 or d == 6
        if (capture or dest == 56) and sixes < 2: sixes = 0
        if s["FINISHED"] == 4:
            assert n == len(events) and "WINNER="+c in lan and f'[Winner "{c}"]' in ai
            expected += "#"
        elif extra: expected += "+"
    assert tail == expected + ("@" if c == "B" else ""), (idx, tail, expected)
    if not extra:
        sixes = 0
        player = colors[(colors.index(player)+1)%4]
assert next(decisions, None) is None and "#" in events[-1][1]
for c in colors:
    fields = re.search(r'^'+c+r' (ROLLS=.*)$', lan, re.M).group(1).split()
    assert len(fields) == 10
    for field in fields:
        key, val = field.split("=")
        assert stats[c][key] == int(val), (c, key)
print(len(events), "lançamentos, decisões e totais conferidos")
