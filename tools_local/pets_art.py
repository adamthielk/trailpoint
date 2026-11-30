"""Pixel art for the Pets game, drawn as text so it can be edited by eye.

  #  black      o  gray (dithered)     w  white (covers what's behind)
  e  eye (black; a dash when asleep)   .  see-through

Every sprite faces RIGHT; the game mirrors it to face left.

  python3 tools_local/pets_art.py preview   -> /tmp/pets_preview.png
  python3 tools_local/pets_art.py header    -> src/apps_local/pets/PetsSprites.h
"""
import sys

W, H = 24, 20

SPRITES = {
    # ---------------- dinos ----------------
    "trex": [
        "........................",
        "..............########..",
        ".............#wwwwwwww#.",
        ".............#wwwewwwww#",
        ".............#wwwwwwwww#",
        ".............#wwwww#####",
        ".............#wwwww#w#w.",
        "......#......#wwwwww###.",
        ".....#w#....#wwwwww#....",
        "....#ww#...#wwwwwww#....",
        "...#www#..#wwwwwwww##...",
        "..#wwww###wwwwwwww#ww#..",
        ".#wwwwwwwwwwwwwwww#.##..",
        "#wwwwwwwwwwwwwwwww#.....",
        "#www##wwwwwwwwwwww#.....",
        ".##..#wwwwwwwwwww#......",
        ".....##wwww##www#.......",
        "......#www#.#www#.......",
        "......#ww#..#ww#........",
        ".....####..####.........",
    ],
    "trike": [
        "........................",
        "........................",
        "...............####.....",
        "..............#oooo#....",
        ".............#oooooo#...",
        "............#oo#ooooo#..",
        "...........#oo##oooooo#.",
        "..........#oowwwwwwwww##",
        ".........#oowwwewwwwww#.",
        "..#####.#oowwwwwwwww###.",
        ".#wwwww##owwwwwwwwww#...",
        "#wwwwwwwwwwwwwwwwwww#...",
        "#wwwwwwwwwwwwwwwwww#....",
        "#wwwwwwwwwwwwwwwwww#....",
        ".#wwwwwwwwwwwwwwww#.....",
        "..#wwwwwwwwwwwwww#......",
        "...#ww#wwww#wwww#.......",
        "...#ww##ww##www#........",
        "...#ww#.#w#.#ww#........",
        "..####.###.####.........",
    ],
    "stego": [
        "........................",
        "........#....#..........",
        ".......#o#..#o#..#......",
        "......#ooo##ooo##o#.....",
        ".....#ooooooooooooo#....",
        "....#oo#o#ooo#oo#oo#....",
        "...##wwwwwwwwwwwwwww#...",
        "..#wwwwwwwwwwwwwwwwww#..",
        ".#wwwwwwwwwwwwwwwwwwww##",
        "#wwwwwwwwwwwwwwwwwwewww#",
        "#wwwwwwwwwwwwwwwwwwwwww#",
        "#ww#wwwwwwwwwwwwwwww###.",
        ".##.#wwwwwwwwwwwwww#....",
        "#.#..#wwwwwwwwwwww#.....",
        ".#....#ww##wwww##w#.....",
        "......#ww#.#ww#.#w#.....",
        "......#ww#.#ww#.#w#.....",
        ".....####.####.###......",
        "........................",
        "........................",
    ],
    "brachio": [
        "..................####..",
        ".................#wwww#.",
        ".................#wwewww",
        ".................#wwwww#",
        "................#wwww##.",
        "................#www#...",
        "...............#www#....",
        "...............#www#....",
        "..............#www#.....",
        "..............#www#.....",
        ".....########.#www#.....",
        "...##wwwwwwww##www#.....",
        "..#wwwwwwwwwwwwwww#.....",
        ".#wwwwwwwwwwwwwwww#.....",
        "#wwwwwwwwwwwwwwwww#.....",
        "#w#wwwwwwwwwwwwww#......",
        "#.#ww##wwwwww##ww#......",
        "...#ww#.#ww#.#ww#.......",
        "...#ww#.#ww#.#ww#.......",
        "..####.####.####........",
    ],
    # ---------------- dogs ----------------
    "lab": [
        "........................",
        "........................",
        "...............######...",
        "..............#wwwwww#..",
        ".............#wwwwewww#.",
        ".............#wwwwwwwww#",
        ".............##wwwwww###",
        "............#oo#wwwww#..",
        "............#oo#wwww#...",
        ".#..........#oo#www#....",
        "#w#..........##wwww#....",
        ".#w#.#########wwwww#....",
        "..#w#wwwwwwwwwwwwww#....",
        "...#wwwwwwwwwwwwwww#....",
        "...#wwwwwwwwwwwwww#.....",
        "....#wwwwwwwwwwwww#.....",
        "....#ww#####www#ww#.....",
        "....#ww#....#ww#ww#.....",
        "....#ww#....#ww#ww#.....",
        "...####....######.......",
    ],
    "corgi": [
        "........................",
        "...............#...#....",
        "..............#w#.#w#...",
        "..............#ww#ww#...",
        ".............#wwwwwww#..",
        ".............#wwwewwww#.",
        ".............#wwwwwwwww#",
        "..............#wwwww####",
        ".............#wwwwww#...",
        "...##........#wwwww#....",
        "..#ww#########wwwww#....",
        "...#wwwwwwwwwwwwwwww#...",
        "...#ooowwwwwwwwwwwww#...",
        "...#oooooowwwwwwwwww#...",
        "....#ooooooooooooww#....",
        ".....##############.....",
        ".....#w#.#w#..#w#.#w#...",
        ".....###.###..###.###...",
        "........................",
        "........................",
    ],
    "doxie": [
        "........................",
        "........................",
        "........................",
        "........................",
        "...............#####....",
        "..............#wwwww#...",
        ".............##wwewww#..",
        "............#oo#wwwwww#.",
        "............#oo#wwwww###",
        "............#oo#wwwww#..",
        ".##..........##wwwww#...",
        "#ww###########wwwwww#...",
        ".#wwwwwwwwwwwwwwwwww#...",
        "..#wwwwwwwwwwwwwwwww#...",
        "..#wwwwwwwwwwwwwwww#....",
        "...#wwwwwwwwwwwwwww#....",
        "...###############......",
        "...#w#.#w#....#w#.#w#...",
        "...###.###....###.###...",
        "........................",
    ],
    "husky": [
        "........................",
        "..............#....#....",
        ".............#w#..#w#...",
        ".............#ow#.#ow#..",
        ".............#oooooooo#.",
        ".............#ooowwewo#.",
        "..#..........#owwwwwww##",
        ".#o#.........#owwwww####",
        ".#oo#.........#owwwww#..",
        ".#ooo#........#owwww#...",
        "..#ooo#########owwww#...",
        "...#oooooooooooowwww#...",
        "...#ooooooooooowwwww#...",
        "...#wwwwwwwwwwwwwwww#...",
        "....#wwwwwwwwwwwwww#....",
        "....#ww#######ww#ww#....",
        "....#ww#.....#ww#ww#....",
        "....#ww#.....#ww#ww#....",
        "...####.....######......",
        "........................",
    ],
    # ---------------- extras ----------------
    "egg": [
        "........................",
        "........................",
        ".........######.........",
        "........#wwwwww#........",
        ".......#wwwwwwww#.......",
        "......#wwoowwwwww#......",
        "......#wwoowwwwww#......",
        ".....#wwwwwwwwoow#......",
        ".....#wwwwwwwwoow#......",
        ".....#wwwwwwwwwwww#.....",
        ".....#wooowwwwwwww#.....",
        ".....#wooowwwwwwww#.....",
        ".....#wwwwwwwoowww#.....",
        ".....#wwwwwwwoowww#.....",
        "......#wwwwwwwwww#......",
        "......#wwwwwwwwww#......",
        ".......#wwwwwwww#.......",
        "........########........",
        "........................",
        "........................",
    ],
}

