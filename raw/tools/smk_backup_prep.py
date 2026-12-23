#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""SMK-37: vor der ersten Installation eine vollständige Flash-Sicherung ermöglichen (fm1-to-smk37, docs/02, Methode A).

Führt NUR den Prüfschritt eines Updates aus (die laufende M-VAVE-Firmware liest Teile des Pakets und startet den
Kaskade-Update-Lader; der App-Bereich wird dabei NICHT neu geschrieben) und schickt dem Lader danach den
UBOOT-Softkey F0 22 24 35 7D F7. Das Keyboard meldet sich dann als USB-Massenspeicher „WL82 UBOOT1.00“, den
jl-uboot-tool vollständig auslesen kann (das braucht Linux mit root oder Windows als Administrator).

  smk_backup_prep.py Kaskade-SMK37-Elite-S1.fwsc

Danach bleibt das Keyboard bis zum Ende eines Updates im Update-Modus (der Update-Eintrag bleibt stehen):
entweder mit smk_install.py fertig installieren oder das M-VAVE-Originalpaket mit M-UPGRADE einspielen.
Nutzt smk_install.py (SLOOPs Installer für FM-1 und SMK-37) für Paket, Gerätesuche und Prüfschritt."""
import sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import smk_install as inst

UBOOT = bytes([0xF0, 0x22, 0x24, 0x35, 0x7D, 0xF7])


def main(argv):
    if len(argv) != 1:
        print(__doc__); return 2
    product, image = inst.load_package(argv[0], False)
    if not inst.SMK_MODEL_RE.fullmatch(inst.model_of(product)):
        print(f"Das Paket ist für {product}, nicht für ein SMK-37."); return 6
    up = inst.Updater(inst.MidoBackend(), None)
    dev = up.find(want=lambda i: inst.same_keyboard(i.text, product))   # nur ein SMK-37, kein angestecktes FM-1
    if not dev:
        raise inst.not_found(up)
    print(f"Gerät: {dev.id.text}  ({dev.name})")
    if not inst.same_keyboard(dev.id.text, product):
        dev.link.close(); print(f"Das Gerät ist {dev.id.text}, das Paket für {product}: Abbruch."); return 6
    if not dev.id.loader:
        if not inst.ask_tty("Nur den Prüfschritt ausführen und danach in den Masken-ROM-Bootloader wechseln? [y/N] "):
            dev.link.close(); print("abgebrochen"); return 1
        prog = inst.Progress(sys.stdout)
        try:
            ota = up.check(dev, image, prog)
        finally:
            prog.end()
    else:
        ota = dev
    if not inst.OWN_LOADER_RE.fullmatch(ota.id.text):
        ota.link.close(); print(f"Unerwarteter Lader: {ota.id.text}. Kein UBOOT-Befehl gesendet."); return 5
    print(f"Lader: {ota.id.text}. Sende UBOOT …")
    ota.link.send(UBOOT)
    time.sleep(0.5)
    ota.link.close()
    print("Jetzt sollte ein Laufwerk „WL82 UBOOT1.00“ erscheinen. Flash zweimal lesen (jl-uboot-tool, root/Admin):\n"
          '  python3 jluboottool.py --device <gerät> --chip wl82 "read 0 0x100000 smk37-dump-1.bin"\n'
          '  python3 jluboottool.py --device <gerät> --chip wl82 "read 0 0x100000 smk37-dump-2.bin"\n'
          "Prüfen: beide 1048576 Bytes, gleiche SHA-256, an 0xC1224 steht „trimdat“.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except inst.InstallError as e:
        print(f"Fehler: {e}", file=sys.stderr); sys.exit(1)
