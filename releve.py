"""Récupère les mesures enregistrées dans la carte et les écrit dans releves/<date>.csv.

--effacer : vide ensuite la mémoire de la carte (sans rien effacer si la récupération échoue).
"""
import csv, struct, subprocess, sys, tempfile
from datetime import datetime
from pathlib import Path

ESPTOOL = Path.home() / ".platformio/packages/tool-esptoolpy/esptool.py"
ZONE = ["0x290000", "0x160000"]  # partition « spiffs » de la table par défaut
PART = struct.pack("<HBBII", 0x50AA, 1, 0x82, 0x290000, 0x160000)  # sa ligne dans la table de partitions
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
    for n in range(1, session + 1):  # carte montée prise USB en haut : l'image est à l'envers, on revient à la voiture
        trip = [r for r in rows if r[0] == n]
        if sum(r[2] for r in trip) / len(trip) < -0.5:
            for r in trip:
                r[8:] = [-r[8] or 0.0, -r[9] or 0.0]
    return rows


def find_port(ports):
    found = [p.device for p in ports if p.vid == 0x303A]  # USB intégré des puces Espressif
    if len(found) != 1:  # jamais au hasard : --effacer viderait une autre carte
        sys.exit(f"Il faut une seule carte ESP32 branchée, trouvé : {', '.join(found) or 'aucune'}.")
    return found[0]


def check_board(table):  # le M5Dial a la même puce : --effacer lui enlèverait la fin de son firmware
    if PART not in table:
        sys.exit("Cette carte n'est pas Gigote : rien n'a été lu ni effacé.")


def esptool(port, *args):
    subprocess.run([sys.executable, ESPTOOL, "--chip", "esp32s3", "--port", port, *args], check=True)


def main():
    from serial.tools.list_ports import comports  # fourni avec PlatformIO

    port = find_port(comports())
    with tempfile.TemporaryDirectory() as d:
        table = Path(d) / "table.bin"
        esptool(port, "read_flash", "0x8000", "0xc00", str(table))
        check_board(table.read_bytes())
        dump = Path(d) / "releve.bin"
        esptool(port, "read_flash", *ZONE, str(dump))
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
        esptool(port, "erase_region", *ZONE)


if __name__ == "__main__":
    main()
