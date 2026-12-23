#!/usr/bin/env python3
"""Plays every enemy wave of the game with and without respawn = limited (runtime/respawn.c).

usage: respawn_sim.py <disc.cue> <respawn_test program> <empty work folder>

Reads LEVELA.JDC and LEVELB.JDC from your own disc, patches a copy with respawn_test, then runs
the game's own SpawnCommander bytecode in a small interpreter: each wave gets ten minutes in
which every enemy is killed a second after it appears (ASH_HEALTH=20 plays them with a hurt Ash). Then the room is saved, left, entered
again and given ten more minutes. Exits with 1 if anything but the endless enemy waves changes."""
import concurrent.futures, functools, os, struct, subprocess, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from extract_disc import Disc

class JDC:                                        # layout: TECHNICAL_NOTES.md, section 16
    def __init__(s, path):
        b = s.b = open(path, "rb").read()
        nf, nm, nc, code, strings, _, s.npool = struct.unpack_from("<7I", b, 0)
        mo = 0x38 + code; fo = mo + nm * 24; co = fo + nf * 8; s.st = co + nc * 20; s.po = s.st + strings
        s.meth = [struct.unpack_from("<HHI6HI", b, mo + i * 24) for i in range(nm)]
        s.cls = [struct.unpack_from("<10H", b, co + i * 20) for i in range(nc)]
        s.owner = {i: c for c in s.cls for i in range(c[4], c[4] + c[6])}
        s.byname = {s.name(i): i for i in range(nm)}
    def text(s, o): return s.b[s.st + o:s.b.index(b"\0", s.st + o)].decode("latin-1")
    def name(s, i): return "%s.%s%s" % (s.text(s.owner[i][0]), s.text(s.meth[i][0]), s.text(s.meth[i][1]))
    def pool(s, cls, k):
        d = struct.unpack_from("<H", s.b, s.po + 2 * (cls[1] + k))[0]
        return struct.unpack_from("<I", s.b, s.po + 2 * s.npool + 4 * d)[0]

class Thing(dict):                                # any object: unset fields read as 0
    def __missing__(s, k): return 0

