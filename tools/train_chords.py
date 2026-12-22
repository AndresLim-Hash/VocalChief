"""PoC-7/8: modelo causal de acordes (CRNN) sobre el espectro por semitono exportado por `VcPocChords ... export`.

Sin --entrenar solo comprueba datos, particiones, causalidad y exportación a ONNX: no ajusta ningún peso.

    python tools/train_chords.py                                  comprobación
    python tools/train_chords.py --entrenar --validacion progresion   validación cruzada (cifra de RNF-11, D-066)
    python tools/train_chords.py --entrenar --validacion guitarrista
    python tools/train_chords.py --entrenar --validacion ninguna      modelo final con todos los datos

Clases: 0-11 mayor, 12-23 menor, 24 = N; -1 = trama excluida. WCSR = tramas acertadas / tramas evaluables.
Dagstuhl (CC BY-NC-SA, uso privado, D-065) se parte por obra: en cada partición se entrena con una y se evalúa la otra.
"""
import argparse
import csv
import os
import re
import tempfile
from collections import defaultdict

import numpy as np
import torch
from torch import nn

BINS, CLASSES = 75, 25
CONTEXT = 4  # tramas anteriores que necesitan las convoluciones


def load(folder):
    items = []
    with open(os.path.join(folder, "index.csv"), encoding="utf-8") as f:
        for r in csv.DictReader(f):
            base = os.path.join(folder, r["nombre"])
            x = np.fromfile(base + ".f32", np.float32).reshape(-1, BINS) / 7.0
            y = np.fromfile(base + ".lab", np.int16).astype(np.int64)
            it = {"name": r["nombre"], "set": r["conjunto"], "x": x, "y": y}
            if r["conjunto"] == "guitarset":
                m = re.match(r"gs_(\d+)_([A-Za-z]+)(\d)-", r["nombre"])
                it.update(guitarrista=int(m[1]), estilo=m[2], progresion=int(m[3]))
            elif r["conjunto"].startswith("dagstuhl"):
                it["obra"] = 0 if "_LI_" in r["nombre"] else 1
            items.append(it)
    return items


def folds(items, mode):
    """Devuelve (nombre, entrenamiento, prueba) por partición."""
    if mode == "ninguna":
        return [("final", items, [])]
    out = []
    for k, v in enumerate(sorted({i[mode] for i in items if i["set"] == "guitarset"})):
        def is_test(i):
            if i["set"] == "guitarset":
                return i[mode] == v
            return "obra" in i and i["obra"] == k % 2
        out.append((f"{mode} {v}", [i for i in items if not is_test(i)], [i for i in items if is_test(i)]))
    return out


class ChordCrnn(nn.Module):
    def __init__(self, hidden=128):
        super().__init__()
        self.c1 = nn.Conv2d(1, 24, (3, 5), padding=(0, 2))
        self.c2 = nn.Conv2d(24, 32, (3, 5), padding=(0, 2), stride=(1, 3))
        self.proj = nn.Linear(32 * 25, hidden)
        self.gru = nn.GRU(hidden, hidden, batch_first=True)
        self.drop = nn.Dropout(0.3)
        self.out = nn.Linear(hidden, CLASSES)

    def forward(self, x, h):
        # x: (lote, CONTEXT + tramas, 75); salida: una por trama nueva. En el plugin se pasan las 4 tramas anteriores
        # y la nueva, y se conserva h: da lo mismo que procesar la pieza entera.
        z = x.unsqueeze(1)
        z = torch.relu(self.c1(z))
        z = torch.relu(self.c2(z))
        z = self.drop(torch.relu(self.proj(z.transpose(1, 2).flatten(2))))
        z, h = self.gru(z, h)
        return self.out(self.drop(z)), h


def with_context(x):
    return nn.functional.pad(x, (0, 0, CONTEXT, 0))


def zero_state(n, device):
    return torch.zeros(1, n, 128, device=device)


def transpose(x, y, k):
    z = np.zeros_like(x)
    if k >= 0:
        z[:, k:] = x[:, :BINS - k]
    else:
        z[:, :k] = x[:, -k:]
    major, minor = (y >= 0) & (y < 12), (y >= 12) & (y < 24)
    return z, np.where(major, (y + k) % 12, np.where(minor, 12 + (y - 12 + k) % 12, y))


def batch(train, rng, size, frames, device):
    # Reparto por conjunto para que el sintético no domine sobre el audio real.
    share = {"guitarset": 0.6, "sintetico": 0.125, "sintetico_voz": 0.125, "dagstuhl_solo_eval": 0.15}
    by = defaultdict(list)
    for i in train:
        by[i["set"]].append(i)
    names = list(by)
    p = np.array([share[n] for n in names])
    xs, ys = np.zeros((size, frames, BINS), np.float32), np.full((size, frames), -1, np.int64)
    for b in range(size):
        pool = by[names[rng.choice(len(names), p=p / p.sum())]]
        it = pool[rng.integers(len(pool))]
        s = rng.integers(max(1, len(it["y"]) - frames + 1))
        x, y = transpose(it["x"][s:s + frames], it["y"][s:s + frames], int(rng.integers(-5, 7)))
        xs[b, :len(y)], ys[b, :len(y)] = x, y
    return torch.from_numpy(xs).to(device), torch.from_numpy(ys).to(device)


