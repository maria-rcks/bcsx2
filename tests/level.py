#!/usr/bin/env python3
"""Plays the first level of a free game from its disc, from start to end, by looking at the game's memory.

usage: tests/level.py BCSX2 [--wait N] [--png FILE] [--wav FILE] [--talk]
  --wait N  stand still for N pictures first, so that everything in the level is somewhere else

The game is SuperTux 0.1.1 for the PS2 (GPL-2.0). It is fetched once into ~/games/st and isn't part of this
repository. The addresses are those of this one release.
"""
import argparse, hashlib, io, os, re, struct, subprocess, sys, urllib.request, zipfile

URL = "https://github.com/headshot2017/supertux-ps2/releases/download/v0.1.1a/supertux-ps2-cd.zip"
SUM = "27829aaf15efc44744c9e55b758407f4d96386d2707659e2995e821aa04da9e0"
# Through the menu and the story to the map, and into the level.
MENU = [(1500, 64), (1506, 0), (1600, 16384), (1606, 0), (1680, 16384), (1686, 0), (4900, 64), (4920, 0), (5000, 16384), (5006, 0)]
LEVEL_FROM = 5230
LEFT, RIGHT, RUN, JUMP = 128, 32, 32768, 16384
WORLD = 0x3FEE08  # World::current_

# How Tux moves, measured in the game. Speeds are in pixels per 10 ms, as the game has them.
STEP = 1.64  # what a picture takes in the game's time
# At a run he covers 224 pixels in 42 pictures, 3.25 a step, although single steps show up to 3.35.
GRAVITY, WALK, FAST, PUSH = 0.1, 2.32, 3.25, 0.03
JUMP_SLOW, JUMP_FAST = -5.2, -6.0
LIVES = 3
BOUNCE = -9.6  # in pixels per picture, the coin that leaps
AHEAD = 132


def disc():
    folder = os.path.expanduser("~/games/st")
    image = os.path.join(folder, "supertux.iso")
    if not os.path.exists(image):
        os.makedirs(folder, exist_ok=True)
        data = urllib.request.urlopen(URL).read()
        if hashlib.sha256(data).hexdigest() != SUM:
            sys.exit("the release isn't the one that this was written for")
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            name = next(n for n in z.namelist() if n.endswith("supertux.iso"))
            with open(image, "wb") as f:
                f.write(z.read(name))
    return image


class Level:
    """The map, read from the text files on the disc."""

    def __init__(self, image):
        data = open(image, "rb").read()
        at = data.index(b'"Welcome to Antarctica"')
        text = data[at : at + 80000].decode("latin1")
        self.width = int(re.search(r"\(width\s+(\d+)", text)[1])
        self.tiles = [int(x) for x in re.search(r"\(interactive-tm\s*([^)]*)\)", text)[1].split()]
        self.height = len(self.tiles) // self.width
        at = data.index(b'(tilegroup (name "Snow")')
        solid = set()
        for tile in re.split(r"\(tile\s", data[at : at + 21000].decode("latin1"))[1:]:
            number = re.search(r"\(id\s+(\d+)\)", tile)
            if number and "(solid #t)" in tile:
                solid.add(int(number[1]))
        self.solid = [t in solid for t in self.tiles]
        self.last = self.height - 1

    def hits(self, x, y, h):
        """Whether something solid is where Tux would be."""
        left, right = int(x + 1) >> 5, int(x + 30) >> 5
        solid, wide = self.solid, self.width
        row, end = max(0, int(y + 1) >> 5), min(self.last, int(y + h - 1) >> 5)
        while row <= end:
            if solid[row * wide + left] or solid[row * wide + right]:
                return True
            row += 1
        return False

    def floor(self, x, vx, y, h):
        """Whether there is ground to stop on, moving like this."""
        way = vx * abs(vx) / (2 * PUSH * 1.5) + (4 if vx > 0 else -4)
        row = min(self.last, int(y + h + 2) >> 5)
        a, b = sorted((x + 16, x + 16 + way))
        return all(self.solid[row * self.width + c] for c in range(int(a) >> 5, (int(b) >> 5) + 1))