SC = "SpawnCommander."
HEALTH = int(os.environ.get("ASH_HEALTH", "100"))
class VM:
    def __init__(s, j):
        s.j = j; s.now = 1000; s.stat = {}; s.stream = []; s.spawned = [0] * 6; s.scene = None; s.budget = 0
        s.run(j.byname[SC + "<clinit>()V"], [])
        s.run(j.byname[SC + "spawnSceneInit()V"], [])
        i = j.byname["Ash.initialize()V"]; o = 0x38 + j.meth[i][9]; ash = Thing()   # some rooms look at Ash's health
        for at in (373, 379): ash[j.pool(j.owner[i], j.b[o + at + 1] << 8 | j.b[o + at + 2])] = HEALTH   # health, maximum health
        i = j.byname[SC + "spawn(IILGenericNpc;I)Z"]; o = 0x38 + j.meth[i][9] + 394
        s.stat[j.pool(j.owner[i], j.b[o + 1] << 8 | j.b[o + 2])] = ash
    def call(s, i, args):
        n = s.j.name(i); short = n.split("(")[0]
        if short == "ed/base/EDSystem.getMilliseconds": return s.now
        if short.startswith("ed/base/EDBase.write"): s.stream.append(args[0]); return 0
        if short.startswith("ed/base/EDBase.read"): return s.stream.pop(0)
        if n == SC + "spawnByMarker(IZI)Z":       # an enemy appears: the room's script, then the game's bookkeeping
            m = "%s.spawnMonster%d(LGenericNpc;III)V" % (s.scene, args[0] - 2)
            if args[0] >= 3 and m in s.j.byname: s.run(s.j.byname[m], [Thing(), Thing(), args[0], 0, 0])
            s.field("spawnSceneInit()V", 20)[args[0]] = s.now             # every spawn restarts the timer
            s.run(s.j.byname[SC + "spawnUpdateStateAfterSpawn(I)V"], [args[0]])
            s.spawned[args[0]] += 1; s.kill_at.append((s.now + 1000, args[0]))
            return 1
        if n.startswith(SC) and s.j.meth[i][9] != 0xFFFFFFFF: return s.run(i, args)
        return 0                                  # engine, models, sounds
    def run(s, i, args):
        j = s.j; m = j.meth[i]; c = j.owner[i]; code = j.b[0x38 + m[9]:0x38 + m[9] + m[8]]
        L = args + [0] * 8; st = []; pc = 0; pop = st.pop; push = st.append
        u2 = lambda o: code[o] << 8 | code[o + 1]
        s2 = lambda o: (u2(o) ^ 0x8000) - 0x8000
        i32 = lambda v: (v + 0x80000000 & 0xFFFFFFFF) - 0x80000000
        while True:
            op = code[pc]; n = 1; s.budget += 1
            if len(st) > m[6]: raise SystemExit("%s: stack deeper than the method allows" % j.name(i))
            if op == 0: pass
            elif op == 1: push(None)
            elif op <= 8: push(op - 3)
            elif op == 0x10: push((code[pc + 1] ^ 0x80) - 0x80); n = 2
            elif op == 0x11: push(s2(pc + 1)); n = 3
            elif op == 0x12: push(i32(j.pool(c, code[pc + 1]))); n = 2
            elif op == 0x13: push(i32(j.pool(c, u2(pc + 1)))); n = 3
            elif op in (0x15, 0x19): push(L[code[pc + 1]]); n = 2
            elif 0x1A <= op <= 0x1D: push(L[op - 0x1A])
            elif 0x2A <= op <= 0x2D: push(L[op - 0x2A])
            elif op in (0x2E, 0x32): k = pop(); push(pop()[k])
            elif op in (0x36, 0x3A): L[code[pc + 1]] = pop(); n = 2
            elif 0x3B <= op <= 0x3E: L[op - 0x3B] = pop()
            elif 0x4B <= op <= 0x4E: L[op - 0x4B] = pop()
            elif op in (0x4F, 0x53): v = pop(); k = pop(); pop()[k] = v
            elif op == 0x57: pop()
            elif op == 0x59: push(st[-1])
            elif op == 0x5C: st.extend(st[-2:])
            elif op in (0x60, 0x64, 0x68, 0x70, 0x78, 0x7A, 0x7C, 0x7E, 0x80, 0x82):
                b = pop(); a = pop()
                push(i32({0x60: lambda: a + b, 0x64: lambda: a - b, 0x68: lambda: a * b, 0x70: lambda: abs(a) % abs(b),
                          0x78: lambda: a << b, 0x7A: lambda: a >> b, 0x7C: lambda: (a & 0xFFFFFFFF) >> b,
                          0x7E: lambda: a & b, 0x80: lambda: a | b, 0x82: lambda: a ^ b}[op]()))
            elif op == 0x84: L[code[pc + 1]] += (code[pc + 2] ^ 0x80) - 0x80; n = 3
            elif 0x99 <= op <= 0xA4:
                if op >= 0x9F: b = pop(); a = pop(); t = op - 0x9F
                else: a = pop(); b = 0; t = op - 0x99
                n = s2(pc + 1) if (a == b, a != b, a < b, a >= b, a > b, a <= b)[t] else 3
            elif op == 0xA7: n = s2(pc + 1)
            elif op == 0xAA:
                p = pc + 4 & ~3; dflt, lo, hi = struct.unpack_from(">3i", code, p); k = pop()
                n = struct.unpack_from(">i", code, p + 12 + 4 * (k - lo))[0] if lo <= k <= hi else dflt
            elif op == 0xAC: return pop()
            elif op == 0xB1: return 0
            elif op == 0xB2: push(s.stat.get(j.pool(c, u2(pc + 1)), 0)); n = 3
            elif op == 0xB3: s.stat[j.pool(c, u2(pc + 1))] = pop(); n = 3
            elif op == 0xB4: o = pop(); push(o[j.pool(c, u2(pc + 1))] if o else 0); n = 3
            elif op == 0xB5: 
                v = pop(); o = pop(); n = 3
                if o != 0 and o is not None: o[j.pool(c, u2(pc + 1))] = v      # objects from the engine are 0 here
            elif op in (0xB6, 0xB7, 0xB8):
                t = j.pool(c, u2(pc + 1)); sig = j.text(j.meth[t][1]); k = 0; q = 1
                while sig[q] != ")":
                    while sig[q] == "[": q += 1
                    q = sig.index(";", q) + 1 if sig[q] == "L" else q + 1
                    k += 1
                k += op != 0xB8
                a = st[len(st) - k:]; del st[len(st) - k:]
                v = s.call(t, a)
                if sig[sig.index(")") + 1] != "V": push(v)
                n = 3
            elif op == 0xBC: pop(); push([0] * 64); n = 2
            elif op == 0xBD: pop(); push([None] * 64); n = 3
            elif op == 0xC0: n = 3
            else: raise SystemExit("%s: opcode %02X at %d is not handled" % (j.name(i), op, pc))
            pc += n
    # static fields by the job they do (section 16): found through the methods that touch them
    def field(s, method, at):
        i = s.j.byname[SC + method]; o = 0x38 + s.j.meth[i][9] + at
        return s.stat[s.j.pool(s.j.owner[i], s.j.b[o + 1] << 8 | s.j.b[o + 2])]
    def play(s, seconds):
        alive = s.field("spawnUpdateStateAfterSpawn(I)V", 0); last = s.field("spawnSceneInit()V", 20)
        most = s.field("spawnSetResourceMaxConcurrent(II)V", 0); f = s.j.byname[SC + "spawnProcessFrame()V"]
        before = list(s.spawned)
        for _ in range(seconds):
            s.now += 1000
            for t, r in [x for x in s.kill_at if x[0] <= s.now]:   # what spawnKill does to the counters
                if alive[r] >= most[r]: last[r] = s.now
                alive[r] -= 1
            s.kill_at = [x for x in s.kill_at if x[0] > s.now]
            s.run(f, [])
        return [a - b for a, b in zip(s.spawned, before)]

