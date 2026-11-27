/*
 * Pavé tactile intelligent — reconnaissance de gestes sur ESP32 (TinyML)
 * Modèle entraîné avec Edge Impulse : appui_long, double_tap, droite, gauche, rien
 *
 * Fonctionnement :
 *  1. Toutes les 20 ms, on lit les 4 pastilles (touchRead) et on garde
 *     les 1,5 dernières secondes dans un buffer circulaire.
 *  2. Toutes les 250 ms, on donne cette fenêtre au modèle d'IA.
 *  3. Si un geste est reconnu avec assez de confiance (2 fois de suite),
 *     on l'affiche dans le Moniteur série.
 */

#include <AhmedBenY-project-1_inferencing.h>

// ---------- Réglages ----------
const int PINS[4] = {4, 13, 14, 27};            // pastilles 1, 2, 3, 4
const unsigned long INFERENCE_TOUTES_LES_MS = 250;
const float SEUIL_CONFIANCE = 0.70;             // 80 % minimum pour accepter un geste
const int CONFIRMATIONS = 2;                    // même geste 2 fois de suite
const unsigned long PAUSE_APRES_GESTE_MS = 1500; // évite de détecter 2 fois le même geste
#define AFFICHER_SCORES 0                       // mettre 1 pour voir tous les scores

// ---------- Dimensions imposées par le modèle ----------
const int N_AXES = 4;
const int N_FRAMES = EI_CLASSIFIER_RAW_SAMPLE_COUNT;                     // 75 instants
const unsigned long PERIODE_MS = (unsigned long)EI_CLASSIFIER_INTERVAL_MS; // 20 ms (50 Hz)

float buffer[N_FRAMES * N_AXES];                       // buffer circulaire
float fenetre[EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE];     // fenêtre remise dans l'ordre
int tete = 0;        // prochain emplacement à écrire
int remplis = 0;     // nombre d'instants déjà enregistrés

unsigned long dernierEchantillon = 0;
unsigned long derniereInference = 0;
unsigned long dernierGeste = 0;

int dernierCandidat = -1;
int compteurCandidat = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);

  if (EI_CLASSIFIER_RAW_SAMPLES_PER_FRAME != N_AXES) {
    Serial.println("Erreur : le modele n'attend pas 4 valeurs par instant.");
    while (true) delay(1000);
  }

  Serial.println("Pave tactile IA pret !");
  Serial.print("Gestes connus : ");
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    Serial.print(ei_classifier_inferencing_categories[i]);
    Serial.print(i < EI_CLASSIFIER_LABEL_COUNT - 1 ? ", " : "\n");
  }
}

void loop() {
  unsigned long maintenant = millis();

  // 1. Lecture des pastilles toutes les 20 ms
  if (maintenant - dernierEchantillon >= PERIODE_MS) {
    dernierEchantillon = maintenant;
    for (int a = 0; a < N_AXES; a++) {
      buffer[tete * N_AXES + a] = touchRead(PINS[a]);
    }
    tete = (tete + 1) % N_FRAMES;
    if (remplis < N_FRAMES) remplis++;
  }

  // 2. Inférence toutes les 250 ms, une fois le buffer plein
  if (remplis == N_FRAMES && maintenant - derniereInference >= INFERENCE_TOUTES_LES_MS) {
    derniereInference = maintenant;
    classer();
  }
}

void classer() {
  // Remet le buffer circulaire dans l'ordre chronologique (plus ancien d'abord)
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

  // Geste le plus probable
  int meilleur = 0;
  for (size_t i = 1; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    if (resultat.classification[i].value > resultat.classification[meilleur].value) {
      meilleur = i;
    }
  }
  const char *geste = resultat.classification[meilleur].label;
  float confiance = resultat.classification[meilleur].value;

#if AFFICHER_SCORES
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
    Serial.printf("%s:%.2f ", resultat.classification[i].label, resultat.classification[i].value);
  }
  Serial.println();
#endif

  // Filtre : on ignore "rien", les gestes peu sûrs, et pendant la pause
  bool estUnGeste = strcmp(geste, "rien") != 0 && confiance >= SEUIL_CONFIANCE;
  if (!estUnGeste || millis() - dernierGeste < PAUSE_APRES_GESTE_MS) {
    dernierCandidat = -1;
    compteurCandidat = 0;
    return;
  }

  // Confirmation : le même geste doit sortir plusieurs fois de suite
  if (meilleur == dernierCandidat) {
    compteurCandidat++;
  } else {
    dernierCandidat = meilleur;
    compteurCandidat = 1;
  }

  if (compteurCandidat >= CONFIRMATIONS) {
    Serial.printf(">>> Geste reconnu : %s (%.0f %%)\n", geste, confiance * 100);
    dernierGeste = millis();
    dernierCandidat = -1;
    compteurCandidat = 0;
  }
}