class Game:
    def __init__(self, exe, image, more):
        presses = [x for at, b in MENU for x in ("--press", f"{at}:{b}")]
        self.run = subprocess.Popen(
            [exe, "--ask", str(LEVEL_FROM), "--seconds", "300", "--log", "--disc", image, *presses, *more],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, errors="replace")
        self.picture, self.saved = 0, False

    def next(self):
        for line in self.run.stdout:
            if line.startswith("savegame:"):
                self.saved = True
            if line.startswith("picture "):
                self.picture = int(line.split()[1])
                return True
        return False

    def say(self, line):
        self.run.stdin.write(line + "\n")
        self.run.stdin.flush()

    def read(self, *parts):
        self.say("read " + " ".join(f"{at:x} {n}" for at, n in parts))
        return [int(x, 16) for x in self.run.stdout.readline().split()]

    def end(self):
        """Ends the run as if its time were up, so that it writes its files."""
        self.say("end")
        self.run.stdout.read()
        self.run.wait()


def number(word):
    return struct.unpack("<f", struct.pack("<I", word))[0]


def look(game):
    """Tux and everything that moves."""
    world = game.read((WORLD, 1))[0]
    if world == 0:
        return None
    words = game.read((world, 0x46))
    f = [number(w) for w in words]
    tux = dict(x=f[5], y=f[6], h=f[10], dying=words[0x1B] == 1, vx=f[0x38], vy=f[0x39])
    foes, node = [], words[0x41]
    while node != world + 0x104 and node and len(foes) < 40:
        after, _, body = game.read((node, 3))
        b = game.read((body, 0x1B))
        if b[0xD] == 0:  # One that is dying does nothing any more.
            # Place, speed to the side, size.
            foes.append((body, number(b[1]), number(b[2]), number(b[0x19]) * STEP, number(b[5]), number(b[6])))
        node = after
    return tux, foes


def ahead(level, tux, foes, move, wait, hold, stop=999):
    """What becomes of Tux if he moves like this, jumps after `wait` pictures on the ground, holds on
    for `hold`, and lets go of the direction after `stop`."""
    x, y, vx, vy, h = tux["x"], tux["y"], tux["vx"], tux["vy"], tux["h"]
    way = 1 if move & RIGHT else -1 if move & LEFT else 0
    most = FAST if move & RUN else WALK
    held, stood, holding = tux["held"], 0 if tux["ready"] else -2, hold if tux["held"] and tux["vy"] < 0 else 0
    ground = level.hits(x, y + 2, h) and vy >= 0
    done = wait == 999
    good = []  # When and where he stood and could have stopped in time.
    for i in range(AHEAD):
        if i == stop:
            way = 0
        if holding:
            holding -= 1
        elif ground and hold and stood >= wait and stood >= 0 and not done and not held:
            vy, ground, holding, stood = JUMP_FAST if abs(vx) > WALK + 0.1 else JUMP_SLOW, False, hold, -2
            done = True
        elif ground:
            stood += 1
        jumping = holding > 0
        if held and not jumping and vy < 0:
            vy = 0.0
        held = jumping
        if way:
            vx = min(most, vx + PUSH * STEP) if way > 0 else max(-most, vx - PUSH * STEP)
        else:
            vx = max(0.0, vx - PUSH * STEP * 1.5) if vx > 0 else min(0.0, vx + PUSH * STEP * 1.5)
        there = x + vx * STEP
        if level.hits(there, y, h):
            vx = 0.0
        else:
            x = there
        if not ground or not level.hits(x, y + 2, h):
            ground = False
            vy += GRAVITY * STEP
            there = y + vy * STEP
            if level.hits(x, there, h):
                if vy > 0:
                    ground = True
                    there = (int(there + h) >> 5 << 5) - h
                    y = there if not level.hits(x, there, h) else y
                vy = 0.0
            else:
                y = there
        if ground and i % 4 == 0 and level.floor(x, vx, y, h):
            good.append((i, x))
        if y + h > level.height * 32 + 8:
            return (0, good[-1][1]) if good else (i - 2000, x)
        for path, eh in foes:
            if i >= len(path):
                continue
            ex, ey = path[i]
            if abs(ex - x) < (36 if i > 3 else 32) and y + h > ey + 2 and y < ey + eh:
                if vy > 1.0 and y + h < ey + 18:
                    vy = -2.0  # He lands on it, which it regrets.
                else:
                    # Before that he needs time to do something else.
                    early = [g for g in good if g[0] < i - 36]
                    return (0, early[-1][1]) if early else (i - 1000, x)
    return (0, good[-1][1]) if good else (-300, x)


