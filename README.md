# SmartLight — Éclairage intelligent hybride

Projet de Fin de Module IoT - Groupe 4 - 3ᵉ Licence SI, Faculté des Sciences Semlalia (UCA, Marrakech), 2026/2027.

## Le projet

Éclairage intelligent d’un bâtiment, en deux zones :

| Zone | Matériel | Connexion |
| --- | --- | --- |
| **Escalier (réel)** | ESP32 DevKit C v4, PIR HC-SR501 (GPIO 27), LDR 2 pattes + 10 kΩ (GPIO 32), 2 LED + 220 Ω (GPIO 26 et 25) | Partage de connexion du téléphone → Mosquitto sur le PC (IP locale) |
| **Couloir (simulé)** | Wokwi : ESP32 DevKit C v4, PIR (GPIO 27), module photorésistance AO (GPIO 34), 1 LED + 220 Ω (GPIO 26) | Wokwi-GUEST → ngrok (`ngrok tcp 1883`) → Mosquitto sur le PC |

Un seul broker Mosquitto sur le PC, un seul dashboard Node-RED à deux zones, une seule base SQLite (`smartlight.db`, table `mesures` avec colonne `zone`).

**Règle AUTO :** lampe ON si mouvement récent (< 10 s) **ET** luminosité LDR < 2000. Publication PIR / LDR toutes les 2 s. Mode MANUEL ON/OFF depuis le dashboard, retour AUTO par le switch.

**Topics MQTT :** `SmartLight/escalier/...` et `SmartLight/couloir/...` (`PIR`, `LDR`, `commande`, `mode`, `statut`).

**Sécurité :** authentification MQTT uniquement (utilisateur `esp32user`), pas de TLS, dashboard Node-RED sans mot de passe.

## Équipe

- Abdessamad Echarhbili — chef, traitement
- Aissam Midine — perception
- Baita Kossi Ferdina — réseau / sécurité
- Youssef Farhat — application

Encadrants : Pr. Abdelmoula Abouhilal et Pr. Abdelali Grif.

## Contenu du dépôt

```
firmware/                  Code de l'ESP32 reel (escalier)
  SmartLight_escalier/
    SmartLight_escalier.ino
wokwi/                     Simulation du couloir (Wokwi)
  sketch.ino               Code du couloir (topics SmartLight/couloir/...)
  diagram.json             Montage Wokwi
  libraries.txt            Bibliotheques (PubSubClient)
nodered/
  flows.json               Flux Node-RED complet (2 zones, energie par zone + total)
mosquitto/
  mosquitto.conf           Configuration du broker (authentification)
sql/
  schema.sql               Table mesures (avec colonne zone) + requetes
```

Projet Wokwi en ligne : https://wokwi.com/projects/481421242825358337

## Mise en route

### 1. Mosquitto (sur le PC)

Créer le fichier de mots de passe **avant** de démarrer (le fichier `passwd.txt` n’est jamais dans Git) :

```
mosquitto_passwd -c "C:\Program Files\mosquitto\passwd.txt" esp32user
```

Puis lancer le broker avec la configuration du projet :

```
mosquitto -c mosquitto.conf -v
```

### 2. Node-RED

Importer `nodered/flows.json` (menu → Import), installer les palettes `node-red-dashboard` et `node-red-node-sqlite`, puis Deploy. Le dashboard : `http://localhost:1880/ui`.

Configurer le nœud broker MQTT avec l’utilisateur `esp32user` et le mot de passe créé à l’étape 1.

### 3. ESP32 réel (escalier)

Dans `firmware/SmartLight_escalier/SmartLight_escalier.ino`, remplacer les valeurs fictives :

- `WIFI_SSID` / `WIFI_PASSWORD` : le partage de connexion du téléphone
- `MQTT_HOST` : l’adresse IPv4 du PC sur ce partage (commande `ipconfig`)
- `MQTT_PASS` : le mot de passe MQTT créé à l’étape 1

Téléverser avec l’IDE Arduino (bibliothèque PubSubClient).

### 4. Couloir simulé (Wokwi + ngrok)

Lancer ngrok (le PC, Mosquitto et ngrok restent allumés pendant la démo) :

```
ngrok tcp 1883
```

Dans `wokwi/sketch.ino`, remplacer `MQTT_HOST` / `MQTT_PORT` par l’adresse et le port donnés par ngrok (l’adresse change à chaque redémarrage), et `MQTT_PASS` par le mot de passe MQTT. Puis lancer la simulation dans Wokwi.

## Limite connue

En mode AUTO, la LED éclaire la LDR : la mesure de luminosité peut passer au-dessus du seuil alors que la pièce est sombre, et la lampe peut clignoter. C’est accepté comme limite connue du montage (décision du groupe).

## Valeurs fictives

Ce dépôt ne contient **aucun mot de passe ni adresse IP réelle** : toutes les valeurs d’identification sont fictives et à remplacer localement. Les fichiers `smartlight.db`, `passwd.txt` et `flows_cred.json` ne sont jamais versionnés (voir `.gitignore`).
