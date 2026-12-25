"""PoC-8: exporta ContentVec a ONNX (si falta) y escribe en data/poc8 entradas reales y salidas de PyTorch.

    python tools/ml/poc8_reference.py      después: build\\VcPocRuntime.exe data\\poc8

VcPocRuntime ejecuta los mismos modelos con ONNX Runtime en C++, compara con estas salidas y mide el coste.
"""
import os
import sys

import numpy as np
import torch
from scipy.signal import resample_poly

sys.path.insert(0, "tools")
from train_chords import BINS, load, with_context  # noqa: E402
from train_independent import VoiceNet, level_of  # noqa: E402
from voice import HOP, SR, Envelope, load_index, pitch_input, resume  # noqa: E402

OUT, SECONDS, SINGER = "data/poc8", 32, 4  # 32 s: trozo de 30 s con 1 s de contexto a cada lado, como en el entrenamiento


def write(name, t):
    np.ascontiguousarray(t.numpy() if torch.is_tensor(t) else t, np.float32).tofile(os.path.join(OUT, name + ".f32"))


@torch.no_grad()
def main():
    from transformers import HubertModel
    os.makedirs(OUT, exist_ok=True)
    cvnet = HubertModel.from_pretrained("data/models/contentvec", local_files_only=True, attn_implementation="eager").eval()
    path = "data/models/contentvec/contentvec.onnx"
    if not os.path.exists(path):
        class Hidden(torch.nn.Module):
            def __init__(self):
                super().__init__()
                self.net = cvnet

            def forward(self, x):
                return self.net(x).last_hidden_state
        torch.onnx.export(Hidden().eval(), (torch.randn(1, 32400),), path, dynamo=False, opset_version=17, input_names=["audio"],
                          output_names=["contenido"], dynamic_axes={"audio": {1: "muestras"}, "contenido": {1: "tramas"}})

    # Voz real: canciones de prueba de una cantante, seguidas, hasta 32 s
    rows = load_index("data/voces44")
    frames, x, f0 = SECONDS * SR // HOP, [], []
    for r in (r for r in rows if r["cantante"] == "gt_ES-Soprano-1" and r["conversion"] == "prueba"):
        n = r["muestras"] // HOP
        x.append(np.fromfile(r["base"] + ".s16", np.int16, n * HOP)), f0.append(np.fromfile(r["base"] + ".f0", np.float32, n))
        if sum(map(len, f0)) >= frames:
            break
    x, f0 = np.concatenate(x)[:frames * HOP].astype(np.float32) / 32768, np.concatenate(f0)[:frames]
    assert len(f0) == frames
    a = np.pad(resample_poly(x, 160, 441).astype(np.float32), (200, 200))
    h = cvnet(torch.from_numpy(a)[None]).last_hidden_state
    write("voz_16k", a), write("contenido", h[0]), write("lead_44k", x), write("lead_f0", f0)

    names = {r["cantante"] for r in rows}
    net = VoiceNet(len(names)).eval()
    assert resume("data/models/independent/ultimo.pt", net=net)
    t = np.clip(np.arange(frames) * HOP / SR * 50 - 0.5, 0, h.shape[1] - 1)
    i = np.minimum(t.astype(int), h.shape[1] - 2)
    w = torch.from_numpy((t - i).astype(np.float32))[:, None]
    cv = (h[0][i] * (1 - w) + h[0][i + 1] * w)[None]
    f = torch.from_numpy(f0)[None]
    level = level_of(Envelope()(torch.from_numpy(x)[None], f))
    p = pitch_input(f)
    write("ind_contenido", cv), write("ind_tono", p), write("ind_nivel", level)
    write("ind_envolvente", net(cv, p, level, torch.tensor([SINGER])))

    # Acordes: 1000 tramas de una pieza de GuitarSet; el orden de las tramas anteriores va delante, a cero
    item = next(i for i in load("data/features") if i["set"] == "guitarset" and len(i["x"]) >= 1000)
    write("acordes_espectro", with_context(torch.from_numpy(item["x"][:1000])[None]))
    from onnx.reference import ReferenceEvaluator
    ref, state, out = ReferenceEvaluator("data/models/acordes.onnx"), np.zeros((1, 1, 128), np.float32), []
    spec = np.fromfile(os.path.join(OUT, "acordes_espectro.f32"), np.float32).reshape(-1, BINS)
    for k in range(1000):
        o, state = ref.run(None, {"espectro": spec[None, k:k + 5], "estado": state})
        out.append(o.reshape(-1))
    write("acordes_logits", np.stack(out))
    print(f"data/poc8: {SECONDS} s de voz ({frames} tramas, {h.shape[1]} de ContentVec) y 1000 tramas de acordes.")


if __name__ == "__main__":
    main()
