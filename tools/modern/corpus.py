"""Frozen synthetic inputs. Neither engine participates in their generation."""
import random
from collections import deque

W, H = 48, 36
PAIRS = [(2, 2, 45, 33), (45, 3, 2, 32), (1, 16, 46, 20), (23, 34, 25, 1)]


def reachable(board, source):
    seen = {source}
    queue = deque(seen)
    while queue:
        x, y = queue.popleft()
        for a, b in [(x-1, y), (x+1, y), (x, y-1), (x, y+1)]:
            if 0 <= a < W and 0 <= b < H and board[b][a] == '.' and (a, b) not in seen:
                seen.add((a, b))
                queue.append((a, b))
    return seen


def generate(seed):
    rng = random.Random(61203 + seed)
    family = (seed-1) % 4
    while True:
        board = [['.'] * W for _ in range(H)]

        def bar(x, y, w, h):
            for j in range(y, min(H, y+h)):
                for i in range(x, min(W, x+w)):
                    board[j][i] = '#'
        pick = rng.randrange
        if family == 0:
            for _ in range(24):
                bar(pick(4, 43), pick(2, 31), pick(2, 8), pick(2, 9))
        elif family == 1:
            for k in range(6):
                x = 5 + k*7 + pick(3)
                opening = pick(2, 12) if k % 2 else pick(21, 31)
                gap = pick(2, 6)
                width = pick(1, 4)
                bar(x, 0, width, opening)
                bar(x, opening+gap, width, H)
        elif family == 2:
            for _ in range(300):
                bar(pick(W), pick(H), 1, 1)
        else:
            for y in (3, 20):
                for x in (4, 18, 32):
                    for a, b, w, h in [(x,y,11,1), (x+10,y,1,12), (x,y+11,11,1), (x,y,1,12)]:
                        bar(a,b,w,h)
                    for _ in range(2):
                        edge = pick(4)
                        for i in range(3):
                            t = 4+i
                            board[y+[0,t,11,t][edge]][x+[t,10,t,0][edge]] = '.'
                    bar(x+pick(3,7), y+pick(3,7), 2, 2)
        points = [p for a,b,c,d in PAIRS for p in ((a,b), (c,d))]
        for x,y in points:
            board[y][x] = '.'
        if set(points) <= reachable(board, points[0]):
            return [''.join(row) for row in board]


if __name__ == '__main__':
    for i in range(1, 101):
        print(i, W, H, len(PAIRS))
        print(*generate(i), sep='\n')
        for query in PAIRS:
            print(*query)
