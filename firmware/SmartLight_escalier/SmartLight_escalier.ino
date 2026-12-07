// ============================================================
//  SmartLight - Escalier reel (ESP32)
//  Projet de Fin de Module IoT - Groupe 4 - UCA FSSM 2026/2027
//  ------------------------------------------------------------
//  Materiel :
//    - ESP32 DevKit C v4
//    - PIR HC-SR501  -> GPIO 27
//    - LDR (2 pattes) + resistance 10 kOhm -> GPIO 32
//      Cablage : 3,3 V -> LDR -> GPIO 32 -> 10 kOhm -> GND
//    - 2 LED + resistance 220 Ohm chacune -> GPIO 26 et GPIO 25
//  Regle AUTO : lampe ON si mouvement recent (< 10 s) ET LDR < 2000
//  Publication PIR / LDR toutes les 2 s
//  Topics MQTT : SmartLight/escalier/PIR, LDR, commande, mode, statut
//  ------------------------------------------------------------
//  VALEURS A REMPLACER (fictives dans ce depot) :
//    - WIFI_SSID / WIFI_PASSWORD : le partage de connexion du telephone
//    - MQTT_HOST : l'adresse IPv4 du PC sur ce partage (commande ipconfig)
//    - MQTT_PASS : le mot de passe de l'utilisateur MQTT (voir mosquitto/)
//  Le fichier avec les vraies valeurs reste sur le PC, jamais dans Git.
// ============================================================

#include <WiFi.h>
#include <PubSubClient.h>
#include "driver/gpio.h"
#include "driver/rtc_io.h"

// ================= A MODIFIER =================
const char* WIFI_SSID     = "NOM_DU_PARTAGE";
const char* WIFI_PASSWORD = "MOT_DE_PASSE_WIFI";

const char* MQTT_HOST     = "ADRESSE_IP_DU_PC";  // IPv4 du PC (commande ipconfig)
const int   MQTT_PORT     = 1883;
const char* MQTT_USER     = "esp32user";
const char* MQTT_PASS     = "MOT_DE_PASSE_MQTT";

// true  = LDR seule (resistance interne de l'ESP32)
// false = LDR + resistance externe de 10 kOhm   <-- montage actuel
// Cablage : 3,3 V -> LDR -> GPIO32 -> resistance 10 kOhm -> GND
const bool LDR_SANS_RESISTANCE = false;

// false = LED branchees sans resistance (luminosite bridee, securite)
// true  = chaque LED a une resistance de 220 Ohm ou plus en serie
const bool LED_AVEC_RESISTANCE = true;

const int SEUIL = 2000;                    // seuil de luminosite
const unsigned long DELAI = 10000;         // 10 s sans mouvement => extinction
// ==============================================

const char* TOPIC_PIR      = "SmartLight/escalier/PIR";
const char* TOPIC_LDR      = "SmartLight/escalier/LDR";
const char* TOPIC_COMMANDE = "SmartLight/escalier/commande";
const char* TOPIC_MODE     = "SmartLight/escalier/mode";
const char* TOPIC_STATUT   = "SmartLight/escalier/statut";

const int PIN_PIR  = 27;
const int PIN_LDR  = 32;     // ADC1 : ne pas utiliser la broche 34 (pas de resistance interne)
const int PIN_LED1 = 26;
const int PIN_LED2 = 25;

const int LED_FREQ = 5000;   // frequence PWM
const int LED_BITS = 8;      // resolution : duty de 0 a 255
const int LED_DUTY     = LED_AVEC_RESISTANCE ? 120 : 10;   // luminosite
const int LED_DUTY_MAX = LED_AVEC_RESISTANCE ? 255 : 30;   // limite de securite
static_assert(LED_DUTY <= LED_DUTY_MAX, "LED_DUTY trop grand : risque pour les LED et l'ESP32");

const unsigned long PIR_CHAUFFE = 30000;   // le PIR a besoin de 30 s au demarrage

bool modeAuto = true;
bool lampe = false;
bool ancienneLampe = false;
bool wifiAnnonce = false;
bool pirPretAnnonce = false;
int ancienPir = LOW;
int ldr = 0;
bool sombre = false;                       // decision "il fait sombre"
unsigned long dernierMouvement = 0;
unsigned long dernierEnvoi = 0;
unsigned long dernierLdr = 0;
unsigned long dernierEssaiReseau = 0;

WiFiClient espClient;
PubSubClient client(espClient);

// ---------- LED ----------
void initLeds() {
  ledcAttach(PIN_LED1, LED_FREQ, LED_BITS);
  ledcAttach(PIN_LED2, LED_FREQ, LED_BITS);
  ledcWrite(PIN_LED1, 0);
  ledcWrite(PIN_LED2, 0);
  // courant de sortie le plus faible possible (environ 5 mA)
  gpio_set_drive_capability((gpio_num_t)PIN_LED1, GPIO_DRIVE_CAP_0);
  gpio_set_drive_capability((gpio_num_t)PIN_LED2, GPIO_DRIVE_CAP_0);
}

void appliquerLampe(bool allumee) {
  int duty = allumee ? LED_DUTY : 0;
  ledcWrite(PIN_LED1, duty);
  ledcWrite(PIN_LED2, duty);
}

