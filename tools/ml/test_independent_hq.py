"""Prueba: timbre de INDEPENDENT sobre el audio del HQ de la PoC-4, sin el vocoder CLONE. No entrena; usa la CPU.

    python tools/ml/test_independent_hq.py [punto_de_control]      (antes: build.bat VcHqRender y build.bat VcF0Export)

El HQ transpone la lead. Un filtro por trama lleva su envolvente a la que predice INDEPENDENT para otro cantante.
Escribe en data/models/independent/prueba_hq/audios: original, HQ, HQ con el timbre A y HQ con el timbre B, separados por 0,5 s.
Con el entrenamiento en marcha hay que pasar una copia: abrir ultimo.pt puede impedir que se guarde.
"""
import os
import subprocess
import sys

import numpy as np
import soundfile as sf
import torch
from torch.nn import functional as F

from compare_clone import FRAMES, choose
from train_independent import VoiceNet, level_of
from voice import HOP, MELS, NENV, SR, Clips, Envelope, load_index, mel_matrix, pitch_input, resume

ROOT = "data/models/independent/prueba_hq"
WORK, OUT = ROOT + "/trabajo", ROOT + "/audios"
SEMIS, LIMIT_DB, SMOOTH = (-3, 3, 7), 12.0, 5  # SMOOTH: tramas (29 ms)
CASES = {  # lead: (timbre A, registro parecido; timbre B, registro distinto)
    "gt_ES-Soprano-1": ("gt_ZH-Alto-1", "gt_EN-Tenor-1"),
    "gt_ES-Bass-1": ("gt_FR-Tenor-1", "gt_ZH-Alto-1"),
    "gt_EN-Alto-1": ("gt_DE-Soprano-1", "gt_ZH-Tenor-1"),
    "gt_FR-Tenor-1": ("gt_ES-Bass-1", "gt_EN-Alto-1"),
}


