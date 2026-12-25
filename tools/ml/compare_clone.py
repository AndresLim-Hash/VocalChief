"""Compara CLONE con el HQ de la PoC-4 en un fragmento de cada cantante no visto. No entrena.

    python tools/ml/compare_clone.py      (antes: build.bat VcHqRender y build.bat VcF0Export)

Escribe en data/models/clone/comparacion un WAV por cantante e intervalo: original, CLONE y HQ, separados por 0,5 s.
"""
import os
import subprocess

import numpy as np
import soundfile as sf
import torch

from voice import HOP, SR, Envelope, Vocoder, load_index, resume

OUT, FRAMES, SEMIS = "data/models/clone/comparacion", 1034, (-12, -7, -3, 3, 7, 12)


def choose(rows, rng):
    """Fragmento de ~6 s con más tono y buen nivel entre 200 candidatos."""
    best = (-1, None)
    for _ in range(200):
        r = rows[rng.integers(len(rows))]
        s = int(rng.integers(0, r["muestras"] // HOP - FRAMES))
        f0 = np.fromfile(r["base"] + ".f0", np.float32, FRAMES, offset=s * 4)
        x = np.fromfile(r["base"] + ".s16", np.int16, FRAMES * HOP, offset=s * HOP * 2)
        moving = np.std(np.log2(f0[f0 > 0])) if (f0 > 0).sum() > 100 else 0
        q = (f0 > 0).mean() + min(moving, 0.3) if np.abs(x).max() > 3000 else 0
        if q > best[0]:
            best = (q, (r, s, x, f0))
    return best[1]


def main():
    dev = "cuda" if torch.cuda.is_available() else "cpu"
    os.makedirs(OUT, exist_ok=True)
    voc, envf, rng = Vocoder().to(dev), Envelope().to(dev), np.random.default_rng(3)
    step = resume("data/models/clone/ultimo.pt", voc=voc)
    assert step
    voc.eval()
    rows = [r for r in load_index("data/voces44") if r["vocoder"] == "prueba" and r["muestras"] // HOP > FRAMES + 1]
    rows = [r for r in rows if not any(k in r["cancion"] for k in ("trill", "vocal_fry", "inhaled", "spoken", "breathy", "speech"))]
    names, src, wav = sorted({r["cantante"] for r in rows}), {}, lambda n: np.fromfile(os.path.join(OUT, n + ".s16"), np.int16)
    for n in names:
        r, s, x, f0 = choose([r for r in rows if r["cantante"] == n], rng)
        print(f"{n}: {r['archivo']} ({r['cancion']}), segundo {s * HOP / SR:.1f}, F0 mediana {np.median(f0[f0 > 0]):.0f} Hz")
        x.tofile(os.path.join(OUT, n + ".s16")), f0.tofile(os.path.join(OUT, n + ".f0"))
        src[n] = (x, f0)
        a, f = torch.from_numpy(x.astype(np.float32) / 32768)[None].to(dev), torch.from_numpy(f0)[None].to(dev)
        with torch.no_grad():
            e = envf(a, f)
            for k in SEMIS:
                y = voc(e, f * 2 ** (k / 12), len(x))[0].cpu().numpy()
                (np.clip(y, -1, 1) * 32767).astype(np.int16).tofile(os.path.join(OUT, f"clone_{n}_{k}.s16"))
    subprocess.run([os.path.abspath("build/VcHqRender.exe"), OUT, *names], check=True)
    todo = [f"{m}_{n}_{k}" for m in ("clone", "hq") for n in names for k in SEMIS]
    for t in todo:  # F0Export omite los .f0 que ya existen
        if os.path.exists(os.path.join(OUT, t + ".f0")):
            os.remove(os.path.join(OUT, t + ".f0"))
    with open(os.path.join(OUT, "index.csv"), "w") as h:
        h.write("archivo\n" + "\n".join(todo) + "\n")
    subprocess.run([os.path.abspath("build/VcF0Export.exe"), OUT], check=True)

    print("\n| Método | Intervalo | Error de tono, mediana (cents) | Percentil 90 | Tramas con tono conservadas | Nivel (dB) | Diferencia de timbre (dB) |\n|---|---|---|---|---|---|---|")
    for m in ("clone", "hq"):
        for k in SEMIS:
            c, kept, lev, tim = [], [], [], []
            for n in names:
                x, f0 = src[n]
                y = wav(f"{m}_{n}_{k}")
                g = np.fromfile(os.path.join(OUT, f"{m}_{n}_{k}.f0"), np.float32)[:len(f0)]
                want = f0 * 2 ** (k / 12)
                v = (f0 > 0) & (want > 65) & (want < 1350)
                both = v & (g > 0)
                c += list(np.abs(1200 * np.log2(g[both] / want[both])))
                kept.append((both.sum(), v.sum()))
                lev.append(20 * np.log10(y.astype(float).std() / x.astype(float).std()))
                t = lambda s, f: envf(torch.from_numpy(s.astype(np.float32) / 32768)[None].to(dev), torch.from_numpy(f)[None].to(dev))[0]
                d = (t(x, f0) - t(y, want.astype(np.float32)))[torch.from_numpy(f0 > 0).to(dev)][:, :60] * 4.343
                tim.append((d - d.mean(1, keepdim=True)).abs().mean().item())
            a, b = np.sum(kept, 0)
            print(f"| {m} | {k:+d} | {np.median(c):.1f} | {np.percentile(c, 90):.0f} | {100 * a / b:.1f} % | {np.mean(lev):+.1f} | {np.mean(tim):.1f} |")
    gap = np.zeros(SR // 2, np.int16)
    for n in names:
        for k in SEMIS:
            sf.write(os.path.join(OUT, f"{n}_{k:+d}.wav"), np.concatenate([src[n][0], gap, wav(f"clone_{n}_{k}"), gap, wav(f"hq_{n}_{k}")]), SR)


if __name__ == "__main__":
    main()
