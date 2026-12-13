"""Recria os três gráficos experimentais a partir do CSV exportado pela IHM."""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import ScalarFormatter


def gerar(arquivo, destino):
    with arquivo.open(encoding="utf-8-sig", newline="") as entrada:
        dados = list(csv.DictReader(entrada, delimiter=";"))
    if not dados or len({r["ensaio"] for r in dados}) != 1:
        raise ValueError("Escolha um único ensaio não vazio.")
    destino.mkdir(parents=True, exist_ok=True)
    t = [(int(r["esp_ms"]) - int(dados[0]["esp_ms"])) / 1000 for r in dados]
    if t != sorted(t):
        raise ValueError("Registros fora de ordem.")

    def exportar(fig, eixo, nome):
        eixo.set_xlabel("Tempo desde o primeiro registro preservado (s)")
        eixo.set_xlim(0, max(t) or 1)
        for ax in fig.axes:
            ax.grid(axis="x", alpha=.22)
            ax.spines[["top", "right"]].set_visible(False)
        fig.savefig(destino / (nome + ".pdf"), bbox_inches="tight",
                    metadata={"CreationDate": None})
        plt.close(fig)

    fig, axes = plt.subplots(2, 1, figsize=(9, 4), sharex=True, layout="constrained")
    for ax, chave, nome, limite, cor in [
        (axes[0], "ldr_adc", "LDR", 1800, "#096667"),
        (axes[1], "gas_adc", "Gás", 2048, "#99451b"),
    ]:
        ax.plot(t, [float(r[chave] or "nan") for r in dados], color=cor, lw=1.4)
        ax.axhline(limite, color="#434751", ls="--", lw=1, label=f"Limiar {limite}")
        ax.set(ylabel=nome + " (ADC)", ylim=(-80, 4200))
        ax.legend(loc="upper right", fontsize=8)
    exportar(fig, axes[-1], "adc")

    fig, ax = plt.subplots(figsize=(10, 4), layout="constrained")
    estados = [("Iluminação", 2), ("Janela aberta", 1), ("Alarme", 4),
               ("Obstáculo", 8), ("Chuva", 16)]
    for i, (nome, bit) in enumerate(estados):
        ativo = [i + .62 * bool(int(r["depois"]) & bit) for r in dados]
        ax.fill_between(t, i, ativo, step="post", alpha=.65, color=f"C{i}")
        ax.step(t, ativo, where="post", lw=1.1, color=f"C{i}")
    for resultado, simbolo, cor in [("autorizado", "o", "#096667"), ("bloqueado", "X", "#ac1939")]:
        pontos = [(x, 6 if r["pedido"] == "abrir" else 5)
                  for x, r in zip(t, dados) if r["resultado"] == resultado]
        ax.scatter([p[0] for p in pontos], [p[1] for p in pontos],
                   marker=simbolo, color=cor, label=resultado)
    ax.set_yticks([i + .31 for i in range(5)] + [5, 6],
                  [e[0] for e in estados] + ["Pedir fechamento", "Pedir abertura"])
    ax.legend(loc="lower center", bbox_to_anchor=(.5, 1), ncol=2)
    exportar(fig, ax, "estados")

    fig, ax = plt.subplots(figsize=(10, 4), layout="constrained")
    duracao = [int(r["inicio_saida_us"]) / 1000 for r in dados]
    prazo = [int(r["prazo_us"]) / 1000 for r in dados]
    ax.plot(t, duracao, color="#165983", lw=1)
    ax.step(t, prazo, where="post", color="#9c5420", ls="--", label="Prazo")
    acima = [(x, y) for x, y, p in zip(t, duracao, prazo) if y > p]
    for i, (x, y) in enumerate(acima):
        ax.scatter(x, y, facecolors="white", edgecolors="#ae1232", zorder=3)
        ax.annotate(f"{y:.3f} ms".replace(".", ","), (x, y),
                    xytext=(-6 if i % 2 == 0 else 6, 6), textcoords="offset points",
                    ha="right" if i % 2 == 0 else "left", color="#891832")
    ax.set(yscale="log", ylabel="Processamento (ms, escala log)")
    ax.set_yticks([1, 2, 5, 10, 20, 30])
    ax.yaxis.set_major_formatter(ScalarFormatter())
    ax.set_ylim(top=max(duracao + prazo) * 1.55)
    ax.legend(loc="upper left")
    exportar(fig, ax, "latencia")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("destino", type=Path)
    args = parser.parse_args()
    gerar(args.csv, args.destino)
