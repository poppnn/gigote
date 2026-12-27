"""Récupère les mesures enregistrées dans la carte et les écrit dans releves/<date>.csv.

--effacer : vide ensuite la mémoire de la carte (sans rien effacer si la récupération échoue).
"""
import csv, struct, subprocess, sys, tempfile
from datetime import datetime
from pathlib import Path

ESPTOOL = Path.home() / ".platformio/packages/tool-esptoolpy/esptool.py"
ZONE = ["0x290000", "0x160000"]  # partition « spiffs » de la table par défaut
REC = struct.Struct("<I8h")      # struct Rec de src/releve.h


def decode(data):
    rows, session, last = [], 0, None
    for ms, ax, ay, az, gx, gy, gz, right, front in REC.iter_unpack(data[: len(data) // REC.size * REC.size]):
        if ms == 0xFFFFFFFF:
            break
        if last is None or not 0 <= ms - last < 1000:  # redémarrage ou pause : nouveau trajet
            session += 1
        last = ms
        rows.append([session, ms / 1000, *(round(v / 8192, 4) for v in (ax, ay, az)),
                     *(round(v / 64, 2) for v in (gx, gy, gz)), right / 1000, front / 1000])
    return rows


def esptool(*args):
    subprocess.run([sys.executable, ESPTOOL, "--chip", "esp32s3", *args], check=True)


def main():
    with tempfile.TemporaryDirectory() as d:
        dump = Path(d) / "releve.bin"
        esptool("read_flash", *ZONE, str(dump))
        rows = decode(dump.read_bytes())
    if rows:
        out = Path(__file__).parent / "releves" / f"{datetime.now():%Y-%m-%d_%Hh%M%S}.csv"
        out.parent.mkdir(exist_ok=True)
        with out.open("w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow("trajet t_s ax_g ay_g az_g gx_dps gy_dps gz_dps affiche_droite_g affiche_avant_g".split())
            w.writerows(rows)
        print(f"{len(rows)} mesures, {rows[-1][0]} trajet(s) : {out}")
    else:
        print("Aucune mesure enregistrée.")
    if "--effacer" in sys.argv:
        esptool("erase_region", *ZONE)


if __name__ == "__main__":
    main()
