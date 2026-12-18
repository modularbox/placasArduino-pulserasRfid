"""
Lee la lista precinto;rfid guardada en la placa (sketch alta_pulseras_precinto.ino)
directamente por el puerto USB, la valida y genera el SQL del alta.

El Monitor Serie del IDE tiene que estar CERRADO (si no, los dos leen a la vez
y la lista llega a trozos). Solo manda el comando "lista": no cambia nada en la
placa. Abrir el puerto puede reiniciarla, pero la lista esta guardada en flash.

Uso:
  python3 leer_lista_placa.py [--puerto /dev/ttyUSB0] [--esperados 150]
Genera, junto a este script:
  lista_precintos.csv   (copia de seguridad precinto;rfid)
  alta_precintos.sql    (INSERT para rfid_pulseras_precintos)
"""
import argparse
import os
import re
import sys
import termios
import time

AQUI = os.path.dirname(os.path.abspath(__file__))
PREFIJO = "a6000c01400104"  # cabecera fija de la trama reconstruida del R35
LINEA = re.compile(r"^(\d{3,});([0-9a-f]{28})$")


def abrir_puerto(ruta):
    fd = os.open(ruta, os.O_RDWR | os.O_NOCTTY)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0                                          # iflag: crudo
    attrs[1] = 0                                          # oflag
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL  # 8N1, sin control de flujo
    attrs[3] = 0                                          # lflag: sin eco ni modo linea
    attrs[4] = attrs[5] = termios.B115200
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 1                           # read() vuelve cada 0.1s
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    return fd


def leer_durante(fd, segundos, hasta=None):
    datos = b""
    fin = time.time() + segundos
    while time.time() < fin:
        trozo = os.read(fd, 4096)
        if trozo:
            datos += trozo
            if hasta and hasta in datos:
                time.sleep(0.3)
                datos += os.read(fd, 4096)
                break
    return datos.decode("utf-8", errors="replace")


def validar(filas, esperados):
    errores = []
    if esperados and len(filas) != esperados:
        errores.append(f"hay {len(filas)} pulseras y se esperaban {esperados}")
    for i, (num, rfid) in enumerate(filas, start=1):
        if num != i:
            errores.append(f"numeracion rota: en la posicion {i} viene el {num:03d}")
        if not rfid.startswith(PREFIJO) or rfid[22:26] != "0000":
            errores.append(f"{num:03d}: formato de trama inesperado ({rfid})")
        b = bytes.fromhex(rfid)
        xor = 0
        for x in b[:-1]:
            xor ^= x
        if xor != b[-1]:
            errores.append(f"{num:03d}: checksum incorrecto ({rfid})")
    vistos = {}
    for num, rfid in filas:
        if rfid in vistos:
            errores.append(f"rfid repetido en {vistos[rfid]:03d} y {num:03d} ({rfid})")
        vistos[rfid] = num
    return errores


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--puerto", default="/dev/ttyUSB0")
    p.add_argument("--esperados", type=int, default=150)
    p.add_argument("--hasta", type=int, help="quedarse solo con los precintos 1..N (los demas no tienen pegatina)")
    a = p.parse_args()

    fd = abrir_puerto(a.puerto)
    try:
        leer_durante(fd, 4)  # por si abrir el puerto la ha reiniciado: dejarla arrancar
        termios.tcflush(fd, termios.TCIFLUSH)
        os.write(fd, b"lista\n")
        salida = leer_durante(fd, 15, hasta=b"Total:")
    finally:
        os.close(fd)

    filas = []
    for linea in salida.splitlines():
        m = LINEA.match(linea.strip())
        if m:
            filas.append((int(m.group(1)), m.group(2)))

    if "FIN DE LA LISTA" not in salida:
        print("ERROR: la lista no llego completa. Salida recibida:\n" + salida)
        sys.exit(1)

    if a.hasta:
        fuera = [f for f in filas if f[0] > a.hasta]
        filas = [f for f in filas if f[0] <= a.hasta]
        for num, rfid in fuera:
            print(f"AVISO: se deja fuera la {num:03d} ({rfid}), no entra en --hasta {a.hasta}")

    errores = validar(filas, a.esperados)
    if errores:
        print("ERRORES - no se genera el SQL:")
        for e in errores:
            print("  - " + e)
        sys.exit(1)

    with open(os.path.join(AQUI, "lista_precintos.csv"), "w") as f:
        f.write("precinto;rfid\n")
        for num, rfid in filas:
            f.write(f"{num:03d};{rfid}\n")

    valores = ",\n".join(f"({num}, '{rfid}')" for num, rfid in filas)
    with open(os.path.join(AQUI, "alta_precintos.sql"), "w") as f:
        f.write(f"-- Alta de {len(filas)} pulseras con su numero de precinto (pegatina)\n")
        f.write("-- Generado leyendo la lista directamente de la placa de alta.\n")
        f.write("INSERT INTO rfid_pulseras_precintos (numero_precinto, rfid) VALUES\n")
        f.write(valores + ";\n\n")
        f.write(f"-- Comprobacion: tiene que salir {len(filas)}\n")
        f.write("SELECT COUNT(*) FROM rfid_pulseras_precintos;\n")

    print(f"OK: {len(filas)} pulseras ({filas[0][0]:03d}-{filas[-1][0]:03d}), numeracion seguida, "
          f"sin repetidas, todas con checksum correcto.")
    print("Generados lista_precintos.csv y alta_precintos.sql")


if __name__ == "__main__":
    main()
