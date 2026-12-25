"""Prepara data/voces44 a partir de los sets descargados (tools/download_voice_data.py). Reanudable.

    .venv-ml/Scripts/python.exe tools/ml/prepare.py audio       44,1 kHz mono int16 + index.csv (recorta silencios largos)
    build/VcF0Export.exe data/voces44                           F0 con el detector del plugin
    .venv-ml/Scripts/python.exe tools/ml/prepare.py contenido   características de ContentVec (solo para INDEPENDENT)
"""
import csv
import glob
import hashlib
import math
import multiprocessing as mp
import os
import re
import sys

import numpy as np

SR = 44100
SRC, DST = "data/voces", os.environ.get("VC_VOCES", "data/voces44")
# Cantantes que el vocoder no ve nunca: miden si funciona con voces nuevas (la del usuario lo será).
UNSEEN = {"gt_EN-Tenor-1", "gt_ES-Soprano-1", "vs_male3", "vs_female5"}


def sources():
    """(ruta, cantante, canción). Solo voz solista: en los coros (CSD, ESMUC, Cantoría, Dagstuhl) los micros recogen a los
    vecinos y el modelo aprendería a mezclar voces; quedan para evaluar armonías. La canción decide el reparto, para no tener la misma en entrenamiento y prueba."""
    out = []
    p = os.path.join(SRC, "gtsinger", "index.csv")
    if os.path.exists(p):
        for r in csv.DictReader(open(p, encoding="utf-8")):
            out.append((os.path.join(SRC, "gtsinger", r["archivo"]), "gt_" + r["cantante"], r["cancion"]))
    for f in glob.glob(os.path.join(SRC, "m4singer", "**", "*.wav"), recursive=True):
        d = os.path.basename(os.path.dirname(f))
        out.append((f, "m4_" + d.split("#")[0], d.split("#")[-1]))
    for f in glob.glob(os.path.join(SRC, "vocalset", "**", "*.wav"), recursive=True):
        m = re.search(r"[\\/]((?:fe)?male\d+)[\\/]", f)
        if m and "__" not in os.path.basename(f)[:2]:
            out.append((f, "vs_" + m[1], os.path.basename(os.path.dirname(f))))
    seen, uniq = set(), []
    for s in out:
        if s[0] not in seen and os.path.exists(s[0]):
            seen.add(s[0])
            uniq.append(s)
    return uniq


def convert(job):
    path, singer, song = job
    import soundfile as sf
    from scipy.signal import resample_poly
    name = singer + "/" + hashlib.sha1(os.path.relpath(path, SRC).replace("\\", "/").encode()).hexdigest()[:16]
    dst = os.path.join(DST, name + ".s16")
    if not os.path.exists(dst):
        try:
            x, sr = sf.read(path, dtype="float32", always_2d=True)
        except Exception as e:
            return path, str(e)
        x = x.mean(1)
        if sr < 40000 or len(x) < sr // 2:
            return path, f"descartado: {sr} Hz, {len(x) / sr:.2f} s"
        if sr != SR:
            g = math.gcd(sr, SR)
            x = resample_poly(x, SR // g, sr // g).astype(np.float32)
        peak = np.abs(x).max()
        if peak < 1e-3:
            return path, "descartado: silencio"
        x *= 0.7 / peak
        # Quita los silencios de más de 0,5 s (pistas de coro con compases de espera), dejando 0,25 s a cada lado
        h = SR // 100
        e = np.sqrt((x[:len(x) // h * h].reshape(-1, h) ** 2).mean(1))
        on = np.convolve(e > 10 ** (-50 / 20), np.ones(51), "same") > 0.5
        x = x[:len(on) * h].reshape(-1, h)[on].reshape(-1)
        if len(x) < SR:
            return path, "descartado: menos de 1 s de voz"
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        np.round(np.clip(x, -1, 1) * 32767).astype(np.int16).tofile(dst + ".tmp")
        os.replace(dst + ".tmp", dst)
    return name, singer, song, os.path.getsize(dst) // 2


def audio():
    jobs = sources()
    os.makedirs(DST, exist_ok=True)
    with mp.Pool(10) as pool:
        res = []
        for r in pool.imap_unordered(convert, jobs, 16):
            res.append(r)
            if len(res) % 5000 == 0:
                print(f"{len(res)}/{len(jobs)}", flush=True)
    bad, ok = [r for r in res if len(r) == 2], sorted(r for r in res if len(r) == 4)
    ids = {s: i for i, s in enumerate(sorted({r[1] for r in ok}))}
    with open(os.path.join(DST, "index.csv.tmp"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["archivo", "cantante", "id_cantante", "cancion", "muestras", "vocoder", "conversion"])
        for name, singer, song, n in ok:
            h = int(hashlib.sha1((singer + song).encode()).hexdigest(), 16) % 100
            w.writerow([name, singer, ids[singer], re.sub(r"[,\r\n]", " ", song), n,
                        "prueba" if singer in UNSEEN else "entrena", "prueba" if h < 4 else "entrena"])
    os.replace(os.path.join(DST, "index.csv.tmp"), os.path.join(DST, "index.csv"))
    hours = {}
    for _, s, _, n in ok:
        hours[s] = hours.get(s, 0) + n / SR / 3600
    print(f"{len(ok)} archivos, {len(ids)} cantantes, {sum(hours.values()):.1f} h. Descartados: {len(bad)}")
    for s in sorted(hours):
        print(f"  {s}: {hours[s]:.2f} h")
    for b in bad[:8]:
        print("  ", *b)


def content():
    import torch
    from scipy.signal import resample_poly
    from transformers import HubertModel
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from voice import load_index
    dev = "cuda" if torch.cuda.is_available() else "cpu"
    net = HubertModel.from_pretrained("data/models/contentvec", local_files_only=True).to(dev).eval()
    todo = [r for r in load_index(DST) if not os.path.exists(r["base"] + ".cv")]
    todo.sort(key=lambda r: r["muestras"])
    print(len(todo), "archivos pendientes", flush=True)
    from concurrent.futures import ThreadPoolExecutor

    def read(r):
        x = np.fromfile(r["base"] + ".s16", np.int16).astype(np.float32) / 32768
        return r, resample_poly(x, 160, 441).astype(np.float32)

    done = 0
    with ThreadPoolExecutor(6) as ex, torch.inference_mode(), torch.autocast(dev, torch.float16, enabled=dev == "cuda"):
        for at in range(0, len(todo), 64):
            for r, x in ex.map(read, todo[at:at + 64]):
                parts = []
                for s in range(0, len(x), 16000 * 30):  # trozos de 30 s con 1 s de contexto a cada lado
                    a = max(0, s - 16000)
                    b = min(len(x), s + 16000 * 31)
                    y = np.pad(x[a:b], (200, 200))  # centra cada trama de 25 ms en su paso de 20 ms
                    h = net(torch.from_numpy(y)[None].to(dev)).last_hidden_state[0].float().cpu().numpy()
                    k = (s - a) // 320
                    parts.append(h[k:k + (min(len(x), s + 480000) - s + 319) // 320])
                np.concatenate(parts).astype(np.float16).tofile(r["base"] + ".cv.tmp")
                os.replace(r["base"] + ".cv.tmp", r["base"] + ".cv")
                done += 1
            if at // 64 % 40 == 0:
                print(f"{done}/{len(todo)}", flush=True)
    print("ContentVec terminado:", done, "archivos")


if __name__ == "__main__":
    {"audio": audio, "contenido": content}[sys.argv[1]]()
