# Builds assets/level1.map (the gameplay level) from small building blocks.
# Run from the repo root:  python3 tools/make_level.py
# Map format (same as Project 2): dictionary 2 = tiles with a collision box.
# Letters not in the dictionary are game objects that main.cpp creates (see LoadLevel).
ROWS, COLS = 14, 640
GROUND = 10  # row of the grass surface
grid = [['.'] * COLS for _ in range(ROWS)]

def put(r, c, ch):
    if 0 <= r < ROWS and 0 <= c < COLS:
        grid[r][c] = ch

def ground(c0, c1, top=GROUND):
    for c in range(c0, c1):
        put(top, c, 'g')
        for r in range(top + 1, ROWS):
            put(r, c, 'd')

def water(c0, c1):          # a pit with water in it (falling in = lose a life)
    for c in range(c0, c1):
        put(GROUND + 2, c, 'w')
        put(GROUND + 3, c, 'W')

def lava(c0, c1):           # a pit with lava (touching it = lose a life)
    for c in range(c0, c1):
        put(GROUND + 2, c, 'l')
        put(GROUND + 3, c, 'L')

def platform(r, c0, c1):
    for c in range(c0, c1):
        put(r, c, 'p')

def column(c, top, bottom=GROUND - 1, ch='b'):
    for r in range(top, bottom + 1):
        put(r, c, ch)

def gems(r, c0, c1, step=1):
    for c in range(c0, c1, step):
        put(r, c, '*')

# 1. start: flat ground, a few gems, first slime
ground(0, 42)
put(GROUND - 1, 3, 'P')
put(GROUND - 1, 1, 't'); put(GROUND - 1, 8, 'v'); put(GROUND - 1, 15, 'v')
gems(GROUND - 1, 10, 16)
column(20, GROUND - 2)            # small step to jump over
gems(GROUND - 4, 19, 22)
put(GROUND - 1, 28, 'e')
gems(GROUND - 1, 32, 38, 2)
put(GROUND - 1, 40, 't')

# 2. platforms over water, with bees
water(42, 76)
platform(8, 45, 49); gems(7, 45, 49)
platform(7, 52, 56); put(5, 54, 'f')
platform(8, 59, 63); gems(7, 59, 63)
platform(6, 66, 69); put(5, 67, 'h')
platform(8, 71, 75); put(4, 70, 'f')
ground(76, 96)
put(GROUND - 1, 80, 'c')          # checkpoint 1
put(GROUND - 1, 86, 'e'); put(GROUND - 1, 92, 'e')
gems(GROUND - 1, 84, 95, 2)

# 3. spike pit between two box towers, with a ledge in the middle
for c in range(96, 104):
    put(GROUND, c, 'x')
    for r in range(GROUND + 1, ROWS):
        put(r, c, 'd')
ground(96, 97); ground(103, 104)
column(96, GROUND - 2); column(103, GROUND - 2)
platform(6, 99, 101)
gems(5, 99, 101)
ground(104, 132)
put(GROUND - 1, 106, 'v'); put(GROUND - 1, 112, 'e'); put(GROUND - 1, 118, 'e')
platform(7, 114, 120); gems(6, 114, 120)
put(GROUND - 1, 125, 'e'); put(GROUND - 1, 130, 't')

