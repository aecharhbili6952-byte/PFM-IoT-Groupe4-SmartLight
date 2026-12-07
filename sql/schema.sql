-- ============================================================
--  SmartLight - Base SQLite (smartlight.db)
--  Projet de Fin de Module IoT - Groupe 4 - UCA FSSM 2026/2027
--  ------------------------------------------------------------
--  Une seule table, avec une colonne zone :
--    zone = 'escalier' (ESP32 reel) ou 'couloir' (Wokwi)
--  Le fichier smartlight.db n'est JAMAIS dans Git (donnees locales).
-- ============================================================

CREATE TABLE IF NOT EXISTS mesures (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  date TEXT,
  zone TEXT,
  mouvement INTEGER,
  luminosite INTEGER,
  lampe INTEGER,
  mode TEXT
);

-- Si la table existe deja sans la colonne zone (ancienne version) :
-- ALTER TABLE mesures ADD COLUMN zone TEXT;

-- ------------------------------------------------------------
--  Requetes utilisees par Node-RED
-- ------------------------------------------------------------

-- Insertion (une ligne a chaque changement d'etat, ou toutes les 10 s) :
-- INSERT INTO mesures (date, zone, mouvement, luminosite, lampe)
-- VALUES ($date, $zone, $mouvement, $luminosite, $lampe);

-- Lecture pour le calcul d'energie (par zone + total) :
-- SELECT date, zone, luminosite, lampe FROM mesures ORDER BY id ASC;

-- Historique luminosite, zone escalier :
-- SELECT date, luminosite FROM mesures
-- WHERE zone = 'escalier' ORDER BY id DESC LIMIT 360;

-- Historique luminosite, zone couloir :
-- SELECT date, luminosite FROM mesures
-- WHERE zone = 'couloir' ORDER BY id DESC LIMIT 360;
