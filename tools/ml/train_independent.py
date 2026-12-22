"""PoC-7, INDEPENDENT: convierte la lead en la voz de otro cantante del banco.

ContentVec (qué se canta) + tono + nivel + cantante -> envolvente de esa voz; el vocoder de CLONE la convierte en audio.
Sin --entrenar solo comprueba. Entrenar primero CLONE: sin su punto de control no se pueden generar los WAV de escucha.

    python tools/ml/train_independent.py | --entrenar | --evaluar
"""
import argparse
import os
import time

import numpy as np
import torch
from torch import nn
from torch.nn import functional as F

from voice import HOP, MELS, SR, Block, Clips, Envelope, Vocoder, export_onnx, load_index, loader, pitch_input, resume, save

FRAMES, OUT = 256, "data/models/independent"


class VoiceNet(nn.Module):
    def __init__(self, singers, dim=384, blocks=10):
        super().__init__()
        self.cv, self.cond, self.spk = nn.Linear(768, dim), nn.Linear(3, dim), nn.Embedding(singers, dim)
        self.inp = nn.Conv1d(dim, dim, 7, padding=3)
        self.blocks = nn.ModuleList(Block(dim) for _ in range(blocks))
        self.drop, self.norm, self.out = nn.Dropout(0.1), nn.LayerNorm(dim), nn.Linear(dim, MELS)

    def forward(self, content, pitch, level, singer):
        s = self.spk(singer).unsqueeze(1)
        x = self.drop(self.cv(content)) + self.cond(torch.cat([pitch, level], -1)) + s
        x = self.inp(x.transpose(1, 2)).transpose(1, 2)
        for b in self.blocks:
            x = b(x + s)
        return self.out(self.norm(x)) * 5 - 5 + level * 5


def level_of(env):
    """Nivel por trama centrado, igual que verá el plugin: media de la envolvente logarítmica en la zona de voz."""
    return (torch.logsumexp(env[..., 5:60], -1, keepdim=True) + 1) / 5


def losses(net, env, b, dev):
    f0, cv, spk = b["f0"].to(dev), b["cv"].to(dev), b["cantante"].to(dev)
    with torch.autocast(dev, torch.bfloat16, enabled=dev == "cuda"):
        p = net(cv, pitch_input(f0), level_of(env), spk)
    p = p.float()
    d = lambda v, k: v[:, k:] - v[:, :-k]
    return F.l1_loss(p, env) + 0.5 * F.l1_loss(d(p, 1), d(env, 1)) + 0.5 * F.l1_loss(p[..., 1:] - p[..., :-1], env[..., 1:] - env[..., :-1])


def train(a, rows, singers, dev):
    net, envf = VoiceNet(singers).to(dev), Envelope().to(dev)
    opt = torch.optim.AdamW(net.parameters(), 3e-4, betas=(0.9, 0.99), weight_decay=1e-2)
    ck = os.path.join(OUT, "ultimo.pt")
    step, t0 = resume(ck, net=net, opt=opt), time.time()
    it = loader([r for r in rows if r["conversion"] == "entrena"], FRAMES, a.lote, step + 1, content=True)
    while step < a.pasos:
        for g in opt.param_groups:
            g["lr"] = float(3e-4 * min(1, (step + 1) / 1000) * 0.5 * (1 + np.cos(np.pi * step / a.pasos)))
        b = next(it)
        loss = losses(net, envf(b["x"].to(dev), b["f0"].to(dev)), b, dev)
        opt.zero_grad()
        loss.backward()
        nn.utils.clip_grad_norm_(net.parameters(), 1.0)
        opt.step()
        step += 1
        if step % 200 == 0:
            print(f"paso {step}/{a.pasos}: {loss.item():.4f}, {(time.time() - t0) / 60:.0f} min", flush=True)
            if not torch.isfinite(loss):
                raise SystemExit("Pérdida no finita: se conserva el último punto de control.")
        if step % 2000 == 0 or step == a.pasos:
            save(ck, step, net=net, opt=opt)