def retimbre(x, have, want):
    """Filtra x (1, n) para llevar la envolvente `have` a `want` (log-potencia mel), con límite de ganancia."""
    lim = LIMIT_DB / 4.343
    d = (want - have).clamp(-lim, lim).transpose(1, 2)
    d = F.avg_pool1d(F.pad(d, (SMOOTH // 2,) * 2, mode="replicate"), SMOOTH, 1).transpose(1, 2)
    f, centres = np.arange(NENV // 2 + 1) * SR / NENV, mel_matrix(NENV)[1]
    interp = torch.tensor(np.stack([np.interp(f, centres, row) for row in np.eye(MELS)]), dtype=torch.float32)
    g = torch.exp(0.5 * d @ interp).transpose(1, 2)
    win = torch.hann_window(NENV)
    s = torch.stft(x, NENV, HOP, window=win, return_complex=True)
    g = F.pad(g, (0, s.shape[-1] - g.shape[-1]), mode="replicate")
    y = torch.istft(s * g, NENV, HOP, window=win, length=x.shape[1])
    return y * (x.square().mean() / y.square().mean().clamp(min=1e-9)).sqrt()


def shape(env, f0):
    """Timbre medio de las tramas con tono, sin el nivel (dB)."""
    e = env[0][f0[0] > 0][:, :80].mean(0) * 4.343
    return e - e.mean()


@torch.no_grad()
def main():
    ck = sys.argv[1] if len(sys.argv) > 1 else "data/models/independent/ultimo.pt"
    for d in (WORK, OUT):
        os.makedirs(d, exist_ok=True)
    rows = load_index("data/voces44")
    ids = {r["cantante"]: int(r["id_cantante"]) for r in rows}
    net, envf, rng = VoiceNet(len(ids)), Envelope(), np.random.default_rng(3)
    assert resume(ck, net=net)
    net.eval()
    path = lambda n, e: os.path.join(WORK, n + e)
    pcm = lambda n: torch.from_numpy(np.fromfile(path(n, ".s16"), np.int16).astype(np.float32) / 32768)[None]
    clips = Clips([], FRAMES, content=True)

    src = {}
    for n in CASES:
        r, s, x, f0 = choose([r for r in rows if r["cantante"] == n and r["conversion"] == "prueba" and r["muestras"] // HOP > FRAMES + 1], rng)
        x.tofile(path(n, ".s16")), f0.tofile(path(n, ".f0"))
        src[n] = (x, torch.from_numpy(f0)[None], torch.from_numpy(clips.clip(r, s)["cv"])[None])
        print(f"{n}: {r['cancion']}, segundo {s * HOP / SR:.1f}, F0 mediana {np.median(f0[f0 > 0]):.0f} Hz")
    subprocess.run([os.path.abspath("build/VcHqRender.exe"), WORK, *CASES], check=True)

    real = {}  # timbre medio real de cada voz de destino, en grabaciones de entrenamiento
    for t in {t for ts in CASES.values() for t in ts}:
        rs, es = [r for r in rows if r["cantante"] == t and r["conversion"] == "entrena" and r["muestras"] // HOP > FRAMES], []
        for r in rng.choice(rs, 12, replace=False):
            c = clips.clip(r, int(rng.integers(0, r["muestras"] // HOP - FRAMES)))
            f = torch.from_numpy(c["f0"])[None]
            if (f > 0).sum() > 100:
                es.append(shape(envf(torch.from_numpy(c["x"])[None], f), f))
        real[t] = torch.stack(es).mean(0)

    todo, dist = [], {"HQ": [], "timbre": []}
    for n, targets in CASES.items():
        x, f0, cv = src[n]
        level = level_of(envf(torch.from_numpy(x.astype(np.float32) / 32768)[None], f0))
        for k in SEMIS:
            f, hq = f0 * 2 ** (k / 12), pcm(f"hq_{n}_{k}")
            have, parts = envf(hq, f), [x, np.fromfile(path(f"hq_{n}_{k}", ".s16"), np.int16)]
            todo.append((f"hq_{n}_{k}", f, "HQ", k))
            for tag, t in zip("AB", targets):
                y = retimbre(hq, have, net(cv, pitch_input(f), level, torch.tensor([ids[t]])))
                y = y / max(1.0, y.abs().max().item() / 0.99)
                o, name = (y[0].numpy() * 32767).astype(np.int16), f"{tag}_{n}_{k}"
                o.tofile(path(name, ".s16"))
                parts.append(o)
                todo.append((name, f, "timbre", k))
                dist["HQ"].append((shape(have, f) - real[t]).abs().mean().item())
                dist["timbre"].append((shape(envf(y, f), f) - real[t]).abs().mean().item())
            gap = np.zeros(SR // 2, np.int16)
            seq = [v for p in parts for v in (p, gap)][:-1]
            sf.write(os.path.join(OUT, f"{n}_{k:+d}_A-{targets[0]}_B-{targets[1]}.wav"), np.concatenate(seq), SR)

    for t, *_ in todo:  # F0Export omite los .f0 que ya existen
        if os.path.exists(path(t, ".f0")):
            os.remove(path(t, ".f0"))
    with open(os.path.join(WORK, "index.csv"), "w") as h:
        h.write("archivo\n" + "\n".join(t for t, *_ in todo) + "\n")
    subprocess.run([os.path.abspath("build/VcF0Export.exe"), WORK], check=True)
    print("\n| Versión | Intervalo | Error de tono, mediana (cents) | Tramas con tono conservadas | Fuera de más de media octava |\n|---|---|---|---|---|")
    for m in ("HQ", "timbre"):
        for k in SEMIS:
            c, kept, total = [], 0, 0
            for t, f, mm, kk in todo:
                if (mm, kk) == (m, k):
                    want = f[0].numpy()
                    g = np.fromfile(path(t, ".f0"), np.float32)[:len(want)]
                    v = (want > 65) & (want < 1350)
                    b = v & (g > 0)
                    c += list(np.abs(1200 * np.log2(g[b] / want[b])))
                    kept, total = kept + b.sum(), total + v.sum()
            print(f"| {m} | {k:+d} | {np.median(c):.1f} | {100 * kept / total:.1f} % | {100 * np.mean(np.array(c) > 600):.1f} % |")
    a, b = np.array(dist["HQ"]), np.array(dist["timbre"])
    print(f"\nDistancia al timbre medio real de la voz de destino: HQ {a.mean():.1f} dB, con timbre {b.mean():.1f} dB; mejora en {(b < a).sum()} de {len(a)}.")


if __name__ == "__main__":
    main()
