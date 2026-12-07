// ============================================================
//  SmartLight - Couloir simule (Wokwi)
//  Projet de Fin de Module IoT - Groupe 4 - UCA FSSM 2026/2027
//  ------------------------------------------------------------
//  Simulation Wokwi : https://wokwi.com/projects/481421242825358337
//  Materiel simule :
//    - ESP32 DevKit C v4, reseau Wokwi-GUEST
//    - PIR HC-SR501  -> GPIO 27
//    - Module photoresistance (AO) -> GPIO 34
//    - 1 LED + resistance 220 Ohm -> GPIO 26
//  Regle AUTO : lampe ON si mouvement recent (< 10 s) ET LDR < 2000
//  Publication PIR / LDR toutes les 2 s
//  Topics MQTT : SmartLight/couloir/PIR, LDR, commande, mode, statut
//  ------------------------------------------------------------
//  VALEURS A REMPLACER (fictives dans ce depot) :
//    - MQTT_HOST / MQTT_PORT : adresse et port donnes par ngrok
//      (lancer `ngrok tcp 1883`, l'adresse change a chaque redemarrage)
//    - MQTT_PASS : le mot de passe de l'utilisateur MQTT (voir mosquitto/)
//  Le fichier avec les vraies valeurs reste sur le PC, jamais dans Git.
// ============================================================

#include <WiFi.h>
#include <PubSubClient.h>

const char* ssid = "Wokwi-GUEST";
const char* password = "";

// A modifier avec les valeurs donnees par ngrok
const char* MQTT_HOST = "ADRESSE_NGROK";   // exemple : 0.tcp.eu.ngrok.io
const int   MQTT_PORT = 0;                 // a remplacer par le port ngrok
const char* MQTT_USER = "esp32user";
const char* MQTT_PASS = "MOT_DE_PASSE_MQTT";

const char* TOPIC_PIR      = "SmartLight/couloir/PIR";
const char* TOPIC_LDR      = "SmartLight/couloir/LDR";
const char* TOPIC_COMMANDE = "SmartLight/couloir/commande";
const char* TOPIC_MODE     = "SmartLight/couloir/mode";
const char* TOPIC_STATUT   = "SmartLight/couloir/statut";

const int PIN_PIR = 27;
const int PIN_LDR = 34;
const int PIN_LED = 26;

const int SEUIL = 2000;                    // seuil de luminosite
const unsigned long DELAI = 10000;         // 10 s sans mouvement => extinction

bool modeAuto = true;
bool lampe = false;
bool ancienneLampe = false;
unsigned long dernierMouvement = 0;
unsigned long dernierEnvoi = 0;
int ancienPir = LOW;

WiFiClient espClient;
PubSubClient client(espClient);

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

void connecterWifi() {
  WiFi.begin("Wokwi-GUEST", "", 6);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(" WiFi connecte");
}

void connecterMQTT() {
  while (!client.connected()) {
    Serial.println("Connexion MQTT...");
    String id = "esp32_smartlight_" + String(random(0xffff), HEX);
    if (client.connect(id.c_str(), MQTT_USER, MQTT_PASS)) {
      Serial.println("MQTT connecte");
      client.subscribe(TOPIC_COMMANDE);
      client.subscribe(TOPIC_MODE);
      publierStatut();
    } else {
      Serial.print("Echec, rc=");
      Serial.println(client.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_LED, OUTPUT);
  connecterWifi();
  client.setServer(MQTT_HOST, MQTT_PORT);
  client.setCallback(recevoirMessage);
}

void loop() {
  if (!client.connected()) {
    connecterMQTT();
  }
  client.loop();

  int pir = digitalRead(PIN_PIR);
  if (pir != ancienPir) {
    ancienPir = pir;
    Serial.print("[PIR] ");
    Serial.print(pir);
    Serial.print(" a t=");
    Serial.print(millis() / 1000.0);
    Serial.println(" s");
  }
  int ldr = analogRead(PIN_LDR);
  bool sombre = (ldr < SEUIL);

  if (pir == HIGH) {
    dernierMouvement = millis();
  }

  if (modeAuto) {
    bool mouvementRecent = (dernierMouvement != 0) && (millis() - dernierMouvement < DELAI);
    lampe = mouvementRecent && sombre;
  }

  digitalWrite(PIN_LED, lampe ? HIGH : LOW);

  if (lampe != ancienneLampe) {
    ancienneLampe = lampe;
    publierStatut();
    Serial.print("[LAMPE] ");
    Serial.print(lampe ? "ON" : "OFF");
    Serial.print(" a t=");
    Serial.print(millis() / 1000.0);
    Serial.println(" s");
  }

  if (millis() - dernierEnvoi > 2000) {
    dernierEnvoi = millis();
    client.publish(TOPIC_PIR, String(pir).c_str());
    client.publish(TOPIC_LDR, String(ldr).c_str());
    if (modeAuto) {
      Serial.print("[CAPTEURS] PIR=");
      Serial.print(pir);
      Serial.print(" | LDR=");
      Serial.println(ldr);
    }
  }
  delay(10);
}
