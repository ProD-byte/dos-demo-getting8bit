"""Richtet den Originaltext an den Whisper-Wortzeiten aus und schreibt src/gen_lyrics.h (CP437)."""
import pathlib, re, difflib

R = pathlib.Path(__file__).resolve().parent.parent
W = R / "werkzeug"

# Anzeigezeilen (Stil 0 = Untertitel, 1 = Bridge/Glitch, 2 = Outro)
ZEILEN = [
    (0, "Wenn die Nacht den Himmel schließt,"), (0, "geht ein kleines Licht noch an."),
    (0, "Zwischen Gras aus Pixelstaub"), (0, "steht ein Herz aus kaltem Klang."),
    (0, "Ein Roboter sitzt still am See,"), (0, "sein Körper rostet leis im Wind."),
    (0, "Er zählt die Sterne über sich,"), (0, "als wären sie sein einzig Kind."),
    (0, "In seiner Hand liegt eine Flöte,"), (0, "gebaut aus Draht und altem Licht."),
    (0, "Er kennt kein Weinen, keine Tränen,"), (0, "doch irgendwas zerbricht in ihm."),
    (0, "Und wenn der Mond am Himmel steht,"), (0, "spielt er sein Lied in Silberblau."),
    (0, "Für alles, was verloren ging,"), (0, "für alles, was er nie verstand."),
    (0, "Ein Ton aus Blech, ein Traum aus Licht,"), (0, "ein kleines Herz, das leise spricht."),
    (0, "Die Bäume rauschen wie Maschinen,"), (0, "der Wald wird dunkel, kalt und weit."),
    (0, "Er spielt für alle alten Tage,"), (0, "für Einsamkeit und Ewigkeit."),
    (0, "Vielleicht hört oben eine Seele,"), (0, "vielleicht hört niemand diesen Klang."),
    (0, "Doch jede Nacht, wenn Sterne fallen,"), (0, "fängt seine Flöte wieder an."),
    (0, "Und wenn der Mond am Himmel steht,"), (0, "spielt er sein Lied in Silberblau."),
    (0, "Für alles, was verloren ging,"), (0, "für alles, was er nie verstand."),
    (0, "Ein Ton aus Blech, ein Traum aus Licht,"), (0, "ein kleines Herz, das leise spricht."),
    (1, "Ich bin nur gebaut."), (1, "Doch ich fühle etwas."),
    (1, "Ich bin nur aus Stahl."), (1, "Doch ich vermisse etwas."),
    (1, "Mond ... hörst du mich?"), (1, "Mond ... vergiss mich nicht."),
    (0, "Und wenn die Nacht zu Ende geht,"), (0, "verstummt sein Lied im Morgenlicht."),
    (0, "Doch tief im Gras aus Pixelstaub"), (0, "bleibt eine kleine Melodie."),
    (0, "Ein Ton aus Blech, ein Traum aus Licht,"), (0, "ein Roboter, der Sehnsucht spricht."),
    (2, "Spiel weiter, kleiner Mondfreund."), (2, "Spiel, bis die Sterne schlafen."),
    (2, "Spiel, bis dein kaltes Herz"), (2, "ein bisschen Wärme findet."),
]

def norm(w):
    return re.sub(r"[^a-zäöüß]", "", w.lower())

# Whisper-Woerter laden
ww = []
for name, ab in (("whisper_rest_0.txt", 0), ("whisper_rest_158.txt", 160)):
    for z in (W / name).read_text(encoding="utf-8").splitlines():
        if "|" not in z:
            continue
        for tok in z.split("|", 1)[1].split():
            w, _, t = tok.rpartition("@")
            t = float(t)
            if t >= ab and (name.endswith("_0.txt") and t < 160 or not name.endswith("_0.txt")) and norm(w):
                ww.append((norm(w), t))
ww.sort(key=lambda x: x[1])
ww = [x for x in ww if x[1] < 270]   # Echo am Ende weglassen

# Anzeigewoerter
dw = []
for zi, (_, text) in enumerate(ZEILEN):
    for w in text.split():
        if norm(w):
            dw.append((zi, norm(w)))
sm = difflib.SequenceMatcher(a=[x[1] for x in dw], b=[x[0] for x in ww], autojunk=False)
zeit = [None] * len(dw)
for a, b, n in sm.get_matching_blocks():
    for k in range(n):
        zeit[a + k] = ww[b + k][1]
# Luecken interpolieren
bekannt = [i for i, t in enumerate(zeit) if t is not None]
for i in range(len(zeit)):
    if zeit[i] is None:
        lo = max([j for j in bekannt if j < i], default=None)
        hi = min([j for j in bekannt if j > i], default=None)
        if lo is None: zeit[i] = zeit[hi] - 0.4 * (hi - i)
        elif hi is None: zeit[i] = zeit[lo] + 0.4 * (i - lo)
        else: zeit[i] = zeit[lo] + (zeit[hi] - zeit[lo]) * (i - lo) / (hi - lo)
        print("interpoliert:", dw[i][1], round(zeit[i], 2))

def cp437(s):
    return "".join(c if ord(c) < 128 else "\\%03o" % c.encode("cp437")[0] for c in s).replace('"', '\\"')

out = ["/* erzeugt von werkzeug/gen_lyrics.py */", "typedef struct { short start, ende; unsigned char stil, nw; const short *wt; const char *text; } Zeile;"]
wi = 0
eintraege = []
for zi, (stil, text) in enumerate(ZEILEN):
    n = len([w for w in text.split() if norm(w)])
    ts = [round(zeit[wi + k] * 100) for k in range(n)]
    wi += n
    out.append(f"static const short wt{zi}[] = {{{','.join(map(str, ts))}}};")
    eintraege.append((ts, stil, n, zi, text))
out.append("static const Zeile zeilen[] = {")
for k, (ts, stil, n, zi, text) in enumerate(eintraege):
    ende = ts[-1] + 90
    if k + 1 < len(eintraege):
        ende = min(ende + 120, eintraege[k + 1][0][0] - 15) if eintraege[k + 1][0][0] - ts[-1] > 60 else max(ts[-1] + 40, eintraege[k + 1][0][0] - 15)
    else:
        ende = ts[-1] + 300
    out.append(f'  {{{ts[0] - 40},{ende},{stil},{n},wt{zi},"{cp437(text)}"}},')
    print(f"{ts[0]/100:7.2f}-{ende/100:7.2f} {text}")
out.append("};\n#define NZEILEN (sizeof zeilen / sizeof zeilen[0])\n")
(R / "src/gen_lyrics.h").write_text("\n".join(out), encoding="ascii")
