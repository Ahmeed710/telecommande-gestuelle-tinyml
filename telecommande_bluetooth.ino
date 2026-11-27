/*
 * Télécommande gestuelle Bluetooth — ESP32 + IA embarquée (Edge Impulse)
 *
 * L'ESP32 se présente comme un clavier Bluetooth ("Pave tactile IA").
 * Chaque geste reconnu par le modèle envoie une touche multimédia au PC :
 *   droite     -> piste suivante
 *   gauche     -> piste précédente
 *   double_tap -> lecture / pause
 *   appui_long -> couper / remettre le son
 */

#include <AhmedBenY-project-1_inferencing.h>
#include <BleKeyboard.h>

// ---------- Bluetooth ----------
BleKeyboard clavier("Pave tactile IA", "Ahmed", 100);

// ---------- Réglages ----------
const int PINS[4] = {4, 13, 14, 27};             // pastilles 1, 2, 3, 4
const unsigned long INFERENCE_TOUTES_LES_MS = 250;
const float SEUIL_CONFIANCE = 0.70;              // confiance minimale
const int CONFIRMATIONS = 2;                     // même geste 2 fois de suite
const unsigned long PAUSE_APRES_GESTE_MS = 1500; // évite les doubles détections

// ---------- Dimensions imposées par le modèle ----------
const int N_AXES = 4;
const int N_FRAMES = EI_CLASSIFIER_RAW_SAMPLE_COUNT;
const unsigned long PERIODE_MS = (unsigned long)EI_CLASSIFIER_INTERVAL_MS;

float buffer[N_FRAMES * N_AXES];
float fenetre[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE];
int tete = 0;
int remplis = 0;

unsigned long dernierEchantillon = 0;
unsigned long derniereInference = 0;
unsigned long dernierGeste = 0;

int dernierCandidat = -1;
int compteurCandidat = 0;
bool etaitConnecte = false;

void setup() {
  Serial.begin(115200);
  delay(1000);

  if (EI_CLASSIFIER_RAW_SAMPLES_PER_FRAME != N_AXES) {
    Serial.println("Erreur : le modele n'attend pas 4 valeurs par instant.");
    while (true) delay(1000);
  }

  clavier.begin();
  Serial.println("Telecommande IA prete !");
  Serial.println("Sur le PC : Parametres > Bluetooth > Ajouter un appareil > \"Pave tactile IA\"");
}

void loop() {
  unsigned long maintenant = millis();

  // Affiche les changements de connexion Bluetooth
  bool connecte = clavier.isConnected();
  if (connecte != etaitConnecte) {
    Serial.println(connecte ? "PC connecte en Bluetooth" : "PC deconnecte");
    etaitConnecte = connecte;
  }

  // 1. Lecture des pastilles toutes les 20 ms
  if (maintenant - dernierEchantillon >= PERIODE_MS) {
    dernierEchantillon = maintenant;
    for (int a = 0; a < N_AXES; a++) {
      buffer[tete * N_AXES + a] = touchRead(PINS[a]);
    }
    tete = (tete + 1) % N_FRAMES;
    if (remplis < N_FRAMES) remplis++;
  }

  // 2. Inférence toutes les 250 ms
  if (remplis == N_FRAMES && maintenant - derniereInference >= INFERENCE_TOUTES_LES_MS) {
    derniereInference = maintenant;
    classer();
  }
}

// Envoie la touche multimédia correspondant au geste
void executerAction(const char *geste) {
  if (!clavier.isConnected()) {
    Serial.println("   (pas de PC connecte : action ignoree)");
    return;
  }
  if (strcmp(geste, "droite") == 0) {
    clavier.write(KEY_MEDIA_NEXT_TRACK);
    Serial.println("   -> Piste suivante");
  } else if (strcmp(geste, "gauche") == 0) {
    clavier.write(KEY_MEDIA_PREVIOUS_TRACK);
    Serial.println("   -> Piste precedente");
  } else if (strcmp(geste, "double_tap") == 0) {
    clavier.write(KEY_MEDIA_PLAY_PAUSE);
    Serial.println("   -> Lecture / pause");
  } else if (strcmp(geste, "appui_long") == 0) {
    clavier.write(KEY_MEDIA_MUTE);
    Serial.println("   -> Son coupe / remis");
  }
}

void classer() {
  // Remet le buffer circulaire dans l'ordre chronologique
  for (int i = 0; i < N_FRAMES; i++) {
    int f = (tete + i) % N_FRAMES;
    for (int a = 0; a < N_AXES; a++) {
      fenetre[i * N_AXES + a] = buffer[f * N_AXES + a];
    }
  }

  signal_t signal;
  if (numpy::signal_from_buffer(fenetre, EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE, &signal) != 0) {
    Serial.println("Erreur : creation du signal");
    return;
  }

  ei_impulse_result_t resultat = { 0 };
  EI_IMPULSE_ERROR err = run_classifier(&signal, &resultat, false);
  if (err != EI_IMPULSE_OK) {
    Serial.printf("Erreur run_classifier (%d)\n", err);
    return;
  }

  int meilleur = 0;
  for (size_t i = 1; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    if (resultat.classification[i].value > resultat.classification[meilleur].value) {
      meilleur = i;
    }
  }
  const char *geste = resultat.classification[meilleur].label;
  float confiance = resultat.classification[meilleur].value;

  bool estUnGeste = strcmp(geste, "rien") != 0 && confiance >= SEUIL_CONFIANCE;
  if (!estUnGeste || millis() - dernierGeste < PAUSE_APRES_GESTE_MS) {
    dernierCandidat = -1;
    compteurCandidat = 0;
    return;
  }

  if (meilleur == dernierCandidat) {
    compteurCandidat++;
  } else {
    dernierCandidat = meilleur;
    compteurCandidat = 1;
  }

  if (compteurCandidat >= CONFIRMATIONS) {
    Serial.printf(">>> Geste reconnu : %s (%.0f %%)\n", geste, confiance * 100);
    executerAction(geste);
    dernierGeste = millis();
    dernierCandidat = -1;
    compteurCandidat = 0;
  }
}
