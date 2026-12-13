"""Analisa o CSV exportado pela ESP32. Requer apenas Python 3.9+."""
from pathlib import Path
import argparse
import csv
import hashlib
from statistics import mean, median

BASE = Path(__file__).resolve().parent
ORIGINAL = BASE / "dados_brutos" / "janela_esp32.csv"
SHA = "41de3e2fcab262340d9ed9a08112dd3f6d0cf416f36de3a3ee1cff46dcd3c3f8"


def ler(arquivo):
    if arquivo.resolve() == ORIGINAL.resolve() and hashlib.sha256(arquivo.read_bytes()).hexdigest() != SHA:
        raise ValueError("O CSV original foi modificado.")
    with arquivo.open(encoding="utf-8-sig", newline="") as entrada:
        linhas = list(csv.DictReader(entrada, delimiter=";"))
    if not linhas or len({r["ensaio"] for r in linhas}) != 1:
        raise ValueError("Forneça um ensaio não vazio por arquivo.")
    for n, r in enumerate(linhas, 2):
        total = int(r["inicio_saida_us"])
        if total != int(r["inicio_decisao_us"]) + int(r["decisao_saida_us"]):
            raise ValueError(f"Parcelas inconsistentes na linha {n}")
        if int(r["violou"]) != int(total > int(r["prazo_us"])):
            raise ValueError(f"Indicador de prazo inconsistente na linha {n}")
    return linhas


def grafico(linhas, tempos, destino):
    t = [int(r["esp_ms"]) for r in linhas]
    duracao = max(1, t[-1] - t[0])
    limite = max(100, (max(tempos) + 99) // 100 * 100)
    x = [144 + 944 * (v - t[0]) / duracao for v in t]
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1140 562" font-family="sans-serif">',
           '<rect width="1140" height="562" fill="#fcfcfa"/>']

    def texto(a, b, valor, tamanho=16, cor="#213d44"):
        svg.append(f'<text x="{a}" y="{b}" fill="{cor}" font-size="{tamanho}">{valor}</text>')

    texto(36, 40, "Tempo de processamento e estados do controlador", 24)
    texto(36, 70, f"{len(linhas)} ciclos   /   Do início da aquisição ADC à tentativa de atuação   /   Tempo desde o primeiro registro preservado (s)", 15)
    for k in range(5):
        y = 288 - k * 45
        texto(40, y + 5, f"{limite*k/4:.0f} µs", 14)
        svg.append(f'<path d="M144 {y}h944" stroke="#d6dfe0"/>')
    pontos = " ".join(f"{xx:.2f},{288-180*v/limite:.2f}" for xx, v in zip(x, tempos))
    svg.append(f'<polyline points="{pontos}" fill="none" stroke="#116d76" stroke-width="1.6"/>')
    prazo = int(linhas[0]["prazo_us"])
    if prazo <= limite and all(int(r["prazo_us"]) == prazo for r in linhas):
        y = 288 - 180 * prazo / limite
        svg.append(f'<path d="M144 {y}h944" stroke="#ac2940" stroke-dasharray="6 4"/>')
        texto(954, y - 6, f"Prazo {prazo / 1000:g} ms", 14, "#ac2940")
    for xx, valor, r in zip(x, tempos, linhas):
        if int(r["violou"]):
            y = 288 - 180 * valor / limite
            svg.append(f'<circle cx="{xx:.2f}" cy="{y:.2f}" r="4" fill="#ac2940"><title>Evento {int(r["evento"])}: {valor} µs</title></circle>')
    for k, (nome, bit, cor) in enumerate([("Obstáculo", 8, "#986021"), ("Chuva", 16, "#1367a4"),
                                         ("Alarme", 4, "#bd3545"), ("Aberta", 1, "#08745d"),
                                         ("Iluminação", 2, "#d89b12")]):
        y = 314 + k * 36
        texto(36, y + 15, nome)
        svg.append(f'<rect x="144" y="{y}" width="944" height="18" fill="#e6ebeb"/>')
        for i, r in enumerate(linhas):
            if int(r["depois"]) & bit:
                w = (x[i+1]-x[i]) if i+1 < len(x) else 0.5
                svg.append(f'<rect x="{x[i]:.2f}" y="{y}" width="{w:.2f}" height="18" fill="{cor}" shape-rendering="crispEdges"/>')
    for k in range(6):
        texto(134 + 944*k/5, 506, f"{duracao*k/5000:.1f} s", 14)
    texto(36, 541, "Barras coloridas indicam estado ativo. Aberta corresponde ao comando do servo. O deslocamento físico não foi medido.", 15)
    destino.mkdir(parents=True, exist_ok=True)
    (destino / "ensaio.svg").write_bytes(("\n".join(svg) + "\n</svg>\n").encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", nargs="?", type=Path, default=ORIGINAL)
    parser.add_argument("--saida", type=Path)
    args = parser.parse_args()
    rows = ler(args.csv)
    valores = [int(r["inicio_saida_us"]) for r in rows]
    print(f"Ciclos {len(rows)} | mínimo {min(valores)} | média {mean(valores):.2f} | mediana {median(valores)} | máximo {max(valores)} µs")
    print("Violações", sum(int(r["violou"]) for r in rows))
    print("Descartados", rows[-1]["descartados"], "| Sobrescritos", rows[-1]["sobrescritos"])
    print("Intervalo preservado (ms)", int(rows[-1]["esp_ms"]) - int(rows[0]["esp_ms"]))
    for resultado in ("autorizado", "bloqueado"):
        print(resultado, sum(r["resultado"] == resultado for r in rows))
    for r in rows:
        if int(r["violou"]):
            print("Prazo excedido", r["evento"], "t (ms)", int(r["esp_ms"]) - int(rows[0]["esp_ms"]),
                  "total (µs)", r["inicio_saida_us"], "decisão até saída (µs)", r["decisao_saida_us"])
        if r["pedido"] != "nenhum" or r["evento_obstaculo"] or r["evento_chuva"]:
            print(r["evento"], r["pedido"], r["resultado"], r["protecao"],
                  r["evento_obstaculo"], r["evento_chuva"], r["posicao_comandada"])
    destino = args.saida or BASE / ("graficos" if args.csv.resolve() == ORIGINAL.resolve() else "graficos_locais")
    grafico(rows, valores, destino)


if __name__ == "__main__":
    main()
