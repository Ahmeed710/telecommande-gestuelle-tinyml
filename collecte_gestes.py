"""
Collecte de gestes pour le pavé tactile ESP32 -> fichiers CSV pour Edge Impulse.

Usage :
    python collecte_gestes.py COM5

(remplace COM5 par le port de ta carte, visible dans Arduino IDE -> Tools -> Port)
Ferme le Moniteur série / Traceur série de l'Arduino IDE avant de lancer le script.

Chaque enregistrement dure DUREE_S secondes et est sauvegardé dans
donnees/<geste>.<numero>.csv  -> Edge Impulse lit l'étiquette dans le nom du fichier.
"""

import os
import sys
import time

import serial  # pip install pyserial

BAUDRATE = 115200
DUREE_S = 1.5          # durée d'un enregistrement (secondes)
DOSSIER = "donnees"
COLONNES = ["t1", "t2", "t3", "t4"]  # GPIO 4, 13, 14, 27


def lire_ligne(port):
    """Retourne une liste de 4 entiers, ou None si la ligne est invalide."""
    ligne = port.readline().decode(errors="ignore").strip()
    valeurs = ligne.split(",")
    if len(valeurs) != len(COLONNES):
        return None
    try:
        return [int(v) for v in valeurs]
    except ValueError:
        return None


def enregistrer(port, geste, numero):
    port.reset_input_buffer()
    echantillons = []
    debut = time.time()
    while time.time() - debut < DUREE_S:
        valeurs = lire_ligne(port)
        if valeurs is not None:
            t_ms = int((time.time() - debut) * 1000)
            echantillons.append([t_ms] + valeurs)

    chemin = os.path.join(DOSSIER, f"{geste}.{numero:03d}.csv")
    with open(chemin, "w", encoding="utf-8") as f:
        f.write("timestamp," + ",".join(COLONNES) + "\n")
        for e in echantillons:
            f.write(",".join(str(v) for v in e) + "\n")
    print(f"  -> {chemin} ({len(echantillons)} échantillons)")


def main():
    if len(sys.argv) < 2:
        print("Usage : python collecte_gestes.py COM5")
        sys.exit(1)

    os.makedirs(DOSSIER, exist_ok=True)
    port = serial.Serial(sys.argv[1], BAUDRATE, timeout=1)
    time.sleep(2)  # laisse l'ESP32 redémarrer après l'ouverture du port

    while True:
        geste = input("\nNom du geste (ex: droite, gauche, double_tap, appui_long, rien) "
                      "ou 'q' pour quitter : ").strip()
        if geste.lower() == "q":
            break
        if not geste:
            continue

        numero = len([f for f in os.listdir(DOSSIER) if f.startswith(geste + ".")])
        print(f"Geste '{geste}' : appuie sur Entrée puis fais le geste "
              f"({DUREE_S} s). Tape 'fin' pour changer de geste.")
        while True:
            if input(f"[{geste} #{numero + 1}] Entrée pour enregistrer... ").strip().lower() == "fin":
                break
            enregistrer(port, geste, numero)
            numero += 1

    port.close()
    print("Terminé. Importe le dossier 'donnees' dans Edge Impulse (Data acquisition -> Upload data).")


if __name__ == "__main__":
    main()
