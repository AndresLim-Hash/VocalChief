"""Base común de los modelos de voz de la PoC-7: características, vocoder fuente-filtro, datos y puntos de control.

Señal a 44,1 kHz, trama de 256 muestras. La envolvente se suaviza sobre el ancho de F0 antes de pasar a mel, lo que borra
los armónicos: el vocoder recibe la altura solo por la excitación, y por eso se puede transponer sin tocar el timbre.
"""
import csv
import math
import os

import numpy as np
import torch
from torch import nn
from torch.nn import functional as F

SR, HOP, NFFT, NENV, MELS = 44100, 256, 1024, 2048, 100
EXC_GAIN = -3.4  # nivel inicial aproximado; la red aprende el resto


def mel_matrix(n_fft, mels=MELS, lo=40.0, hi=20000.0):
    m = lambda f: 2595 * np.log10(1 + f / 700)
    edges = 700 * (10 ** (np.linspace(m(lo), m(hi), mels + 2) / 2595) - 1)
    f = np.arange(n_fft // 2 + 1) * SR / n_fft
    up = (f[None] - edges[:-2, None]) / (edges[1:-1] - edges[:-2])[:, None]
    down = (edges[2:, None] - f[None]) / (edges[2:] - edges[1:-1])[:, None]
    w = np.maximum(0, np.minimum(up, down))
    for i in np.where(w.sum(1) == 0)[0]:  # bandas más estrechas que un bin
        w[i, int(round(edges[i + 1] * n_fft / SR))] = 1
    return torch.tensor(w / w.sum(1, keepdims=True), dtype=torch.float32), edges[1:-1]


class Envelope(nn.Module):
    """(audio, f0) -> log-potencia mel sin armónicos, (lote, tramas, MELS)."""

    def __init__(self):
        super().__init__()
        self.register_buffer("win", torch.hann_window(NENV), persistent=False)
        self.register_buffer("mel", mel_matrix(NENV)[0], persistent=False)

    def forward(self, x, f0):
        s = torch.stft(x, NENV, HOP, window=self.win, return_complex=True).abs().square().transpose(1, 2)
        s = s[:, :f0.shape[1]]
        b = s.shape[-1]
        c = F.pad(torch.cumsum(s.double(), -1), (1, 0))
        width = (torch.where(f0 > 0, f0, 150.0).clamp(min=60) * NENV / SR).unsqueeze(-1).double()
        k = torch.arange(b, device=x.device).double() + 0.5

        def at(p):
            p = p.clamp(0, b - 1e-6)
            i = p.floor().long()
            return torch.lerp(c.gather(-1, i), c.gather(-1, i + 1), p - i)

        lo, hi = (k - width / 2).clamp(min=0), (k + width / 2).clamp(max=b)
        smooth = ((at(hi) - at(lo)) / (hi - lo)).float()
        return torch.log(smooth @ self.mel.T + 1e-6)


def excitation(f0, n):
    """Tren de impulsos de banda limitada (RMS 1) y ruido, a partir de F0 por trama. Fácil de repetir en C++."""
    voiced = (f0 > 0).float()
    hold = f0.clone()
    for _ in range(2):  # evita rampas de F0 hacia cero en los bordes de cada nota
        hold = torch.where(hold > 0, hold, F.pad(hold, (1, 0))[:, :-1])
        hold = torch.where(hold > 0, hold, F.pad(hold, (0, 1))[:, 1:])
    hold = torch.where(hold > 0, hold, 150.0)
    up = lambda v: F.interpolate(v.unsqueeze(1), size=v.shape[1] * HOP, mode="linear", align_corners=False).squeeze(1)
    shift = lambda v: up(v)[:, HOP // 2:HOP // 2 + n]  # la trama i cae en la muestra i*HOP
    f = shift(F.pad(hold, (0, 1), mode="replicate"))
    g = shift(F.pad(voiced, (0, 1), mode="replicate"))
    ph = torch.cumsum(2 * math.pi * f.double() / SR, -1)
    ph = ph + 2 * math.pi * torch.rand(len(f), 1, device=f.device).double()
    nh = torch.floor(SR / 2 / f.double())
    half = torch.remainder(ph, 2 * math.pi) / 2
    den = torch.sin(half)
    pulse = torch.where(den.abs() < 1e-6, nh, torch.sin((2 * nh + 1) * half) / (2 * den.abs().clamp(min=1e-6)) - 0.5)
    return (pulse / torch.sqrt(nh / 2)).float() * g, torch.randn_like(f)


class Block(nn.Module):
    def __init__(self, dim):
        super().__init__()
        self.dw = nn.Conv1d(dim, dim, 7, padding=3, groups=dim)
        self.norm = nn.LayerNorm(dim)
        self.a, self.b = nn.Linear(dim, 3 * dim), nn.Linear(3 * dim, dim)
        self.scale = nn.Parameter(torch.full((dim,), 0.1))

    def forward(self, x):
        y = self.norm(self.dw(x.transpose(1, 2)).transpose(1, 2))
        return x + self.scale * self.b(F.gelu(self.a(y)))


def pitch_input(f0):
    v = (f0 > 0).float()
    return torch.stack([v * torch.log2(f0.clamp(min=40) / 220), v], -1)


class FilterNet(nn.Module):
    """Parte que se exporta a ONNX: (envolvente, tono) -> ganancia armónica, fase y ganancia de ruido por bin."""

    def __init__(self, dim=384, blocks=8):
        super().__init__()
        self.inp = nn.Conv1d(MELS + 2, dim, 7, padding=3)
        self.blocks = nn.ModuleList(Block(dim) for _ in range(blocks))
        self.norm = nn.LayerNorm(dim)
        self.out = nn.Linear(dim, 3 * (NFFT // 2 + 1))
        nn.init.normal_(self.out.weight, std=1e-3)
        nn.init.zeros_(self.out.bias)
        centres = mel_matrix(NENV)[1]
        f = np.arange(NFFT // 2 + 1) * SR / NFFT
        w = np.stack([np.interp(f, centres, np.eye(MELS)[i]) for i in range(MELS)])
        self.register_buffer("interp", torch.tensor(w, dtype=torch.float32), persistent=False)

    def forward(self, env, pitch):
        x = torch.cat([(env + 5) / 5, pitch], -1)
        x = self.inp(x.transpose(1, 2)).transpose(1, 2)
        for b in self.blocks:
            x = b(x)
        h, p, z = self.out(self.norm(x)).chunk(3, -1)
        base = 0.5 * (env @ self.interp) + EXC_GAIN
        return torch.exp((base + h).clamp(max=6)), p, torch.exp((base + z - 1).clamp(max=6))


class Vocoder(nn.Module):
    def __init__(self, dim=384, blocks=8):
        super().__init__()
        self.net = FilterNet(dim, blocks)
        self.register_buffer("win", torch.hann_window(NFFT), persistent=False)

    def forward(self, env, f0, n):
        pulse, noise = excitation(f0, n)
        with torch.autocast(env.device.type, torch.bfloat16, enabled=env.device.type == "cuda"):
            h, p, z = self.net(env, pitch_input(f0))
        h, p, z = h.float(), p.float(), z.float()
        st = lambda v: torch.stft(v, NFFT, HOP, window=self.win, return_complex=True).transpose(1, 2)[:, :env.shape[1]]
        y = st(pulse) * torch.polar(h, p) + st(noise) * z
        return torch.istft(y.transpose(1, 2), NFFT, HOP, window=self.win, length=n)


# ---------------------------------------------------------------- datos

def load_index(folder):
    with open(os.path.join(folder, "index.csv"), encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    for r in rows:
        r["muestras"] = int(r["muestras"])
        r["base"] = os.path.join(folder, r["archivo"])
    return rows


class Clips(torch.utils.data.IterableDataset):
    """Recortes al azar. Se elige primero el cantante, para que los que tienen más horas no dominen."""

    def __init__(self, rows, frames, seed=1, content=False):
        self.rows, self.frames, self.seed, self.content = rows, frames, seed, content

    def __iter__(self):
        info = torch.utils.data.get_worker_info()
        rng = np.random.default_rng([self.seed, info.id if info else 0, int(torch.initial_seed() % 2 ** 31)])
        by = {}
        for r in self.rows:
            if r["muestras"] >= (self.frames + 2) * HOP:
                by.setdefault(r["cantante"], []).append(r)
        names = sorted(by)
        # sqrt de la duración: compromiso entre igualdad de cantantes y no repetir en exceso los pequeños
        p = np.array([math.sqrt(sum(r["muestras"] for r in by[n])) for n in names])
        dur = {n: np.cumsum([r["muestras"] for r in by[n]]) for n in names}
        p /= p.sum()
        while True:
            n = names[rng.choice(len(names), p=p)]
            r = by[n][int(np.searchsorted(dur[n], rng.random() * dur[n][-1], side="right"))]
            yield self.clip(r, int(rng.integers(0, r["muestras"] // HOP - self.frames)), 10 ** (rng.uniform(-6, 3) / 20))

    def clip(self, r, start, gain=1.0):
        x = np.fromfile(r["base"] + ".s16", np.int16, self.frames * HOP, offset=start * HOP * 2).astype(np.float32) / 32768
        f0 = np.fromfile(r["base"] + ".f0", np.float32, self.frames, offset=start * 4)
        out = {"x": np.clip(x * gain, -1, 1), "f0": f0, "cantante": int(r["id_cantante"])}
        if self.content:
            cv = np.fromfile(r["base"] + ".cv", np.float16).reshape(-1, 768).astype(np.float32)
            t = (start + np.arange(self.frames)) * HOP / SR * 50 - 0.5  # centro de cada trama de ContentVec (20 ms)
            t = np.clip(t, 0, len(cv) - 1)
            i = np.minimum(t.astype(int), len(cv) - 2) if len(cv) > 1 else np.zeros(len(t), int)
            w = (t - i)[:, None].astype(np.float32)
            out["cv"] = cv[i] * (1 - w) + cv[np.minimum(i + 1, len(cv) - 1)] * w
        return out


def loader(rows, frames, batch, seed, content=False, workers=6):
    return iter(torch.utils.data.DataLoader(Clips(rows, frames, seed, content), batch, num_workers=workers,
                                            persistent_workers=workers > 0, pin_memory=torch.cuda.is_available()))


def save(path, step, **modules):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    torch.save({"paso": step, **{k: m.state_dict() for k, m in modules.items()}}, path + ".tmp")
    os.replace(path + ".tmp", path)  # nunca queda un punto de control a medias


def resume(path, **modules):
    if not os.path.exists(path):
        return 0
    d = torch.load(path, map_location="cpu", weights_only=True)
    for k, m in modules.items():
        m.load_state_dict(d[k])
    print(f"Se continúa desde el paso {d['paso']}.")
    return d["paso"]


def export_onnx(net, args, path, inputs, outputs):
    import warnings
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    axes = {k: {1: "tramas"} for k in inputs + outputs if k != "cantante"}
    with warnings.catch_warnings():
        warnings.simplefilter("ignore")
        torch.onnx.export(net.cpu().eval(), args, path, dynamo=False, opset_version=17, input_names=inputs,
                          output_names=outputs, dynamic_axes=axes)
    import onnx
    onnx.checker.check_model(onnx.load(path))
    return os.path.getsize(path) / 1e6