# small things drawn in rooms (16 x 12)
PROPS = {
    "poop": [
        "......#.........",
        ".....#o#........",
        "....#ooo#.......",
        "...#ooooo#......",
        "..#ooooooo#.....",
        ".#ooooooooo#....",
        "#ooooooooooo#...",
        ".###########....",
    ],
    "heart": [
        ".##...##........",
        "#ww#.#ww#.......",
        "#wwww#ww#.......",
        "#wwwwwww#.......",
        ".#wwwww#........",
        "..#www#.........",
        "...#w#..........",
        "....#...........",
    ],
    "bone": [
        "##........##....",
        "#w#......#w#....",
        ".#w######w#.....",
        ".#wwwwwwww#.....",
        "#w#......#w#....",
        "##........##....",
    ],
    "meat": [
        "....######......",
        "...#oooooo#.....",
        "..#oooooooo#....",
        "..#oooooooo#....",
        "...#oooooo#.....",
        "....###w##......",
        ".......#w#......",
        "......#www#.....",
        "......##.##.....",
    ],
    "ball": [
        "...####.........",
        "..#wwoo#........",
        ".#wwoooo#.......",
        ".#woooow#.......",
        ".#ooooww#.......",
        "..#ooww#........",
        "...####.........",
    ],
}

def _eyes(rows):
    g = [list(r) for r in rows]
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c != "e": continue
            for dx, dy in ((1, 0), (0, 1), (1, 1)):
                if y + dy < len(g) and x + dx < len(g[0]) and g[y + dy][x + dx] == "w": g[y + dy][x + dx] = "e"
    return ["".join(r) for r in g]

