# 🖐️ Télécommande gestuelle à IA embarquée (TinyML) — ESP32

Un pavé tactile **fait maison en papier aluminium** + un **réseau de neurones qui tourne directement dans un ESP32** = une télécommande Bluetooth qui reconnaît mes gestes et contrôle la musique / les vidéos sur mon PC.

Aucune connexion internet : toute l'IA (acquisition, traitement, inférence) s'exécute **sur le microcontrôleur, en temps réel**.

## 🎬 Démo




https://github.com/user-attachments/assets/0ccc0b12-8cd0-4761-8fe8-37ed026d4c6e




---

## ✨ Fonctionnalités

| Geste sur le pavé | Action envoyée au PC (Bluetooth) |
|---|---|
| Glisser de la pastille 1 → 4 (`droite`) | ⏭ Piste suivante |
| Glisser de la pastille 4 → 1 (`gauche`) | ⏮ Piste précédente |
| Deux tapes rapides (`double_tap`) | ⏯ Lecture / pause |
| Appui maintenu (`appui_long`) | 🔇 Couper / remettre le son |
| Aucun contact (`rien`) | — (aucune action) |

L'ESP32 est reconnu par Windows comme un **clavier Bluetooth (BLE HID)** nommé *« Pave tactile IA »* : aucun logiciel à installer sur le PC.

---

## 🧩 Fonctionnement

```
 4 pastilles alu  →  touchRead() 50 Hz  →  fenêtre glissante 1,5 s  →  CNN 1D (int8)  →  filtre de décision  →  touche BLE
 (capteur DIY)       (ESP32)               (75 instants × 4 axes)       (Edge Impulse)    (seuil + confirmation)
```

1. **Capteur** — 4 carrés d'aluminium (2 × 2 cm) collés sur un carton et reliés aux broches **tactiles capacitives** de l'ESP32 (GPIO 4, 13, 14, 27). Au repos, `touchRead()` vaut ~1 100 ; un doigt la fait chuter à ~150-250.
2. **Acquisition** — lecture des 4 pastilles toutes les 20 ms (50 Hz) dans un buffer circulaire de 1,5 s.
3. **Inférence** — toutes les 250 ms, la fenêtre est donnée au modèle (CNN 1D quantifié int8, ~2 ms de traitement, ~1 Ko de RAM pour le prétraitement).
4. **Décision** — un geste n'est validé que si sa confiance est ≥ 70 % **deux fois de suite**, puis une pause de 1,5 s évite les doubles détections.
5. **Action** — la touche multimédia correspondante est envoyée en Bluetooth.

La détection (IA) et l'action (code) sont **séparées** : changer l'usage (ex. télécommande de présentation avec les flèches ← →) ne demande aucun réentraînement.

---

## 🛠️ Matériel

| Composant | Rôle |
|---|---|
| ESP32 DevKit V1 (ESP-WROOM-32, CH340, USB-C) + carte d'extension | Microcontrôleur, IA embarquée, Bluetooth |
| Papier aluminium, carton, scotch | Pavé tactile capacitif fait maison |
| 4 fils Dupont mâle-femelle | Liaison pastilles → broches tactiles |