@torch.no_grad()
def evaluate(net, rows, names, dev):
    import soundfile as sf
    net.eval()
    envf, voc = Envelope().to(dev), Vocoder().to(dev).eval()
    listen = resume("data/models/clone/ultimo.pt", voc=voc) > 0
    test = [r for r in rows if r["conversion"] == "prueba" and r["muestras"] > 700 * HOP]
    clips, rng, tot = Clips(test, 640, content=True), np.random.default_rng(7), []
    for i in range(min(60, len(test))):
        r = test[rng.integers(len(test))]
        c = clips.clip(r, int(rng.integers(0, r["muestras"] // HOP - 640)))
        b = {k: torch.as_tensor(v)[None].to(dev) for k, v in c.items()}
        env = envf(b["x"], b["f0"])
        tot.append(F.l1_loss(net(b["cv"], pitch_input(b["f0"]), level_of(env), b["cantante"]), env).item() * 10 / np.log(10))
        if listen and i < 6:
            d = os.path.join(OUT, "escucha")
            os.makedirs(d, exist_ok=True)
            sf.write(os.path.join(d, f"{i}_{r['cantante']}_original.wav"), c["x"], SR)
            for j in rng.choice(len(names), 4, replace=False):
                e = net(b["cv"], pitch_input(b["f0"]), level_of(env), torch.tensor([j], device=dev))
                sf.write(os.path.join(d, f"{i}_{r['cantante']}_como_{names[j]}.wav"), voc(e, b["f0"], 640 * HOP)[0].cpu().numpy(), SR)
    print(f"Canciones no vistas: error de envolvente {np.mean(tot):.2f} dB ({len(tot)} fragmentos)")


def example(singer=0):
    return torch.zeros(1, 50, 768), pitch_input(torch.full((1, 50), 220.0)), torch.zeros(1, 50, 1), torch.tensor([singer])


NAMES = ["contenido", "tono", "nivel", "cantante"], ["envolvente"]


def check(a, rows, singers, dev):
    tr, te = [r for r in rows if r["conversion"] == "entrena"], [r for r in rows if r["conversion"] == "prueba"]
    assert not {(r["cantante"], r["cancion"]) for r in tr} & {(r["cantante"], r["cancion"]) for r in te} and te
    assert {r["cantante"] for r in tr} == {r["cantante"] for r in rows}, "Hay cantantes sin datos de entrenamiento"
    for k, v in (("entrenamiento", tr), ("prueba", te)):
        print(f"{k}: {len(v)} archivos, {sum(r['muestras'] for r in v) / SR / 3600:.1f} h")
    print("Banco de voces:", singers)
    net, envf = VoiceNet(singers).to(dev), Envelope().to(dev)
    it, times = loader(tr, FRAMES, a.lote, 1, content=True, workers=2), []
    for _ in range(6):
        b = next(it)
        t0 = time.time()
        loss = losses(net, envf(b["x"].to(dev), b["f0"].to(dev)), b, dev)
        loss.backward()  # solo mide memoria y tiempo
        assert all(torch.isfinite(p.grad).all() for p in net.parameters())
        net.zero_grad()
        if dev == "cuda":
            torch.cuda.synchronize()
        times.append(time.time() - t0)
    per = float(np.median(times[2:]))
    print(f"Lote de {a.lote}: {per * 1000:.0f} ms por paso, {torch.cuda.max_memory_allocated() / 1e9 if dev == 'cuda' else 0:.1f} GB de GPU; {a.pasos} pasos son unas {per * a.pasos / 3600:.1f} h (sin contar la lectura de disco).")
    p = os.path.join(OUT, "prueba.onnx")
    mb = export_onnx(net, example(), p, *NAMES)
    os.remove(p)
    print(f"Exportación a ONNX correcta ({mb:.0f} MB). No se ha entrenado nada.")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--datos", default="data/voces44")
    ap.add_argument("--entrenar", action="store_true")
    ap.add_argument("--evaluar", action="store_true")
    ap.add_argument("--pasos", type=int, default=100000)
    ap.add_argument("--lote", type=int, default=32)
    a = ap.parse_args()
    dev = "cuda" if torch.cuda.is_available() else "cpu"
    rows = load_index(a.datos)
    bank = sorted({(int(r["id_cantante"]), r["cantante"]) for r in rows})
    names = [n for _, n in bank]
    if [i for i, _ in bank] != list(range(len(bank))):
        raise SystemExit("index.csv incompleto: los números de cantante no son correlativos. Repite `prepare.py audio`.")
    if not (a.entrenar or a.evaluar):
        return check(a, rows, len(names), dev)
    if a.entrenar:
        train(a, rows, len(names), dev)
    net = VoiceNet(len(names)).to(dev)
    if not resume(os.path.join(OUT, "ultimo.pt"), net=net):
        raise SystemExit("No hay ningún modelo entrenado.")
    evaluate(net, rows, names, dev)
    mb = export_onnx(net, example(), os.path.join(OUT, "independent.onnx"), *NAMES)
    with open(os.path.join(OUT, "voces.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(names))
    print(f"{OUT}/independent.onnx ({mb:.0f} MB)")


if __name__ == "__main__":
    main()
