#!/usr/bin/env python3
"""Traffic scenes for both engines, and the comparison of their results.

convoy.py named > scenes.txt    hand-built choke points
convoy.py random > scenes.txt   60 maps nothing was tuned on
convoy.py check atlas.txt modern.txt
"""
import random, statistics, sys

W = H = 64

def field(): return [['.'] * W for _ in range(H)]
def wall(m, x, gaps):
    for y in range(H): m[y][x] = '#'
    for y in gaps: m[y][x] = '.'
def block(x, y, cols, n): return [(x + i % cols, y + i // cols) for i in range(n)]
def emit(name, m, cars):
    seen = set()
    for x, y, *_ in cars:
        assert m[y][x] == '.' and (x, y) not in seen, (name, x, y)
        seen.add((x, y))
    print(name, W, H, len(cars))
    for row in m: print(''.join(row))
    for c in cars: print(*c)

def named():
    for n in (1, 12, 24, 48):
        for k in range(2):
            m = field()
            emit(f'open-{n}-{k}', m, [(x, y, 52, 30 + 12 * k) for x, y in block(6 + k, 24, 6, n)])
    for gap in (1, 2, 3, 6):
        for n in (12, 24, 48):
            for k in range(2):
                m = field(); wall(m, 32, range(30, 30 + gap))
                emit(f'gate-{gap}-{n}-{k}', m, [(x, y, 50, 30) for x, y in block(18 - k, 26, 6, n)])
    for gap in (1, 2, 3, 4, 6):
        for n in (12, 24, 36):
            for k in range(2):
                m = field(); wall(m, 32, range(30, 30 + gap))
                emit(f'meet-{gap}-{n}-{k}', m,
                     [(x - k, y, 50, 30) for x, y in block(21, 27, 6, n)] +
                     [(x + k, y, 14, 30) for x, y in block(38, 27, 6, n)])
    for n in (12, 24, 36):
        for k in range(2):
            m = field()
            emit(f'cross-{n}-{k}', m, [(x, y, 54, 32) for x, y in block(6 + k, 29, 6, n)] +
                 [(x, y, 32, 54) for x, y in block(29, 6 + k, 6, n)])
    for gap in (2, 3):
        for k in range(2):
            m = field(); wall(m, 32, range(30, 30 + gap))
            plug = [(32 + j, 30 + i) for i in range(gap) for j in range(1 + k)]
            emit(f'plug-{gap}-{k}', m, [(x, y, 50, 30) for x, y in block(20, 27, 6, 18)] + [(x, y, x, y) for x, y in plug])
    for n in (12, 30):
        for k in range(2):
            m = field()
            for x in range(8, 56, 8): wall(m, x, range(2, 5) if (x // 8 + k) % 2 else range(58, 61))
            emit(f'snake-{n}-{k}', m, [(x, y, 60, 30) for x, y in block(1, 24, 5, n)])
    for seed in range(8):
        rng = random.Random(900 + seed); m = field()
        for _ in range(55):
            x, y, a, c = rng.randrange(12, 50), rng.randrange(2, 58), rng.randrange(1, 4), rng.randrange(1, 4)
            for j in range(c):
                for i in range(a): m[y + j][x + i] = '#'
        emit(f'ruins-{seed}', m, [(x, y, 57, 30) for x, y in block(2, 28, 5, 20)] + [(x, y, 5, 30) for x, y in block(56, 28, 5, 20)])

def flood(start, free, limit=W * H):
    queue, seen = [start], {start}
    for x, y in queue:
        if len(queue) >= limit: break
        for p in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if p in free and p not in seen: seen.add(p); queue.append(p)
    return queue[:limit]

def unseen():
    for seed in range(60):
        rng = random.Random(50000 + seed); m = field()
        for _ in range(rng.randrange(20, 75)):
            x, y, a, c = rng.randrange(1, 60), rng.randrange(1, 60), rng.randrange(1, 5), rng.randrange(1, 5)
            for j in range(c):
                for i in range(a): m[y + j][x + i] = '#'
        left = {(x, y) for y in range(H) for x in range(W) if m[y][x] == '.'}; ground = []
        while left:
            part = flood(min(left), left); left -= set(part)
            if len(part) > len(ground): ground = part
        cars, spare = [], set(ground)
        for _ in range(rng.choice((1, 2, 2, 3))):
            n = rng.choice((6, 12, 20, 30))
            while True:
                a, b = rng.choice(ground), rng.choice(ground)
                if max(abs(a[0] - b[0]), abs(a[1] - b[1])) >= 25 and a in spare: break
            block_ = flood(a, spare, n); spare -= set(block_)
            cars += [(*p, *b) for p in block_]
        emit(f'random-{seed}', m, cars)

def load(path):
    rows = {}
    for line in open(path):
        name, *v = line.split()
        rows[name] = [float(x) for x in v]
    return rows

def check(atlas, modern):
    a, b = load(atlas), load(modern)
    assert a.keys() == b.keys() and a, 'scene lists differ'
    kinds = list(dict.fromkeys(k.split('-')[0] for k in a))
    print('beats, A = Atlas, M = Modern; finish and factor count scenes that both complete')
    print('scene     runs  complete A/M  arrived A/M         finish A/M   finish over lone car A/M  longest wait A/M  overlap% A/M')
    worse = []
    for kind in kinds + ['all']:
        names = [k for k in a if kind == 'all' or k.split('-')[0] == kind]
        done = lambda r: [k for k in names if r[k][0] == r[k][1]]
        both = [k for k in names if k in done(a) and k in done(b)]
        total = lambda r, i: sum(r[k][i] for k in both)
        pair = lambda i, f=total: f'{f(a, i):.0f}/{f(b, i):.0f}'
        print(f'{kind:8} {len(names):5}  {len(done(a)):4}/{len(done(b)):<4}  '
              f'{sum(a[k][0] for k in names):.0f}/{sum(b[k][0] for k in names):.0f} of {sum(a[k][1] for k in names):.0f}'
              f'   {pair(2):>12}   {total(a, 2) / total(a, 8):.3f}/{total(b, 2) / total(b, 8):.3f}   '
              f'{max(a[k][4] for k in names):.0f}/{max(b[k][4] for k in names):.0f}   '
              f'{statistics.mean(a[k][5] for k in names):.2f}/{statistics.mean(b[k][5] for k in names):.2f}')
    for k in a:
        if a[k][0] < a[k][1]: worse.append(f'{k} atlas left {a[k][1] - a[k][0]:.0f} behind')
        elif b[k][0] == b[k][1] and a[k][2] / a[k][8] > 1.03 * b[k][2] / b[k][8]: worse.append(f'{k} {a[k][2] / a[k][8]:.2f} against {b[k][2] / b[k][8]:.2f} times a lone car')
    print(f'step P95 worst scene ms A/M {max(v[6] for v in a.values()):.2f}/{max(v[6] for v in b.values()):.2f}')
    print('behind Modern:', len(worse)); print('\n'.join('  ' + w for w in worse))
    return all(v[0] == v[1] for v in a.values())

if __name__ == '__main__':
    if sys.argv[1:] == ['named']: named()
    elif sys.argv[1:] == ['random']: unseen()
    elif len(sys.argv) == 4 and sys.argv[1] == 'check': sys.exit(0 if check(*sys.argv[2:]) else 1)
    else: sys.exit(__doc__)