Câblage : pastille 1 → **GPIO 4**, 2 → **GPIO 13**, 3 → **GPIO 14**, 4 → **GPIO 27** (picot S de la carte d'extension).

---

## 🧠 Démarche machine learning

### 1. Collecte des données
- Firmware de collecte (`collecte_tactile.ino`) : envoie les 4 valeurs tactiles en CSV sur le port série.
- Script Python (`collecte_gestes.py`, *pyserial*) : enregistre chaque geste dans une fenêtre de 1,5 s et sauvegarde un fichier `geste.numero.csv` (l'étiquette est lue dans le nom du fichier).
- **190 enregistrements** au total (5 classes, ~30 par geste + 39 double taps ajoutés ensuite), variés en vitesse, doigt et position dans la fenêtre. La classe `rien` inclut des cas « pièges » (main proche du pavé, carton touché à côté des pastilles).

### 2. Entraînement (Edge Impulse)
- Bloc de traitement **Raw Data** (mise à l'échelle × 0,001) — choisi plutôt que *Flatten* / *Spectral* qui résument le signal et perdent **l'ordre temporel** indispensable pour distinguer `droite` de `gauche`.
- Comparaison de deux architectures :

| Modèle | Accuracy (validation) |
|---|---|
| Baseline : Dense 20 → Dense 10 (100 cycles) | 82,6 % |
| CNN 1D (100 cycles) | 78,3 % |
| **CNN 1D (200 cycles)** | **95,7 %** |

Architecture retenue :
```
Input (300) → Reshape (75 × 4) → Conv1D 8 filtres (k=3) + pool → Conv1D 16 filtres (k=3) + pool → Flatten → Dropout 0.25 → Softmax (5 classes)
```

### 3. Évaluation sur données jamais vues (Model testing)
- **~91,7 % d'accuracy**, précision pondérée **0,98**, AUC **1,00**.
- **Aucune confusion entre gestes** : les seules erreurs sont des cas classés « incertains » (confiance trop faible). Pour une télécommande, c'est le comportement souhaité : un geste ignoré est préférable à une mauvaise action.

### 4. Itération sur un point faible
En conditions réelles, le **double tap** était souvent manqué, surtout sur la pastille 3 (confiance ~70-84 %). Diagnostic : geste très court et trop peu d'exemples par pastille.
→ Ajout de **39 enregistrements ciblés** (répartis sur les 4 pastilles, timing varié) et réentraînement.
→ Double tap en test : **71 % → 86 %**, et **10/10 détections** en conditions réelles sur les pastilles centrales (confiance 80-94 %).

### Résultats

<!-- Captures Edge Impulse -->
![Précision et matrice de confusion](<précision et matrice de confusion.png>)
![Test du modèle sur données inédites](<test du modèle.png>)

---

## 📁 Contenu du dépôt

| Fichier | Description |
|---|---|
| `collecte_tactile.ino` | Firmware de collecte : envoie les 4 valeurs tactiles en CSV (50 Hz) |
| `collecte_gestes.py` | Script Python d'enregistrement des gestes en fichiers CSV étiquetés |
| `telecommande_ia.ino` | Reconnaissance des gestes en temps réel (affichage sur le Moniteur série) |
| `telecommande_bluetooth.ino` | Version finale : reconnaissance + envoi des touches multimédia en BLE |
| `donnees_comp.zip` | Jeu de données complet (fichiers CSV) — à décompresser |
| `*.png` | Captures des résultats d'entraînement et de test |

---

## 🚀 Reproduire le projet

1. **Arduino IDE** + paquet de cartes *esp32 by Espressif Systems* (testé en 3.3.x), carte **ESP32 Dev Module**.
2. **Collecte** : téléverser `collecte_tactile.ino`, fermer le Moniteur série, puis :
   ```bash
   pip install pyserial
   python collecte_gestes.py COM5
   ```
3. **Edge Impulse** : importer les CSV (*Upload data*, label déduit du nom de fichier), créer l'impulse (fenêtre 1500 ms, 50 Hz, Raw Data, Classification), entraîner, puis *Deployment → Arduino library* (int8) et ajouter le .zip à l'Arduino IDE.
4. **Bibliothèque Bluetooth** : installer [ESP32-BLE-Keyboard](https://github.com/T-vK/ESP32-BLE-Keyboard). Avec le core ESP32 3.x, corriger deux lignes de `BleKeyboard.cpp` :
   ```cpp
   BLEDevice::init(String(deviceName.c_str()));
   hid->manufacturer()->setValue(String(deviceManufacturer.c_str()));
   ```
5. Dans **Tools → Partition Scheme**, choisir **Huge APP (3MB No OTA)** (IA + Bluetooth dépassent la partition par défaut), puis téléverser `telecommande_bluetooth.ino`.
6. Sur le PC : **Paramètres → Bluetooth → Ajouter un appareil → « Pave tactile IA »**.

---

## 🔭 Pistes d'amélioration

- Plus de données sur les pastilles 1 et 4 pour un double tap fiable partout.
- Nouveaux gestes (glisser partiel → volume +/−).
- Pavé plus robuste (PCB avec pastilles en cuivre) et boîtier.
- Alimentation sur batterie et mode basse consommation.

---

## 👤 Auteur

**Ahmed Ben Youssef** — étudiant ingénieur en électronique et systèmes embarqués, Polytech Nice Sophia.

*Technologies : ESP32 · C++ / Arduino · Python · TinyML · Edge Impulse · CNN 1D · Bluetooth Low Energy (HID)*
