#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Kaskade-Rettung für einen FM-1, der nach einem abgebrochenen Update immer wieder in den
# Update-Lader startet. Löscht GENAU den Sektor mit dem Update-Vermerk (0xE7000), wie es ein
# erfolgreicher Lader selbst tut; danach startet der FM-1 wieder die Firmware im App-Bereich.
#
# Braucht den angepassten FM-1 Transporter (fm1_transporter_xiao_kaskade_rettung.uf2).
# Serielle Befehle und Ablauf aus tools/fm1t.py des FM-1 Transporter (kurogedelic, MIT).
#
#   python clear_record.py --loader wl82loader.bin --ref backup.bin
import argparse, glob, struct, sys, time, zlib
import serial

FLASH = 0x100000
SECTOR = 0x1000
REC = 0xE7000

def crc16(b, c=0):
    for x in b:
        c ^= x << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c

def find_port():
    for path in sorted(glob.glob("/dev/cu.usbmodem*")):
        try:
            s = serial.Serial(path, 115200, timeout=0.3)
        except serial.SerialException:
            continue
        s.reset_input_buffer(); s.write(b"ping\n")
        t, buf = time.time() + 1.0, b""
        while time.time() < t:
            buf += s.read(64)
            if b"PONG" in buf:
                s.timeout = 5
                return s
        s.close()
    sys.exit("Kein Transporter gefunden: XIAO per USB am Mac?")

def request(s, line, timeout=30):
    s.reset_input_buffer(); s.write(line.encode() + b"\n"); s.timeout = timeout
    r = s.readline().decode(errors="replace").strip()
    if not r:
        sys.exit(f"Keine Antwort auf '{line}'")
    return r

def status(s):
    r = request(s, "status")
    if not r.startswith("OK"):
        sys.exit(r)
    return dict(kv.split("=") for kv in r.split()[1:])

def upload_loader(s, path):
    data = open(path, "rb").read()
    if len(data) != 24064:
        sys.exit(f"{path}: {len(data)} Bytes, erwartet 24064")
    for off in range(0, len(data), 4096):
        ch = data[off:off + 4096]
        s.reset_input_buffer()
        s.write(f"ldr {off} {len(ch)} {zlib.crc32(ch) & 0xFFFFFFFF:08X}\n".encode() + ch)
        s.timeout = 5
        if s.readline().decode(errors="replace").strip() != "OK":
            sys.exit("Lader-Upload zum Transporter fehlgeschlagen")

def read_flash(s, addr, n):
    r = request(s, f"read {addr:#x} {n}", timeout=30)
    if not r.startswith("DATA "):
        sys.exit(r)
    n = int(r.split()[1]); data = bytearray(); s.timeout = 10
    while len(data) < n:
        ch = s.read(min(65536, n - len(data)))
        if not ch:
            sys.exit("Lesen abgebrochen")
        data += ch
    end = s.readline().decode(errors="replace").strip()
    if end != f"END {zlib.crc32(data) & 0xFFFFFFFF:08X}":
        sys.exit("Prüfsumme beim Lesen falsch")
    return bytes(data)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--loader", required=True)
    ap.add_argument("--ref", required=True, help="die vorher gelesene Sicherung (backup.bin)")
    a = ap.parse_args()
    ref = open(a.ref, "rb").read()
    if len(ref) != FLASH:
        sys.exit("backup.bin muss 1 MB groß sein")
    r = ref[REC + SECTOR - 0x100:REC + SECTOR - 0x100 + 80]
    if struct.unpack_from("<H", r, 6)[0] != 0x5441 or struct.unpack_from("<H", r, 0)[0] != crc16(r[2:80]):
        sys.exit("In backup.bin steht bei 0xE7000 kein Update-Vermerk: nichts zu tun")
    s = find_port()
    if status(s).get("loader") != "1":
        upload_loader(s, a.loader)
    st = status(s)
    if st.get("uboot") != "1":
        sys.exit("FM-1 ist nicht im Rettungsmodus: FM-1 aus, 'fm1t.py rekey', FM-1 ein, dann noch einmal")
    info = request(s, "info")
    print(info)
    if "key=980F" not in info:
        sys.exit("Unerwarteter Chip-Schlüssel: Abbruch")
    print("lese den ganzen Flash zum Vergleich ...")
    now = read_flash(s, 0, FLASH)
    if now != ref:
        bad = [hex(x) for x in range(0, FLASH, SECTOR) if now[x:x + SECTOR] != ref[x:x + SECTOR]]
        sys.exit("Der Flash weicht von backup.bin ab (" + " ".join(bad[:12]) + "): Abbruch, nichts geschrieben")
    print("Flash = backup.bin. Update-Vermerk gefunden bei 0xE7000.")
    if input("Den Sektor 0xE7000 jetzt löschen? Tippe JA: ").strip() != "JA":
        sys.exit("Abgebrochen, nichts geschrieben")
    ff = b"\xff" * SECTOR
    s.reset_input_buffer()
    s.write(f"wsec {REC:#x} {zlib.crc32(ff) & 0xFFFFFFFF:08X}\n".encode() + ff)
    s.timeout = 20
    reply = s.readline().decode(errors="replace").strip()
    print("Antwort:", reply)
    if reply != "OK":
        sys.exit("Löschen fehlgeschlagen. Nichts weiter tun, mir die Ausgabe schicken.")
    after = read_flash(s, 0, FLASH)
    expect = ref[:REC] + ff + ref[REC + SECTOR:]
    if after != expect:
        bad = [hex(x) for x in range(0, FLASH, SECTOR) if after[x:x + SECTOR] != expect[x:x + SECTOR]]
        sys.exit("Kontrolle: abweichende Sektoren " + " ".join(bad) + ". Mir die Ausgabe schicken.")
    open("after.bin", "wb").write(after)
    print("FERTIG: nur der Update-Vermerk ist gelöscht, alles andere unverändert (after.bin gespeichert).")
    print("Jetzt: FM-1 ausschalten, Drähte bzw. XIAO abziehen, FM-1 einschalten. Er sollte mit V15 starten.")

if __name__ == "__main__":
    main()
