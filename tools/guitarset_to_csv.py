"""PoC-5: convierte las anotaciones JAMS de GuitarSet (CC BY 4.0) a CSV sencillos para VcPocChords.

Uso: python -I tools/guitarset_to_csv.py <carpeta con .jams> <carpeta de salida>

Para cada pieza de acompañamiento (*_comp.jams) escribe <id>.csv con una línea por acorde:
    inicio,fin,raiz,triada,etiqueta
raiz: 0-11 o -1 (N); triada: M, m, N o X (fuera de majmin, se excluye como en mir_eval).
Usa los acordes *tocados* (segunda anotación de acordes); la primera (la partitura) va a <id>_partitura.csv.
También escribe <id>_beats.csv (instantes de beat) y añade la tonalidad a tonalidades.csv.
"""
import csv
import json
import os
import sys

NOTES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
MAJ = {"maj", "7", "maj7", "maj6", "9", "maj9", "11", "13"}
MIN = {"min", "min7", "min6", "min9", "minmaj7", "min11", "min13"}


def parse_root(s):
    pc = NOTES[s[0]]
    for ch in s[1:]:
        pc += 1 if ch == "#" else -1 if ch == "b" else 0
    return pc % 12


def reduce(label):
    if label in ("N", "X"):
        return -1, "N" if label == "N" else "X"
    root_s, _, rest = label.partition(":")
    quality = (rest or "maj").split("/")[0].split("(")[0] or "maj"
    root = parse_root(root_s)
    if quality in MAJ:
        return root, "M"
    if quality in MIN:
        return root, "m"
    return root, "X"


def main(src, dst):
    os.makedirs(dst, exist_ok=True)
    keys = []
    n = 0
    for name in sorted(os.listdir(src)):
        if not name.endswith("_comp.jams"):
            continue
        with open(os.path.join(src, name), encoding="utf-8") as f:
            jam = json.load(f)
        base = name[: -len(".jams")]
        chords = [a for a in jam["annotations"] if a["namespace"] == "chord"]
        for idx, suffix in ((1, ""), (0, "_partitura")):
            if idx >= len(chords):
                continue
            with open(os.path.join(dst, base + suffix + ".csv"), "w", newline="", encoding="utf-8") as out:
                w = csv.writer(out)
                for ob in chords[idx]["data"]:
                    root, triad = reduce(ob["value"])
                    w.writerow([f"{ob['time']:.4f}", f"{ob['time'] + ob['duration']:.4f}", root, triad, ob["value"]])
        beats = [a for a in jam["annotations"] if a["namespace"] == "beat_position"]
        if beats:
            with open(os.path.join(dst, base + "_beats.csv"), "w", newline="", encoding="utf-8") as out:
                for ob in beats[0]["data"]:
                    out.write(f"{ob['time']:.4f}\n")
        km = [a for a in jam["annotations"] if a["namespace"] == "key_mode"]
        if km and km[0]["data"]:
            tonic, _, mode = km[0]["data"][0]["value"].partition(":")
            keys.append([base, parse_root(tonic), 1 if mode.startswith("min") else 0, km[0]["data"][0]["value"]])
        n += 1
    with open(os.path.join(dst, "tonalidades.csv"), "w", newline="", encoding="utf-8") as out:
        csv.writer(out).writerows(keys)
    print(f"{n} piezas de acompañamiento convertidas en {dst}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
