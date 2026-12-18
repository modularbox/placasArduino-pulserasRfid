"""
Pegatinas numeradas (001, 002, ...) en la rejilla EXACTA de las etiquetas
Herma 8339 (24x24mm, 7 columnas x 10 filas = 70 por hoja A4). Geometria
copiada tal cual de corridaToros/GeneradorQrs/componer-hojas.py (plantilla
oficial de Herma, ya probada imprimiendo estas mismas pegatinas):
  margen izq/der 12mm, sup/inf 15mm, separacion 3mm entre etiquetas.

El numero va subrayado para saber hacia donde se lee: sin la raya, 001/100,
011/110 o 060/090 son la misma pegatina vista del reves.

Uso:
  python3 generar-pegatinas.py --desde 1 --hasta 150 --salida pegatinas.pdf
  --guias  dibuja el contorno de cada etiqueta (solo para una prueba en folio
           normal, para comparar al trasluz contra una hoja Herma real)

Imprimir SIEMPRE a tamano real (sin "ajustar a pagina"):
  lp -d <impresora> -o media=A4 -o print-scaling=none pegatinas.pdf
"""
import argparse
from PIL import Image, ImageDraw, ImageFont

DPI = 300
MM_TO_PX = DPI / 25.4

PAGE_W_MM, PAGE_H_MM = 210, 297
COLS, ROWS = 7, 10
CELL_MM = 24
LEFT_MARGIN_MM, TOP_MARGIN_MM = 12, 15
GUTTER_MM = 3
PITCH_MM = CELL_MM + GUTTER_MM

MARGEN_INTERNO_MM = 2.0  # nada impreso a menos de 2mm del corte
GROSOR_RAYA_MM = 0.8
HUECO_RAYA_MM = 1.2

FUENTE_PATH = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"


def mm(v):
    return round(v * MM_TO_PX)


def fuente_para(texto_ref, ancho_max_px, alto_max_px):
    tam = alto_max_px * 2
    while tam > 4:
        fuente = ImageFont.truetype(FUENTE_PATH, tam)
        l, t, r, b = fuente.getbbox(texto_ref)
        if r - l <= ancho_max_px and b - t <= alto_max_px:
            return fuente
        tam -= 1
    raise SystemExit("El numero no cabe en la etiqueta")


def construir_hoja(numeros, digitos, fuente, ancho_raya, guias):
    # Modo "1" (blanco/negro puro): el PDF sale sin compresion JPEG, bordes nitidos
    hoja = Image.new("1", (mm(PAGE_W_MM), mm(PAGE_H_MM)), 1)
    draw = ImageDraw.Draw(hoja)
    celda = mm(CELL_MM)
    hueco = mm(HUECO_RAYA_MM)
    grosor = mm(GROSOR_RAYA_MM)

    for i in range(COLS * ROWS):
        col, row = i % COLS, i // COLS
        x = mm(LEFT_MARGIN_MM + col * PITCH_MM)
        y = mm(TOP_MARGIN_MM + row * PITCH_MM)
        if guias:
            draw.rectangle([x, y, x + celda, y + celda], outline=0, width=2)
        if i >= len(numeros):
            continue

        texto = str(numeros[i]).zfill(digitos)
        l, t, r, b = fuente.getbbox(texto)
        ancho, alto = r - l, b - t
        alto_bloque = alto + hueco + grosor
        cx = x + celda / 2
        arriba = y + (celda - alto_bloque) / 2
        draw.text((round(cx - ancho / 2 - l), round(arriba - t)), texto, font=fuente, fill=0)
        raya_y = round(arriba + alto + hueco)
        draw.rectangle([round(cx - ancho_raya / 2), raya_y,
                        round(cx + ancho_raya / 2) - 1, raya_y + grosor - 1], fill=0)
    return hoja


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--desde", type=int, default=1)
    p.add_argument("--hasta", type=int, required=True)
    p.add_argument("--salida", default="pegatinas.pdf")
    p.add_argument("--guias", action="store_true")
    a = p.parse_args()

    numeros = list(range(a.desde, a.hasta + 1))
    digitos = max(3, len(str(a.hasta)))
    ancho_max = mm(CELL_MM - 2 * MARGEN_INTERNO_MM)
    alto_max = mm(CELL_MM - 2 * MARGEN_INTERNO_MM - HUECO_RAYA_MM - GROSOR_RAYA_MM)
    fuente = fuente_para("0" * digitos, ancho_max, alto_max)
    l, t, r, b = fuente.getbbox("0" * digitos)

    por_hoja = COLS * ROWS
    hojas = [construir_hoja(numeros[i:i + por_hoja], digitos, fuente, r - l, a.guias)
             for i in range(0, len(numeros), por_hoja)]
    hojas[0].save(a.salida, save_all=True, append_images=hojas[1:], resolution=DPI)

    print(f"OK: {len(hojas)} hoja(s), {len(numeros)} pegatinas "
          f"({numeros[0]:0{digitos}d}-{numeros[-1]:0{digitos}d}) -> {a.salida}")
    print(f"Cifras de {(b - t) / MM_TO_PX:.1f}mm de alto x {(r - l) / MM_TO_PX:.1f}mm de ancho")


if __name__ == "__main__":
    main()