def wave(j, scene, slot, number):
    vm = VM(j); vm.scene = scene; vm.kill_at = []
    vm.run(j.byname["%s.spawnWaveActivateMonster%d(II)V" % (scene, slot - 2)], [Thing(), slot, number])
    vm.run(j.byname[SC + "spawnWaveBegin(I)V"], [slot])       # some rooms start the wave later
    vm.run(j.byname[SC + "spawnSubResourceFlag(II)V"], [slot, 1])      # "stopped"
    flags = vm.field("spawnSetResourceSpawnInterval(II)V", 0)[slot], vm.field("spawnAddResourceFlag(II)V", 0)[slot]
    first = vm.play(600)[slot]; most = vm.field("spawnSetResourceMaxConcurrent(II)V", 0)[slot]
    vm.now += 5000; vm.play(3)                                 # let the last ones die, then save the room
    vm.run(j.byname[SC + "spawnSave()V"], []); vm.now += 60000; vm.kill_at = []
    kept = vm.stream; vm.stream = list(kept)
    vm.run(j.byname[SC + "spawnRestore()V"], [])
    left = len(vm.stream); again = vm.play(600)[slot]
    return dict(first=first, again=again, most=most, capped=bool(flags[1] & 0x400), interval=vm.field("spawnSetResourceSpawnInterval(II)V", 0)[slot], left=left)

def both(job):
    a, b, scene, slot, number = job
    x = wave(jdc(a), scene, slot, number)
    if not x["most"] or not x["interval"] and not x["first"]: return job, None, None
    return job, x, wave(jdc(b), scene, slot, number)
jdc = functools.lru_cache(None)(JDC)

def main():
    cue, prog, work = sys.argv[1:4]; disc = Disc(cue); bad = 0; count = changed = 0
    for f in ("LEVELA.JDC", "LEVELB.JDC"):
        a = os.path.join(work, f); b = os.path.join(work, "patched-" + f)
        open(a, "wb").write(disc.read(f))
        if subprocess.call([os.path.abspath(prog), a, b]): return 1
        A, B = JDC(a), JDC(b); jobs = []
        for nm in sorted(A.byname):
            if not nm.startswith("Scene") or ".spawnWaveActivateMonster" not in nm: continue
            scene = nm.split(".")[0]; slot = int(nm.split("Monster")[1][0]) + 2
            jobs += [(a, b, scene, slot, number) for number in range(3)]
        with concurrent.futures.ProcessPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
            for (_, _, scene, slot, number), x, y in pool.map(both, jobs):
                if not x: continue
                count += 1
                if x["left"] or y["left"]: print("FAIL %s: the save was not read back whole" % scene); bad += 1
                endless = not x["capped"] and x["interval"] > 0
                if endless:
                    changed += 1
                    ok = x["first"] > y["first"] and 0 < y["first"] <= 2 * y["most"] and y["again"] == 0
                    print("%s slot %d wave %d: every %g s, %d at once: %d in ten minutes, limited %d; after coming back %d, limited %d%s"
                          % (scene, slot, number, x["interval"] / 1000, x["most"], x["first"], y["first"], x["again"], y["again"], "" if ok else "  FAIL"))
                else:
                    ok = x == y
                    if not ok: print("FAIL %s slot %d wave %d changed: %s -> %s" % (scene, slot, number, x, y))
                bad += not ok
        for J in (A, B):                          # items (mushrooms never have a total) must be the same in both
            vm = VM(J); vm.scene = "none"; vm.kill_at = []
            vm.run(J.byname["GenericScene.spawnWaveActivateMushroom(II)V"], [Thing(), 2, 0])
            J.items = vm.play(600)[2]
        if A.items != B.items: print("FAIL item drops changed: %d -> %d" % (A.items, B.items)); bad += 1
        print("%s: item drops %d in ten minutes in both" % (f, A.items))
    print("%d waves played, %d endless ones limited, %s" % (count, changed, "%d FAILED" % bad if bad else "all others unchanged"))
    return bad != 0
if __name__ == "__main__":
    if len(sys.argv) != 4: sys.exit(__doc__)
    sys.exit(main())
