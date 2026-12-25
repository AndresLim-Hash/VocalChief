"""Descarga los datos de voz para los modelos CLONE e INDEPENDENT (PoC-7) en data/voces. Reanudable; verifica cada archivo.

    python -I tools/download_voice_data.py gtsinger|vocalset|csd|esmuc|cantoria|m4singer|contentvec

Licencias en docs/DECISION_LOG.md (D-067). GTSinger: solo canto (sin Paired_Speech); los archivos se guardan por huella y
la correspondencia con idioma, técnica y canción queda en gtsinger/index.csv (los nombres originales no son válidos en Windows).
"""
import concurrent.futures as cf
import csv
import hashlib
import json
import os
import re
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import zipfile

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data", "voces")
GT = "https://huggingface.co/{}datasets/AaronZ345/GTSinger/{}"
GT_REV = "d78cd68d00135b1995da03f25fccb3a221efd8c1"
ZIPS = {
    "vocalset": ("https://zenodo.org/api/records/10200775/files/VocalSet.zip/content", 2488206010, "8d39344bbc775aa040840783ae73cfa4"),
    "csd": ("https://zenodo.org/api/records/2649950/files/ChoralSingingDataset.zip/content", 1071185446, "7a9643609a1c3902b5255d78dbba3303"),
    "esmuc": ("https://zenodo.org/api/records/5848990/files/EsmucChoirDataset_v1.0.0.zip/content", None, "ba2b4b5c4326dbe0a6d391167fa30574"),
    "cantoria": ("https://zenodo.org/api/records/5878677/files/CantoriaDataset_v1.0.0.zip/content", None, "16dd44822ebb4aa487d3f9de7727235a"),
    # Enlace oficial de los autores; no publican suma de comprobación: se comprueba el CRC de cada archivo del zip.
    "m4singer": ("https://drive.usercontent.google.com/download?id=1xC37E59EWRRFFLdG3aJkVqwtLDgtFNqW&export=download&confirm=t", None, None),
}


def fetch_big(url, dst, size):
    part = dst + ".part"
    for attempt in range(30):
        have = os.path.getsize(part) if os.path.exists(part) else 0
        if size and have == size:
            break
        try:
            r = urllib.request.urlopen(urllib.request.Request(url, headers={"Range": f"bytes={have}-", "User-Agent": "dataset-downloader/1.0"}), timeout=90)
            if "text/html" in (r.headers.get("Content-Type") or ""):
                text = re.sub(r"<style.*?</style>|<[^>]+>", " ", r.read(20000).decode("utf-8", "replace"), flags=re.S)
                sys.exit("El servidor ha devuelto una página en vez del archivo: " + " ".join(text.split())[:300])
            if r.status == 206:
                size = int(r.headers["Content-Range"].split("/")[1])
            else:
                have, size = 0, int(r.headers.get("Content-Length") or 0) or size
            with open(part, "ab" if have else "wb") as f:
                mark = time.time()
                while chunk := r.read(1 << 20):
                    f.write(chunk)
                    if time.time() - mark > 60:
                        mark = time.time()
                        print(f"{os.path.basename(dst)}: {f.tell() / 1e9:.2f} de {(size or 0) / 1e9:.2f} GB", flush=True)
            if size and os.path.getsize(part) == size:
                break
        except (OSError, urllib.error.URLError) as e:
            print("reintento:", e, flush=True)
            time.sleep(min(60, 5 * (attempt + 1)))
    else:
        sys.exit("No se ha podido completar " + dst)
    os.replace(part, dst)


def archive(name):
    url, size, md5 = ZIPS[name]
    os.makedirs(os.path.join(ROOT, "zip"), exist_ok=True)
    dst = os.path.join(ROOT, "zip", name + ".zip")
    if not os.path.exists(dst):
        fetch_big(url, dst, size)
    if md5:
        h = hashlib.md5()
        with open(dst, "rb") as f:
            while b := f.read(1 << 22):
                h.update(b)
        assert h.hexdigest() == md5, "MD5 distinto en " + dst
    out, n = os.path.join(ROOT, name), 0
    with zipfile.ZipFile(dst) as z:
        for m in z.infolist():
            low = m.filename.lower()
            if m.is_dir() or "__macosx" in low or not low.endswith((".wav", ".mid", ".midi", ".json", ".csv", ".txt", ".md", ".f0", ".lab")):
                continue
            parts = [re.sub(r'[<>:"|?*\x00-\x1f]', "_", p).rstrip(" .") for p in m.filename.replace("\\", "/").split("/")]
            parts = [p for p in parts if p not in ("", ".", "..")]
            path = os.path.join(out, *parts)
            if os.path.exists(path) and os.path.getsize(path) == m.file_size:
                n += 1
                continue
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with z.open(m) as s, open(path, "wb") as f:  # zipfile comprueba el CRC al leer
                while b := s.read(1 << 20):
                    f.write(b)
            n += 1
    print(f"{name}: {n} archivos en {out}", flush=True)


