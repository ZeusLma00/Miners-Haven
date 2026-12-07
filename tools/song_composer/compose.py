# Composes melodies for Miner's Haven songs and prints C Song entries.
# Usage: python3 compose.py spec.py > songs.inc, then paste the entries into SONGS[] in source/sound.c (and add SONG_* enums + PLAYLIST rows).
import random, sys

SHARP = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B']
FLAT  = ['C','Db','D','Eb','E','F','Gb','G','Ab','A','Bb','B']
PC = {'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
MAJOR = [0,2,4,5,7,9,11]; MINOR = [0,2,3,5,7,8,10]

def pc_of(s):
    n = PC[s[0]]; i = 1
    if len(s) > 1 and s[1] == '#': n += 1; i = 2
    elif len(s) > 1 and s[1] == 'b': n -= 1; i = 2
    return n % 12, s[i:] == 'm'

def name(m, flats):
    return (FLAT if flats else SHARP)[m % 12] + str(m // 12 - 1)

RHY = {
 'busy':   ["NNN-N-NN", "N-NNN-N-", "N-N-NNNN", "NN-NN-N-", "N-NN-NN-", "NNN-NNN-"],
 'medium': ["N-N-N-N-", "N--NN-N-", "N-N--NN-", "N---N-N-", "N-NN--N-", "N--N--N-"],
 'sparse': ["N---N---", "N--N--N-", "N-----N-", "N---N-N-", "N--N----", "N-------"],
}
END = ["N-------", "N-----..", "N---..N-", "N---N---", "N-N-N---"]

def compose(sp):
    rnd = random.Random(sp['seed'])
    key, minor = pc_of(sp['key'])
    scale = [(key + d) % 12 for d in (MINOR if minor else MAJOR)]
    chords = sp['chords'].split()
    assert len(chords) == 16, sp['name']
    lo, hi = sp.get('range', (64, 86))
    style = sp.get('style', 'medium')
    pool = RHY[style] + (RHY['medium'][:3] if style != 'medium' else [])

    def bar_info(c):
        r, m = pc_of(c)
        ct = {r, (r + (3 if m else 4)) % 12, (r + 7) % 12}
        sc = []
        for p in scale:
            near = [q for q in ct if (q - p) % 12 in (1, 11)]
            sc.append(near[0] if near and p not in ct else p)
        return ct, sorted(set(sc)), r

    def notes_in(pcs):
        return [m for m in range(lo, hi + 1) if m % 12 in pcs]

    prev = [rnd.choice(notes_in({key}))]
    direction = [1]

    def gen_bar(b, rhythm, phrase_pos, final_of):
        ct, sc, root = bar_info(chords[b])
        out = []
        cts = notes_in(ct); scs = notes_in(sc)
        for i, ch in enumerate(rhythm):
            if ch != 'N': out.append(ch); continue
            p = prev[0]
            if i == 0 and final_of:
                tgt = [m for m in cts if m % 12 == (key if final_of == 'tonic' else root)] or cts
                n = min(tgt, key=lambda m: abs(m - p))
            elif i in (0, 4):
                # chord tone near the previous note, biased in the current direction
                cand = [m for m in cts if 0 < (m - p) * direction[0] <= 7] or cts
                cand.sort(key=lambda m: abs(m - p))
                n = cand[0] if rnd.random() < 0.6 or len(cand) < 2 else cand[1]
            else:
                idx = min(range(len(scs)), key=lambda k: abs(scs[k] - p))
                step = direction[0] * (2 if rnd.random() < 0.18 else 1)
                k = max(0, min(len(scs) - 1, idx + step))
                n = scs[k]
            if n >= hi - 2: direction[0] = -1
            elif n <= lo + 2: direction[0] = 1
            elif rnd.random() < 0.22: direction[0] *= -1
            prev[0] = n
            out.append(n)
        return out

    r1, r2, r3, r4 = rnd.sample(pool, 4)
    phrA = [r1, r2, r1]
    phrB = [r3, r4, r3]
    bars = [None] * 16
    for ph in range(4):
        rh = phrB if ph == 2 else phrA
        for k in range(4):
            b = ph * 4 + k
            if k == 3:
                end = rnd.choice(END)
                bars[b] = gen_bar(b, end, k, 'tonic' if ph == 3 and chords[b][0:len(sp['key'])].rstrip('m') == sp['key'].rstrip('m') else 'root')
            elif ph in (1, 3) and chords[b] == chords[k] and bars[k] is not None:
                bars[b] = list(bars[k])          # restate the opening motif
                notes = [x for x in bars[k] if isinstance(x, int)]
                if notes: prev[0] = notes[-1]
            else:
                bars[b] = gen_bar(b, rh[k], k, None)
    toks = []
    for b in bars:
        toks.append(' '.join(name(x, sp['flats']) if isinstance(x, int) else x for x in b))
    lines = []
    for i in range(0, 16, 4):
        lines.append('      "' + '   '.join(toks[i:i+4]) + ' "')
    lines[-1] = lines[-1][:-2] + '",'
    return '\n'.join(lines)

def emit(sp):
    ch = sp['chords'].split()
    chs = '  '.join(' '.join(ch[i:i+4]) for i in range(0, 16, 4))
    print(f"    // ---- {sp['name']}: {sp['desc']} ----")
    print(f"    {{ {sp['bpm']}, 16,")
    print(f'      "{chs}",')
    print(compose(sp))
    for k in ('bass', 'kick', 'snare', 'hat'):
        assert len(sp[k]) == 16, (sp['name'], k)
        print(f'      "{sp[k]}",')
    print(f"      {sp['lead']},")
    print(f"      {sp['bassv']},")
    print(f"      {sp['arp']},")
    print(f"      {sp['pad']},")
    print(f"      {sp['drum']} }},")
    print()

exec(open(sys.argv[1]).read())
for s in SONGS_SPEC: emit(s)