// ---------- LDR ----------
void initLdr() {
  analogReadResolution(12);                     // valeurs de 0 a 4095
  analogSetPinAttenuation(PIN_LDR, ADC_11db);   // plage 0 - 3,3 V
  analogRead(PIN_LDR);                          // attache l'ADC a la broche
  if (LDR_SANS_RESISTANCE) {
    rtc_gpio_pulldown_en((gpio_num_t)PIN_LDR);  // resistance interne vers GND
  } else {
    rtc_gpio_pulldown_dis((gpio_num_t)PIN_LDR); // on utilise la 10 kOhm externe
  }
}

int lireLDR() {
  long somme = 0;
  for (int i = 0; i < 16; i++) {                // moyenne de 16 mesures (moins de bruit)
    somme += analogRead(PIN_LDR);
    delay(2);
  }
  return somme / 16;
}

// ---------- MQTT ----------
void publierStatut() {
  client.publish(TOPIC_STATUT, lampe ? "ON" : "OFF", true);
}

void recevoirMessage(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  message.trim();
  message.toUpperCase();

  if (String(topic) == TOPIC_MODE) {
    if (message == "AUTO") {
      modeAuto = true;
      Serial.println("[MODE] Automatique");
    }
    if (message == "MANUEL") {
      modeAuto = false;
      Serial.println("[MODE] Manuel");
    }
  }

  if (String(topic) == TOPIC_COMMANDE) {
    if (modeAuto == false) {
      if (message == "ON")  lampe = true;
      if (message == "OFF") lampe = false;
    }
  }
}

// Gere le Wi-Fi puis MQTT sans bloquer le reste du programme
void gererReseau() {
  // --- Wi-Fi : un nouvel essai seulement toutes les 20 secondes ---
  if (WiFi.status() != WL_CONNECTED) {
    wifiAnnonce = false;
    if (millis() - dernierEssaiReseau > 20000) {
      dernierEssaiReseau = millis();
      Serial.print("[WIFI] pas connecte, etat=");
      Serial.print(WiFi.status());
      Serial.println(" -> nouvel essai");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;
  }

  if (!wifiAnnonce) {
    wifiAnnonce = true;
    Serial.print("[WIFI] connecte, IP de l'ESP32 : ");
    Serial.println(WiFi.localIP());
  }

  // --- MQTT : un essai toutes les 5 secondes ---
  if (!client.connected()) {
    if (millis() - dernierEssaiReseau > 5000) {
      dernierEssaiReseau = millis();
      Serial.println("[MQTT] connexion...");
      String id = "esp32_smartlight_" + String(random(0xffff), HEX);
      if (client.connect(id.c_str(), MQTT_USER, MQTT_PASS)) {
        Serial.println("[MQTT] connecte");
        client.subscribe(TOPIC_COMMANDE);
        client.subscribe(TOPIC_MODE);
        publierStatut();
      } else {
        Serial.print("[MQTT] echec, rc=");
        Serial.println(client.state());
      }
    }
    return;
  }

  client.loop();
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());
  pinMode(PIN_PIR, INPUT);
  initLeds();
  initLdr();

  WiFi.mode(WIFI_STA);
  Serial.println("Demarrage... le PIR chauffe pendant 30 s");
  Serial.print("[WIFI] connexion a ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  client.setServer(MQTT_HOST, MQTT_PORT);
  client.setSocketTimeout(3);
  client.setCallback(recevoirMessage);
}

void loop() {
  gererReseau();
  unsigned long maintenant = millis();

  // --- PIR (ignore pendant la chauffe) ---
  if (!pirPretAnnonce && maintenant > PIR_CHAUFFE) {
    pirPretAnnonce = true;
    Serial.println("[PIR] pret");
  }
  int pir = (maintenant > PIR_CHAUFFE) ? digitalRead(PIN_PIR) : LOW;
  if (pir != ancienPir) {
    ancienPir = pir;
    Serial.print("[PIR] ");
    Serial.print(pir);
    Serial.print(" a t=");
    Serial.print(maintenant / 1000.0);
    Serial.println(" s");
  }
  if (pir == HIGH) {
    dernierMouvement = maintenant;
  }

  // --- LDR : une lecture toutes les 200 ms (pour l'affichage du dashboard) ---
  if (maintenant - dernierLdr > 200) {
    dernierLdr = maintenant;
    ldr = lireLDR();
  }

  // --- Decision "sombre" : mise a jour en continu, meme lampe allumee ---
  // (decision du groupe : pas de gel, les capteurs travaillent tout le temps ;
  //  le clignotement eventuel est accepte comme limite connue)
  sombre = (ldr < SEUIL);

  // --- Decision ---
  if (modeAuto) {
    bool mouvementRecent = (dernierMouvement != 0) &&
                           (maintenant - dernierMouvement < DELAI);
    lampe = mouvementRecent && sombre;
  }

  appliquerLampe(lampe);

  if (lampe != ancienneLampe) {
    ancienneLampe = lampe;
    publierStatut();
    Serial.print("[LAMPE] ");
    Serial.print(lampe ? "ON" : "OFF");
    Serial.print(" a t=");
    Serial.print(maintenant / 1000.0);
    Serial.println(" s");
  }

  // --- Publication toutes les 2 secondes ---
  if (maintenant - dernierEnvoi > 2000) {
    dernierEnvoi = maintenant;
    if (client.connected()) {
      client.publish(TOPIC_PIR, String(pir).c_str());
      client.publish(TOPIC_LDR, String(ldr).c_str());
    }
    Serial.print("[CAPTEURS] PIR=");
    Serial.print(pir);
    Serial.print(" | LDR=");
    Serial.print(ldr);
    Serial.print(" | sombre=");
    Serial.println(sombre);
  }

  delay(10);
}