def forecast(level, x, y, dx, dy, h):
    """Where an enemy will be: it walks, turns at walls and falls from ledges, or it leaps."""
    leaps, path = dy != 0, []
    for _ in range(AHEAD):
        path.append((x, y))
        if dx and level.hits(x + dx, y, h):
            dx = -dx
        x += dx
        if leaps or not level.hits(x, y + 2, h):
            dy += GRAVITY * STEP * STEP
            if dy > 0 and level.hits(x, y + dy, h):
                dy = BOUNCE if leaps else 0.0
            else:
                y += dy
    return path


PAUSE = 3  # pictures between two decisions
# Some walls are higher than a jump from standing: that reaches 141 pixels, one at full speed about 180. When
# he stands before one, he goes back so far for a run-up, which no plan of a single direction does. It takes 110
# pixels to get to full speed, and a jump is highest 175 pixels after its start.
RUN_UP = 320
STANDS = 60  # pictures without getting further, on the ground, until he does that
WAITS = 300  # the same with an enemy near, since then he may only wait for it to pass
TRIES = 3  # more than this, and something is wrong


def choose(level, tux, foes, plan):
    """The best plan from here: the direction, then when to jump, for how long, and when to stop."""
    ground = level.hits(tux["x"], tux["y"] + 2, tux["h"]) and tux["vy"] >= 0
    rising = tux["held"] and tux["vy"] < 0
    if ground:
        jumps = [(w, n, 999) for w in (0, 3, 6, 12, 18, 27, 36, 48) for n in (33, 15)] + [(0, 33, 45), (0, 33, 66), (0, 6, 999), (0, 0, 999), (0, 0, 9), (0, 0, 30)]
    elif rising:
        jumps = [(999, n, 999) for n in (33, 15, 6, 3)] + [(999, 33, 45), (999, 0, 999), (999, 0, 21)]
    else:
        jumps = [(w, n, 999) for w in (0, 3, 12) for n in (33, 12)] + [(0, 0, 999), (0, 0, 9), (0, 0, 30)]

    def worth(p):
        safe, x = ahead(level, tux, foes, *p)
        # As far as possible, and rather without a jump, but first of all alive.
        return safe, x - (6 if p[2] else 0)

    def sure(p):
        """Whether it also works when the jump comes a little later than planned. The game often takes two
        steps in one picture and none in the next, so a button may count one or two pictures late."""
        return not p[2] or p[1] == 999 or (ground and p[1] == 0) or all(worth((p[0], p[1] + n, p[2], p[3]))[0] == 0 for n in (1, 2, 4))

    ranked = sorted(((worth(p), p) for p in ((move, *jump) for move in (RIGHT | RUN, RIGHT, 0, LEFT) for jump in jumps)), reverse=True)
    best = next((p for w, p in ranked if w[0] == 0 and sure(p)), ranked[0][1])
    if plan:
        # What was begun goes on while it is good. Else he would put off the same jump again and again.
        move, wait, hold, stop = plan
        if wait == 0 and hold and tux["held"]:
            hold = max(0, hold - PAUSE) if rising else 0
            wait = 999 if rising else 0
        elif wait == 999:
            hold = max(0, hold - PAUSE)
        elif ground:
            wait = max(0, wait - PAUSE)
        old = move, wait, hold, stop - PAUSE if stop < 999 else stop
        if (hold or 0 < old[3] < 999) and worth(old)[0] == 0 and sure(old) and worth(best)[1] < worth(old)[1] + 90:
            best = old
    move, wait, hold, stop = best
    pressed = hold and (wait == 999 if rising else ground and wait == 0 and tux["ready"] and not tux["held"])
    return best, worth(best), (0 if stop <= 0 else move) | (JUMP if pressed else 0)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("exe")
    a.add_argument("--wait", type=int, default=0)
    a.add_argument("--png")
    a.add_argument("--wav")
    a.add_argument("--talk", action="count", default=0)
    o = a.parse_args()
    image = disc()
    level = Level(image)
    game = Game(os.path.abspath(o.exe), image, [x for k in ("png", "wav") if getattr(o, k) for x in ("--" + k, getattr(o, k))])
    before, buttons, begun, plan, stands, through = {}, 0, 0, None, 0, 0
    lost, down, back = [], False, 0
    furthest, since, target, again, begun_back = 0.0, 0, None, 0, 0
    end = "the run ended"
    while game.next():
        if through:
            if game.saved:
                back = back or game.picture
                if game.picture > back + 60:
                    end = ""
                    break
            if game.picture > through + 1500:
                end = "the level didn't end behind the goal"
                break
            game.say(f"hold {RIGHT if game.picture < through + 400 else 0}")
            continue
        seen = look(game)
        if seen is None:
            game.say("hold 0")
            continue
        tux, foes = seen
        begun = begun or game.picture
        if tux["dying"]:
            # Like anybody else he has some lives, and the game puts him back.
            if not down:
                lost.append(f"{tux['x']:.0f}, {tux['y']:.0f}")
            down, plan, buttons, before = True, None, 0, {}
            furthest, target = 0.0, None
            if len(lost) == LIVES:
                end = "no lives left"
                break
            game.say("hold 0")
            continue
        if down:
            down, begun = False, game.picture
        if game.picture > begun + o.wait + 6000:
            end = f"no way on from {tux['x']:.0f}, {tux['y']:.0f}"
            break
        if tux["x"] > 8800:
            # The game saves when it is back on the map. It did so before the level too.
            through, game.saved = game.picture, False
        moving = []
        for body, x, y, dx, w, h in foes:
            py, dy = before.get(body, (y, 0.0))
            # The game counts whole milliseconds, so single steps differ a little.
            dy = dy * 0.7 + (y - py) * 0.3
            before[body] = y, dy
            h = h or 32
            near = x - tux["x"]
            if abs(near) > 700:
                continue
            moving.append((forecast(level, x, y, dx, dy if abs(dy) > 0.5 else 0.0, h), h))
            if abs(dy) > 0.5:
                # Some fly instead, evenly up and down. He keeps clear of that way too, for a while.
                moving.append(([(x + dx * i, y + dy * i) for i in range(20)], h))
        tux["held"] = bool(buttons & JUMP)
        # The game ignores the button in the moment when he lands, until it is pressed again.
        stands = stands + 1 if tux["vy"] == 0 and level.hits(tux["x"], tux["y"] + 2, tux["h"]) else 0
        tux["ready"] = stands > 2
        if tux["x"] > furthest + 4 or game.picture < begun + 60 + o.wait:
            furthest, since = max(furthest, tux["x"]), game.picture
        patience = WAITS if any(abs(path[0][0] - tux["x"]) < 300 for path, _ in moving) else STANDS
        if target is None and game.picture > since + patience and stands > 2 and tux["vx"] == 0:
            again += 1
            begun_back = game.picture
            if again > TRIES:
                end = f"stopped {again} times, the last at {tux['x']:.0f}, {tux['y']:.0f}"
                break
            target, plan = tux["x"] - RUN_UP, None
        if target is not None and (tux["x"] <= target or game.picture > begun_back + 240 or ahead(level, tux, moving, LEFT, 999, 0)[0] < 0):
            # Far enough, or not further without danger. From here everything is as usual.
            target, plan, since = None, None, game.picture
        if game.picture < begun + 60 + o.wait:
            buttons = 0
        elif target is not None:
            buttons = LEFT
        elif (game.picture - begun) % PAUSE == 0:
            plan, (safe, x), buttons = choose(level, tux, moving, plan)
            if o.talk and (safe < 0 or game.picture % 60 == 0 or o.talk > 1):
                print(game.picture, f"{tux['x']:.0f},{tux['y']:.0f} v {tux['vx']:.2f},{tux['vy']:.2f}", safe, f"{x:.0f}", plan, buttons,
                      [(round(e[0][0][0] - tux["x"]), round(e[0][0][1])) for e in moving if abs(e[0][0][0] - tux["x"]) < 300], flush=True)
        game.say(f"hold {buttons}")
    game.end()
    print(f"the level is done, at picture {through}" if not end else f"FAILED: {end}", f"(took {again} run-ups)" if again else "", *(f"(fell or was hit at {at})" for at in lost))
    return 1 if end else 0


if __name__ == "__main__":
    sys.exit(main())