def fit(train, steps, seed, device):
    torch.manual_seed(seed)
    rng = np.random.default_rng(seed)
    net = ChordCrnn().to(device)
    opt = torch.optim.AdamW(net.parameters(), 2e-3, weight_decay=1e-2)
    # Número de pasos fijo: no se usa la partición de prueba para decidir cuándo parar.
    sched = torch.optim.lr_scheduler.OneCycleLR(opt, 2e-3, total_steps=steps)
    loss_fn = nn.CrossEntropyLoss(ignore_index=-1, label_smoothing=0.05)
    net.train()
    for step in range(steps):
        x, y = batch(train, rng, 32, 430, device)
        logits, _ = net(with_context(x), zero_state(len(x), device))
        loss = loss_fn(logits.reshape(-1, CLASSES), y.reshape(-1))
        opt.zero_grad()
        loss.backward()
        nn.utils.clip_grad_norm_(net.parameters(), 1.0)
        opt.step()
        sched.step()
        if (step + 1) % 500 == 0:
            print(f"  paso {step + 1}/{steps}: pérdida {loss.item():.3f}", flush=True)
    return net.eval()


@torch.no_grad()
def score(net, items, acc, device):
    for i in items:
        logits, _ = net(with_context(torch.from_numpy(i["x"])[None].to(device)), zero_state(1, device))
        pred, ok = logits[0].argmax(1).cpu().numpy(), i["y"] >= 0
        for key in (i["set"], i["set"] + " " + i["estilo"] if "estilo" in i else None):
            if key:
                acc[key][0] += int((pred[ok] == i["y"][ok]).sum())
                acc[key][1] += int(ok.sum())


def export(net, path):
    net = net.cpu().eval()
    torch.onnx.export(net, (torch.zeros(1, CONTEXT + 1, BINS), zero_state(1, "cpu")), path, dynamo=False, opset_version=17,
                      input_names=["espectro", "estado"], output_names=["logits", "estado_nuevo"])


def check(items, device):
    for mode in ("guitarrista", "progresion"):
        for name, tr, te in folds(items, mode):
            assert not {i["name"] for i in tr} & {i["name"] for i in te}
            print(f"{name}: {len(tr)} piezas de entrenamiento, {len(te)} de prueba")
    x, y = items[0]["x"][:50], items[0]["y"][:50]
    x2, y2 = transpose(*transpose(x, y, 3), -3)
    assert (y2 == y).all() and np.allclose(x2[:, :-3], x[:, :-3])
    net = ChordCrnn().to(device).eval()
    with torch.no_grad():
        a = torch.rand(1, 200, BINS, device=device)
        b = a.clone()
        b[:, 120:] = torch.rand(1, 80, BINS, device=device)
        pa, pb = with_context(a), with_context(b)
        la, lb = net(pa, zero_state(1, device))[0], net(pb, zero_state(1, device))[0]
        h, stream = zero_state(1, device), []
        for i in range(200):
            o, h = net(pa[:, i:i + CONTEXT + 1], h)
            stream.append(o)
    assert torch.allclose(la[:, :120], lb[:, :120], atol=1e-4) and not torch.allclose(la[:, 120:], lb[:, 120:], atol=1e-4)
    assert torch.allclose(torch.cat(stream, 1), la, atol=1e-4)
    print(f"Causal, y trama a trama da lo mismo que la pieza entera. {sum(p.numel() for p in net.parameters())} parámetros, en {device}.")
    with tempfile.TemporaryDirectory() as d:
        import onnx
        path = os.path.join(d, "prueba.onnx")
        export(net, path)
        onnx.checker.check_model(onnx.load(path))
        print(f"Exportación a ONNX correcta ({os.path.getsize(path) / 1024:.0f} KB). No se ha entrenado nada.")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--datos", default="data/features")
    ap.add_argument("--entrenar", action="store_true")
    ap.add_argument("--validacion", choices=["progresion", "guitarrista", "ninguna"], default="progresion")
    ap.add_argument("--pasos", type=int, default=4000)
    ap.add_argument("--semilla", type=int, default=1)
    ap.add_argument("--salida", default="data/models/acordes.onnx")
    a = ap.parse_args()
    device = "cuda" if torch.cuda.is_available() else "cpu"
    items = load(a.datos)
    if not a.entrenar:
        return check(items, device)
    acc = defaultdict(lambda: [0, 0])
    for name, tr, te in folds(items, a.validacion):
        print(f"{name}: {len(tr)} / {len(te)} piezas", flush=True)
        net = fit(tr, a.pasos, a.semilla, device)
        score(net, te, acc, device)
        if a.validacion == "ninguna":
            os.makedirs(os.path.dirname(a.salida), exist_ok=True)
            export(net, a.salida)
            print("Modelo en", a.salida)
    for k in sorted(acc):
        print(f"{k}: WCSR majmin {100 * acc[k][0] / acc[k][1]:.1f} %")


if __name__ == "__main__":
    main()
