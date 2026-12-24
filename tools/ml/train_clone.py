"""PoC-7, CLONE: vocoder fuente-filtro para transponer la voz del propio cantante (voice.py).

Sin --entrenar solo comprueba datos, forma, memoria, velocidad y exportación: no ajusta ningún peso.

    python tools/ml/train_clone.py                       comprobación
    python tools/ml/train_clone.py --entrenar            entrena o continúa desde el último punto de control
    python tools/ml/train_clone.py --evaluar             cantantes no vistos: error y WAV transpuestos para escuchar
"""
import argparse
import os
import time

import numpy as np
import torch
from torch import nn
from torch.nn import functional as F

from voice import HOP, MELS, SR, Clips, Envelope, FilterNet, Vocoder, export_onnx, load_index, loader, mel_matrix, pitch_input, resume, save

FRAMES, OUT = 128, "data/models/clone"


class PeriodD(nn.Module):
    def __init__(self, p):
        super().__init__()
        self.p = p
        ch = [1, 32, 128, 256, 512]
        self.c = nn.ModuleList(nn.utils.parametrizations.weight_norm(nn.Conv2d(a, b, (5, 1), (3, 1), (2, 0))) for a, b in zip(ch, ch[1:]))
        self.o = nn.Conv2d(512, 1, (3, 1), padding=(1, 0))

    def forward(self, x):
        x = F.pad(x, (0, -x.shape[-1] % self.p)).unflatten(-1, (-1, self.p)).unsqueeze(1)
        fs = []
        for c in self.c:
            x = F.leaky_relu(c(x), 0.1)
            fs.append(x)
        return self.o(x), fs