# 4. stairs and slimes
for i, c in enumerate(range(132, 140)):
    ground(c, c + 1, GROUND - i // 2)
ground(140, 150, GROUND - 4)
put(GROUND - 5, 143, 'e'); gems(GROUND - 6, 141, 149, 2)
water(150, 154)
ground(154, 172)
put(GROUND - 1, 156, 'c')         # checkpoint 2
for c in range(160, 170, 3):
    put(GROUND - 1, c, 'e')
gems(GROUND - 3, 159, 171, 2)

# 5. dash gaps (too wide to jump, need jump + C dash)
lava(172, 180)
ground(180, 186)
put(GROUND - 1, 183, 'h')
lava(186, 195)
ground(195, 204)
gems(GROUND - 3, 174, 179); gems(GROUND - 3, 188, 194)
lava(204, 213)
ground(213, 226)
put(GROUND - 1, 216, 'c')         # checkpoint 3
put(GROUND - 1, 222, 'e')

# 6. tower: climb the platforms, gems at the top, drop down the other side
ground(226, 262)
platform(8, 229, 232); platform(6, 233, 236); platform(4, 229, 232)
platform(3, 234, 240); gems(2, 234, 237); put(2, 238, 'k')   # key 1 at the top
column(241, 3, GROUND - 1, 'b')
platform(4, 243, 247); platform(6, 248, 252); put(5, 250, 'f')
for c in range(244, 260, 4):
    put(GROUND - 1, c, 'e')
put(GROUND - 1, 255, 'v')
gems(GROUND - 1, 252, 260, 2)

# 7. bee gauntlet over spikes and water
water(262, 270)
platform(8, 264, 268)
ground(270, 276)
put(GROUND - 1, 272, 'c')         # checkpoint 4
for c in range(276, 300):
    put(GROUND, c, 'x')
    for r in range(GROUND + 1, ROWS):
        put(r, c, 'd')
platform(7, 278, 281); platform(6, 284, 287); platform(7, 290, 293); platform(6, 296, 299)
put(4, 280, 'f'); put(3, 286, 'f'); put(4, 292, 'f')
gems(5, 278, 281); gems(4, 284, 287); gems(5, 290, 293); gems(4, 296, 299)
ground(300, 310)
lava(310, 316)
platform(7, 312, 314)

# 8. box towers: wall jump up between two tall towers to reach key 2
ground(316, 400)
for c, h in [(322, 2), (326, 3), (330, 2)]:
    column(c, GROUND - h)
put(GROUND - 1, 324, 'e'); put(GROUND - 1, 328, 'e'); put(GROUND - 1, 334, 'e')
gems(GROUND - 4, 321, 332, 2)
column(340, 2, GROUND - 3); column(344, 2, GROUND - 3)  # two hanging walls: jump up,
put(3, 342, 'k')                              # then wall jump up to key 2
gems(GROUND - 1, 341, 344); gems(6, 341, 344)
put(GROUND - 1, 348, 'c')                     # checkpoint 5
for c in range(352, 396, 6):
    put(GROUND - 1, c, 'e')
platform(7, 356, 362); platform(5, 366, 372); platform(7, 378, 384)
put(4, 369, 'f'); gems(6, 356, 362); gems(4, 366, 372); gems(6, 378, 384)
put(GROUND - 1, 390, 'h')

# 9. the lake: small ledges over water, bees, key 3 high above the middle
water(400, 452)
for c, r in [(403, 8), (408, 7), (413, 8), (418, 6), (423, 7), (428, 5), (433, 7), (438, 8),
             (443, 7), (448, 8)]:
    platform(r, c, c + 2)
    put(r - 1, c, '*')
put(4, 410, 'f'); put(3, 420, 'f'); put(4, 431, 'f'); put(3, 441, 'f')
platform(3, 427, 430); put(2, 428, 'k')       # key 3
ground(452, 470)
put(GROUND - 1, 455, 'c')                     # checkpoint 6
put(GROUND - 1, 460, 'e'); put(GROUND - 1, 466, 'e')

# 10. lava steps: up and down over lava, needs dashes
lava(470, 520)
for i, c in enumerate(range(472, 518, 6)):
    top = GROUND - (1 + (i % 3))
    ground(c, c + 2, top)
    for r in range(top + 1, ROWS - 2):
        put(r, c, 'd'); put(r, c + 1, 'd')
    gems(top - 2, c, c + 2)
put(4, 486, 'f'); put(4, 504, 'f')
ground(520, 640)
put(GROUND - 1, 524, 'c')                     # checkpoint 7

# 11. final run to the flag (needs all 3 keys)
for c in range(530, 600, 5):
    put(GROUND - 1, c, 'e')
gems(GROUND - 3, 530, 600, 2)
column(560, GROUND - 2); column(561, GROUND - 3); column(562, GROUND - 2)
platform(6, 575, 580); put(5, 577, 'f')
put(GROUND - 1, 612, 'X'); put(GROUND - 1, 618, 'F')
put(GROUND - 1, 614, 't'); put(GROUND - 1, 622, 't')

T = 'spritesheet-tiles-default.png'
dictionary = [
    # letter sheet x y w h   collision box (relative to the tile)
    ('g', T, 384, 320, 64, 64, 0, 0, 64, 64),   # grass top
    ('d', T, 192, 384, 64, 64, 0, 0, 64, 64),   # dirt
    ('p', T, 64, 320, 64, 64, 0, 0, 64, 40),    # stone ledge
    ('b', T, 0, 0, 64, 64, 0, 0, 64, 64),       # box
    ('x', T, 640, 512, 64, 64, 6, 34, 52, 30),  # spikes (damage)
    ('l', T, 0, 192, 64, 64, 0, 30, 64, 34),    # lava top (damage)
    ('L', T, 0, 256, 64, 64, 0, 0, 64, 64),     # lava (damage)
]
with open('assets/level1.map', 'w') as f:
    f.write('dictionary 2\n')
    for d in dictionary:
        f.write(' '.join(str(v) for v in d) + '\n')
    f.write(f'map origin 0 0 tile 64 64 size {COLS} {ROWS}\n')
    for row in grid:
        f.write(''.join(row) + '\n')
print('keys:', sum(r.count('k') for r in grid), 'gems:', sum(r.count('*') for r in grid), 'slimes:', sum(r.count('e') for r in grid),
      'bees:', sum(r.count('f') for r in grid))