class Pace:
    """Hugging Face admite 3000 peticiones cada 5 minutos sin cuenta: se piden 9 por segundo como mucho."""
    def __init__(self, per_s):
        self.dt, self.t, self.lock = 1 / per_s, 0.0, threading.Lock()

    def wait(self):
        with self.lock:
            self.t = max(self.t + self.dt, time.time())
            d = self.t - time.time()
        time.sleep(max(0, d))


def gt_list(lang):
    u, out = GT.format("api/", f"tree/{GT_REV}/{lang}?recursive=true&limit=1000"), []
    while u:
        r = urllib.request.urlopen(u, timeout=90)
        out += json.load(r)
        m = re.search(r'<([^>]+)>; rel="next"', r.headers.get("Link") or "")
        u = m and m[1]
    return [x for x in out if x["path"].endswith(".wav") and "Paired_Speech" not in x["path"]]


def gtsinger():
    langs = ["Chinese", "English", "French", "German", "Italian", "Japanese", "Korean", "Russian", "Spanish"]
    out, pace = os.path.join(ROOT, "gtsinger"), Pace(9)
    os.makedirs(out, exist_ok=True)
    with cf.ThreadPoolExecutor(9) as ex:
        files = [x for r in ex.map(gt_list, langs) for x in r]
    with open(os.path.join(out, "index.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["archivo", "cantante", "tecnica", "cancion", "grupo", "original"])
        for x in files:
            p = x["path"].split("/")
            w.writerow([f"{p[1]}/{x['lfs']['oid'][:20]}.wav", p[1], p[2], p[3], p[-2], x["path"]])
    total, done, bad, start = sum(x["size"] for x in files), [0, 0], [], time.time()

    def one(x):
        sha = x["lfs"]["oid"]
        d = os.path.join(out, x["path"].split("/")[1])
        path = os.path.join(d, sha[:20] + ".wav")
        if not (os.path.exists(path) and os.path.getsize(path) == x["size"]):
            os.makedirs(d, exist_ok=True)
            for attempt in range(8):
                try:
                    pace.wait()
                    b = urllib.request.urlopen(GT.format("", f"resolve/{GT_REV}/" + urllib.parse.quote(x["path"])), timeout=90).read()
                    if hashlib.sha256(b).hexdigest() == sha:
                        tmp = f"{path}.{threading.get_ident()}.part"
                        with open(tmp, "wb") as f:
                            f.write(b)
                        os.replace(tmp, path)
                        break
                except OSError as e:
                    time.sleep(60 if getattr(e, "code", 0) == 429 else 3 * (attempt + 1))
            else:
                bad.append(x["path"])
        done[0] += 1
        done[1] += x["size"]
        if done[0] % 500 == 0:
            print(f"GTSinger: {done[0]}/{len(files)}, {done[1] / 1e9:.1f} de {total / 1e9:.1f} GB, {(time.time() - start) / 60:.0f} min", flush=True)

    with cf.ThreadPoolExecutor(16) as ex:
        list(ex.map(one, files))
    print(f"GTSinger: {len(files) - len(bad)} de {len(files)} archivos verificados (SHA-256).", flush=True)
    if bad:
        sys.exit(f"Faltan {len(bad)}; vuelve a lanzar el script. Ejemplo: {bad[0]}")


def contentvec():
    rid, rev = "lengyue233/content-vec-best", "ab04aa7067b99ee05cc82499bc64916b980a1967"
    out = os.path.join(os.path.dirname(ROOT), "models", "contentvec")
    os.makedirs(out, exist_ok=True)
    info = json.load(urllib.request.urlopen(f"https://huggingface.co/api/models/{rid}/tree/{rev}", timeout=60))
    for name in ("config.json", "pytorch_model.bin"):
        x = next(i for i in info if i["path"] == name)
        dst = os.path.join(out, name)
        if not os.path.exists(dst):
            fetch_big(f"https://huggingface.co/{rid}/resolve/{rev}/{name}", dst, x["size"])
        if "lfs" in x:
            with open(dst, "rb") as f:
                assert hashlib.sha256(f.read()).hexdigest() == x["lfs"]["oid"], "SHA-256 distinto: " + name
    print("ContentVec verificado en", out)


if __name__ == "__main__":
    what = sys.argv[1] if len(sys.argv) > 1 else ""
    if what in ZIPS:
        archive(what)
    elif what in ("gtsinger", "contentvec"):
        globals()[what]()
    else:
        sys.exit(__doc__)