class SpecD(nn.Module):
    def __init__(self, n):
        super().__init__()
        self.n = n
        self.register_buffer("w", torch.hann_window(n), persistent=False)
        self.c = nn.ModuleList(nn.utils.parametrizations.weight_norm(nn.Conv2d(a, 48, (5, 5), s, (2, 2))) for a, s in ((1, (2, 1)), (48, (2, 1)), (48, (2, 2)), (48, (2, 1))))
        self.o = nn.Conv2d(48, 1, 3, padding=1)

    def forward(self, x):
        x = torch.log(torch.stft(x.float(), self.n, self.n // 4, window=self.w, return_complex=True).abs() + 1e-4).unsqueeze(1)
        fs = []
        for c in self.c:
            x = F.leaky_relu(c(x), 0.1)
            fs.append(x)
        return self.o(x), fs


class Disc(nn.Module):
    def __init__(self):
        super().__init__()
        self.d = nn.ModuleList([PeriodD(p) for p in (2, 3, 5, 7, 11)] + [SpecD(n) for n in (512, 1024, 2048)])

    def forward(self, x):
        return [d(x) for d in self.d]


class SpecLoss(nn.Module):
    def __init__(self):
        super().__init__()
        self.sizes = (256, 512, 1024, 2048, 4096)
        for n in self.sizes:
            self.register_buffer(f"w{n}", torch.hann_window(n), persistent=False)
            self.register_buffer(f"m{n}", mel_matrix(n, {256: 20, 512: 40}.get(n, 80))[0], persistent=False)

    def forward(self, a, b):
        t = 0
        for n in self.sizes:
            w, m = getattr(self, f"w{n}"), getattr(self, f"m{n}")
            s = lambda v: torch.stft(v, n, n // 4, window=w, return_complex=True).abs().transpose(1, 2)
            A, B = s(a), s(b)
            t = t + F.l1_loss(torch.log(A @ m.T + 1e-4), torch.log(B @ m.T + 1e-4)) + 0.5 * F.l1_loss(torch.log(A + 1e-3), torch.log(B + 1e-3))
        return t / len(self.sizes)


class Trainer:
    def __init__(self, dev, lr=3e-4):
        self.dev = dev
        self.voc, self.disc = Vocoder().to(dev), Disc().to(dev)
        self.envf, self.spec = Envelope().to(dev), SpecLoss().to(dev)
        self.og = torch.optim.AdamW(self.voc.parameters(), lr, betas=(0.8, 0.99))
        self.od = torch.optim.AdamW(self.disc.parameters(), lr, betas=(0.8, 0.99))

    def losses(self, x, f0, gan):
        """Devuelve (pérdida del discriminador o None, pérdida del generador)."""
        y = self.voc(self.envf(x, f0), f0, x.shape[1])
        loss = 15 * self.spec(y, x)
        if not gan:
            return None, loss
        amp = lambda: torch.autocast(x.device.type, torch.bfloat16, enabled=x.device.type == "cuda")
        with amp():
            real, fake = self.disc(x), self.disc(y.detach())
        ld = sum(F.relu(1 - r.float()).mean() + F.relu(1 + f.float()).mean() for (r, _), (f, _) in zip(real, fake))
        with amp():
            fake = self.disc(y)
        for (r, fr), (f, ff) in zip(real, fake):
            loss = loss + F.relu(1 - f.float()).mean()
            loss = loss + 2 * sum(F.l1_loss(a.float(), b.detach().float()) for a, b in zip(ff, fr)) / len(ff)
        return ld, loss


def train(a, rows, dev):
    t = Trainer(dev)
    ck = os.path.join(OUT, "ultimo.pt")
    mods = {"voc": t.voc, "disc": t.disc, "og": t.og, "od": t.od}
    step, t0 = resume(ck, **mods), time.time()
    it = loader([r for r in rows if r["vocoder"] == "entrena"], FRAMES, a.lote, seed=step + 1)
    while step < a.pasos:
        for o in (t.og, t.od):
            for g in o.param_groups:
                g["lr"] = float(3e-4 * min(1, (step + 1) / 1000) * 0.5 * (1 + np.cos(np.pi * step / a.pasos)))
        b = next(it)
        x, f0 = b["x"].to(dev, non_blocking=True), b["f0"].to(dev, non_blocking=True)
        ld, lg = t.losses(x, f0, step >= a.calentamiento)
        # El discriminador se actualiza al final: sus pesos intervienen en la retropropagación del generador
        t.og.zero_grad()
        lg.backward()
        nn.utils.clip_grad_norm_(t.voc.parameters(), 10.0)
        if ld is not None:
            t.od.zero_grad()
            ld.backward()
            nn.utils.clip_grad_norm_(t.disc.parameters(), 10.0)
            t.od.step()
        t.og.step()
        step += 1
        if step % 200 == 0:
            print(f"paso {step}/{a.pasos}: generador {lg.item():.3f}, discriminador {ld.item() if ld is not None else 0:.3f}, {(time.time() - t0) / 60:.0f} min", flush=True)
            if not torch.isfinite(lg):
                raise SystemExit("Pérdida no finita: se conserva el último punto de control.")
        if step % 1000 == 0 or step == a.pasos:
            save(ck, step, **mods)
        if step % 20000 == 0:
            evaluate(t, rows, dev, wavs=0)
            t.voc.train()


@torch.no_grad()
def evaluate(t, rows, dev, wavs=6):
    import soundfile as sf
    rng, tot, n = np.random.default_rng(7), 0.0, 0
    test = [r for r in rows if r["vocoder"] == "prueba" and r["muestras"] > 700 * HOP]
    clips = Clips(test, 640)
    t.voc.eval()
    for i in range(min(60, len(test))):
        r = test[rng.integers(len(test))]
        c = clips.clip(r, int(rng.integers(0, r["muestras"] // HOP - 640)))
        x, f0 = torch.from_numpy(c["x"])[None].to(dev), torch.from_numpy(c["f0"])[None].to(dev)
        e = t.envf(x, f0)
        tot, n = tot + t.spec(t.voc(e, f0, x.shape[1]), x).item(), n + 1
        if i < wavs:
            d = os.path.join(OUT, "escucha")
            os.makedirs(d, exist_ok=True)
            sf.write(os.path.join(d, f"{i}_{r['cantante']}_original.wav"), c["x"], SR)
            for s in (-12, -7, -3, 0, 3, 7, 12):
                y = t.voc(e, f0 * 2 ** (s / 12), x.shape[1])[0].cpu().numpy()
                sf.write(os.path.join(d, f"{i}_{r['cantante']}_{s:+d}.wav"), y, SR)
    print(f"Cantantes no vistos: distancia espectral {tot / max(n, 1):.3f} ({n} fragmentos)", flush=True)


def check(a, rows, dev):
    tr, te = [r for r in rows if r["vocoder"] == "entrena"], [r for r in rows if r["vocoder"] == "prueba"]
    assert not {r["cantante"] for r in tr} & {r["cantante"] for r in te} and te
    for k, v in (("entrenamiento", tr), ("prueba", te)):
        print(f"{k}: {len(v)} archivos, {len({r['cantante'] for r in v})} cantantes, {sum(r['muestras'] for r in v) / SR / 3600:.1f} h")
    t = Trainer(dev)
    it = loader(tr, FRAMES, a.lote, 1, workers=2)
    times = []
    for i in range(6):
        b = next(it)
        t0 = time.time()
        x, f0 = b["x"].to(dev), b["f0"].to(dev)
        ld, lg = t.losses(x, f0, True)
        lg.backward()
        ld.backward()  # solo mide memoria y tiempo; no hay paso del optimizador
        assert all(p.grad is None or torch.isfinite(p.grad).all() for p in t.voc.parameters())
        t.voc.zero_grad(), t.disc.zero_grad()
        if dev == "cuda":
            torch.cuda.synchronize()
        times.append(time.time() - t0)
    per = float(np.median(times[2:]))
    print(f"Lote de {a.lote}: {per * 1000:.0f} ms por paso, {torch.cuda.max_memory_allocated() / 1e9 if dev == 'cuda' else 0:.1f} GB de GPU; {a.pasos} pasos son unas {per * a.pasos / 3600:.0f} h.")
    voiced = (f0 > 0).float().mean().item()
    with torch.no_grad():
        y = t.voc(t.envf(x, f0), f0, x.shape[1])
    print(f"Tramas con tono: {100 * voiced:.0f} %. Nivel sin entrenar: {20 * torch.log10(y.std() / x.std()).item():+.1f} dB respecto al original.")
    p = os.path.join(OUT, "prueba.onnx")
    mb = export_onnx(FilterNet(), (torch.zeros(1, 50, MELS), pitch_input(torch.full((1, 50), 220.0))), p, ["envolvente", "tono"], ["armonicos", "fase", "ruido"])
    os.remove(p)
    print(f"Exportación a ONNX correcta ({mb:.0f} MB). No se ha entrenado nada.")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--datos", default="data/voces44")
    ap.add_argument("--entrenar", action="store_true")
    ap.add_argument("--evaluar", action="store_true")
    ap.add_argument("--pasos", type=int, default=200000)
    ap.add_argument("--calentamiento", type=int, default=10000, help="pasos iniciales sin discriminador")
    ap.add_argument("--lote", type=int, default=16)
    a = ap.parse_args()
    torch.backends.cudnn.benchmark = True
    dev = "cuda" if torch.cuda.is_available() else "cpu"
    rows = load_index(a.datos)
    if not (a.entrenar or a.evaluar):
        return check(a, rows, dev)
    if a.entrenar:
        train(a, rows, dev)
    t = Trainer(dev)
    if not resume(os.path.join(OUT, "ultimo.pt"), voc=t.voc):
        raise SystemExit("No hay ningún modelo entrenado.")
    evaluate(t, rows, dev)
    mb = export_onnx(t.voc.net, (torch.zeros(1, 50, MELS), pitch_input(torch.full((1, 50), 220.0))), os.path.join(OUT, "clone.onnx"), ["envolvente", "tono"], ["armonicos", "fase", "ruido"])
    print(f"{OUT}/clone.onnx ({mb:.0f} MB)")


if __name__ == "__main__":
    main()
