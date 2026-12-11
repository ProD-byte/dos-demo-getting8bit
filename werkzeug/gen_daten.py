"""Erzeugt src/gen_font.h (VGA 8x16 aus DOSBox) und src/gen_env.h (Lautstaerke-Huellkurven, 50/s)."""
import subprocess, numpy as np, pathlib
R = pathlib.Path(__file__).resolve().parent.parent
f = (R/"daten/FONT.BIN").read_bytes()
def carr(name, data, per=24):
    s = f"static const unsigned char {name}[{len(data)}] = {{\n"
    for i in range(0, len(data), per):
        s += ",".join(str(b) for b in data[i:i+per]) + ",\n"
    return s + "};\n"
(R/"src/gen_font.h").write_text(carr("font16", f), encoding="ascii")
SR = 22050
raw = subprocess.run(["ffmpeg","-v","error","-i","D:/Projekte/_temp/demo/lied.mp3","-ac","1","-ar",str(SR),"-f","f32le","-"],capture_output=True).stdout
a = np.frombuffer(raw, np.float32)
hop = SR//50; n = len(a)//hop
fr = a[:n*hop].reshape(n, hop)
win = np.hanning(hop)
spec = np.abs(np.fft.rfft(fr*win, axis=1))
fq = np.fft.rfftfreq(hop, 1/SR)
def band(lo, hi):
    e = spec[:, (fq>=lo)&(fq<hi)].sum(1)
    e = np.sqrt(e); e /= np.percentile(e, 99.5); return np.clip(e*255, 0, 255).astype(np.uint8)
bass = band(30, 160); mid = band(400, 3000); hoch = band(3000, 10000)
lvl = np.sqrt((fr**2).mean(1)); lvl = np.clip(lvl/np.percentile(lvl,99.5)*255,0,255).astype(np.uint8)
s = f"#define ENV_N {n}\n" + carr("env_bass", bass) + carr("env_mid", mid) + carr("env_hoch", hoch) + carr("env_lvl", lvl)
(R/"src/gen_env.h").write_text(s, encoding="ascii")
# grobe Uebersicht: Pegel je 2 s
for i in range(0, n, 100):
    print(f"{i/50:6.0f}s lvl {lvl[i:i+100].mean():5.0f} bass {bass[i:i+100].mean():5.0f} mid {mid[i:i+100].mean():5.0f} hoch {hoch[i:i+100].mean():5.0f}")
