"""Prueba de estabilidad de la GPU (~50 s): repite la misma multiplicación y cuenta resultados distintos. Debe dar 0.

    python tools/ml/check_gpu.py [segundos]
"""
import sys
import time

import torch

torch.manual_seed(0)
m = torch.randn(4096, 4096, device="cuda")
ref = torch.stack([m @ m for _ in range(5)]).median(0).values
end, n, bad, worst = time.time() + float(sys.argv[1] if len(sys.argv) > 1 else 50), 0, 0, 0.0
while time.time() < end:
    n += 1
    d = (m @ m - ref).abs().max().item()
    bad, worst = bad + (d != 0), max(worst, d)
print(f"{n} productos, {bad} con error (diferencia máxima {worst:.3g}). " + ("GPU INESTABLE: no entrenar." if bad else "Sin errores."))
sys.exit(1 if bad else 0)
