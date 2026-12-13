# Artigo do Grupo 3

[PDF compilado](relatorio/relatorio.pdf) · [Fonte LaTeX](relatorio/relatorio.tex) · [CSV](../experimentos/dados_brutos/janela_esp32.csv) · [Vídeo demonstrativo](https://youtu.be/yvxZmXqsNgU)

A pasta `relatorio/` reúne o modelo SBC, os autores, a bibliografia, as fotos e os diagramas. A Figura 1 identifica o sinal do servo no GPIO25. As fotos ilustram a montagem anterior. A identificação contém o endereço público do repositório.

## Compilar

No Overleaf, importe o conteúdo de `relatorio/`, escolha `relatorio.tex` como documento principal e use pdfLaTeX. Para compilar localmente com TeX Live e BibTeX, execute em `artigo/relatorio/`:

```sh
pdflatex relatorio.tex
bibtex relatorio
pdflatex relatorio.tex
pdflatex relatorio.tex
```

Repita a última etapa se o LaTeX pedir atualização das referências.

## Recriar gráficos

Os PDFs de ADC, estados e latência são os fornecidos pelo grupo. O script original não acompanhou os gráficos. O [script de reprodução](relatorio/gerar_figuras.py) recria as curvas e os marcadores com o mesmo CSV. A diagramação pode variar. Use Python 3.10 ou superior com Matplotlib 3.8 ou superior em `artigo/relatorio/`.

```sh
python -m pip install "matplotlib>=3.8"
python gerar_figuras.py ../../experimentos/dados_brutos/janela_esp32.csv figuras
```

O comando substitui apenas os três gráficos experimentais. Para comparar com os originais, use outra pasta de saída. O eixo temporal começa no primeiro registro preservado. A curva de latência mostra processamento até a atuação lógica. Os círculos marcam os ciclos acima do prazo.
