#!/usr/bin/env python3
"""The confirmed 334925 -> 337337 address set that retarget.py, pins.py and verify_data.py share.

Agent material for the 2026-12-09 retarget. Not a repo tool, not in the build gate.

An old (334925) RVA is CONFIRMED, and so rewritten, when it is not on the deny list and
  * map_all.json / map_extra_raw.json say code IDENTICAL or RELOC-ONLY, or data XREF-EXACT; or
  * sig_resolve.txt (tools/hook_signatures.py resolve of the 334925 table against the 337337 exe) answers it and
    sig_check.txt does not flag it WRONG or UNRESOLVED; or
  * it is one of the explicit resolver answers in RESOLVER_OVERRIDES (the light grid data globals, whose map
    bracket answers are wrong, and the pointer-search data cells the bracket map left open).
Everything else (CHANGED, NOT-FOUND, AMBIGUOUS, VTABLE-SEARCH, XREF-BRACKET without a resolver answer) stays at its
334925 value.  The deny list wins over every other source.

    python .agents/build-337337/confirmed.py     writes confirmed_map.json and prints the counts
"""
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent

# Explicit resolver answers (task brief): the light grid globals, the data cells found by pointer search.
RESOLVER_OVERRIDES = {
    0x5E73F7E: 0x5F38F80, 0x5E73F80: 0x5F38FA8, 0x5E73F90: 0x5F38F7C, 0x5E73F94: 0x5F38F84,
    0x5E73F98: 0x5F38F88, 0x5F2A652: 0x5FEFD14,
    0x4E27438: 0x4ED58F0, 0x4E27440: 0x4ED58F8, 0x4E27600: 0x4ED5AB8,
    0x52EB4F8: 0x539DBC8, 0x52EC240: 0x539E910, 0x52EC248: 0x539E918,
    0x5552000: 0x5609C90, 0x559CF58: 0x56554A8,
    0x58B250: 0x58DAB0, 0x592344: 0x594B64, 0x59234E: 0x594B6E, 0x4311C00: 0x439C820,
    0xF83630: 0xFADEE0, 0x19B3F40: 0x19EC760,
}

# Not touched, whatever the map says: the kinematic evaluator/builder family, the Galaxy Map pointer sites, and the
# addresses nothing confirmed.  (lo, hi) inclusive ranges and single values.
DENY_RANGES = [
    (0x42B7000, 0x42B7FFF),     # every 0x42B7xxx site (the builder body and its sites)
    (0x431DD7D, 0x431DE94),     # the rig-veto unit
]
DENY_SINGLE = {
    0x42B6BE0, 0x42E2150, 0x42E2170, 0x431DC40,
    0x3B91EE9, 0x3AF92A7, 0x19B3FD5, 0x19B4059,
    0x5EA0C78, 0x5EA63E9, 0x60211F8, 0x55956B0,
}


def denied(rva):
    return rva in DENY_SINGLE or any(lo <= rva <= hi for lo, hi in DENY_RANGES)


def _status_ok(e):
    return (e['kind'] == 'code' and e['status'] in ('IDENTICAL', 'RELOC-ONLY')) or \
           (e['kind'] == 'data' and e['status'] == 'XREF-EXACT')


def _entries(name):
    p = HERE / name
    return json.loads(p.read_text()) if p.exists() else []


def _resolver():
    ans = {}
    for ln in (HERE / 'sig_resolve.txt').read_text().splitlines():
        m = re.match(r'^0x([0-9A-F]+)\s+(?:code|data)\s+0x([0-9A-F]+)\s+\(', ln)
        if m:
            ans[int(m.group(1), 16)] = int(m.group(2), 16)
    return ans


def _flagged():
    bad = set()
    for ln in (HERE / 'sig_check.txt').read_text().splitlines():
        m = re.match(r'^(?:WRONG|UNRESOLVED) 0x([0-9A-F]+)', ln)
        if m:
            bad.add(int(m.group(1), 16))
    return bad


def build():
    """(confirmed old->new for old != new, every old key seen, why[old] source text, left[old] reason)."""
    conf, why, left, seen = {}, {}, {}, set()
    for src in ('map_all.json', 'map_extra_raw.json'):
        for e in _entries(src):
            old = int(e['rva'], 16)
            seen.add(old)
            new = int(e['new_rva'], 16) if e.get('new_rva') else None
            if new is not None and _status_ok(e):
                conf.setdefault(old, new)
                why.setdefault(old, '%s %s' % (src.split('.')[0], e['status']))
            else:
                left.setdefault(old, '%s %s' % (src.split('.')[0], e['status']))
    res, flagged = _resolver(), _flagged()
    for old, new in res.items():
        seen.add(old)
        if old not in conf and old not in flagged:
            conf[old] = new
            why[old] = 'resolver'
            left.pop(old, None)
    for old, new in RESOLVER_OVERRIDES.items():
        seen.add(old)
        conf[old] = new
        why[old] = 'resolver (explicit)'
        left.pop(old, None)
    for old in list(conf):
        if denied(old):
            left[old] = 'deny list (map/resolver said 0x%X)' % conf.pop(old)
            why.pop(old, None)
    for old in seen:
        if denied(old) and old not in left:
            left[old] = 'deny list'
    conf = {o: n for o, n in conf.items() if o != n}
    return conf, seen, why, left


if __name__ == '__main__':
    conf, seen, why, left = build()
    out = [{'old': '0x%X' % o, 'new': '0x%X' % n, 'by': why[o]} for o, n in sorted(conf.items())]
    (HERE / 'confirmed_map.json').write_text(json.dumps(out, indent=1))
    print('confirmed (moved):', len(conf), ' left:', len(left), ' seen:', len(seen))
    import collections
    print(collections.Counter(why.values()))
    print('min confirmed key: 0x%X' % min(conf))