for _k in SPRITES: SPRITES[_k] = _eyes(SPRITES[_k])

def preview():
    from PIL import Image
    S = 8
    allsp = list(SPRITES.items()) + list(PROPS.items())
    cols = 5
    rows = (len(allsp) + cols - 1) // cols
    img = Image.new("L", (cols * (W + 2) * S, rows * (H + 2) * S), 230)
    px = img.load()
    for k, (name, rowsx) in enumerate(allsp):
        ox, oy = (k % cols) * (W + 2) * S + S, (k // cols) * (H + 2) * S + S
        for y, r in enumerate(rowsx):
            for x, c in enumerate(r):
                for dy in range(S):
                    for dx in range(S):
                        v = None
                        if c in "#e": v = 0
                        elif c == "w": v = 255
                        elif c == "o": v = 0 if ((ox + x * S + dx) // 2 + (oy + y * S + dy) // 2) % 2 == 0 else 255
                        if v is not None: px[ox + x * S + dx, oy + y * S + dy] = v
    img.save("/tmp/pets_preview.png")
    print("wrote /tmp/pets_preview.png")

def header():
    out = ["#pragma once", "", "// Generated by tools_local/pets_art.py from the drawings there. Edit those, not this.", "",
           "#include <cstdint>", "", "namespace pets {", "",
           f"constexpr int kSpriteW = {W};", f"constexpr int kSpriteH = {H};", ""]
    for name, rows in SPRITES.items():
        assert len(rows) == H and all(len(r) == W for r in rows), name
        out.append(f"inline constexpr const char* kSprite_{name}[{H}] = {{")
        out += [f'    "{r}",' for r in rows]
        out.append("};")
    out.append("")
    for name, rows in PROPS.items():
        w = len(rows[0]); assert all(len(r) == w for r in rows), name
        out.append(f"inline constexpr const char* kProp_{name}[{len(rows)}] = {{")
        out += [f'    "{r}",' for r in rows]
        out.append("};")
        out.append(f"constexpr int kProp_{name}_h = {len(rows)};")
    out += ["", "}  // namespace pets", ""]
    open("src/apps_local/pets/PetsSprites.h", "w").write("\n".join(out))
    print("wrote src/apps_local/pets/PetsSprites.h")

if __name__ == "__main__":
    {"preview": preview, "header": header}[sys.argv[1] if len(sys.argv) > 1 else "preview"]()
