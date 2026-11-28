---
id: privacy
title: Confidentialité et fichiers locaux
description: Comprenez les réglages locaux, les fichiers temporaires et les connexions de mise à jour.
section: Guides
order: 120
sourceRevision: 4
parent: settings
---


## Confidentialité et fichiers locaux {#privacy}

- **Aucune télémétrie**, aucun compte, aucune publicité.
- **Connexions facultatives de mise à jour** : CyInstaller installé interroge les releases publiques de GitHub et télécharge les métadonnées de mise à jour, le moteur et les paquets applicatifs. La recherche automatique est limitée à un intervalle de 20 heures et se désactive dans les Paramètres. Images, documents et réglages ne sont pas envoyés. GitHub reçoit les informations habituelles des requêtes, dont votre adresse IP. Les résultats hors ligne issus du cache sont signalés. Les copies portables gérées appliquent le même réglage de recherche automatique, avec une configuration distincte pour chaque copie. Les versions de développement désactivent les mises à jour.
- **Fichiers locaux** : réglages dans `%APPDATA%\CyImgView\settings.ini` (et `develop_last.ini`
  pour les réglages du mode Développement), journal de plantage éventuel dans
  `%LOCALAPPDATA%\CyImgView\crash.txt` (jamais envoyé), exports temporaires de « Ouvrir avec »
  dans `%TEMP%\CyImgView` (supprimés après 24 h).
- **DICOM** : les données nominatives du patient (nom, identifiant, date de naissance) ne sont
  jamais affichées.
- « Ouvrir avec » ne lance que les applications que vous avez choisies ou que Windows associe au
  format.


CyInstaller conserve les reçus d’installation, le cache des mises à jour et l’état de récupération sous `%LOCALAPPDATA%\CyInstaller`, ou leur équivalent pour tous les utilisateurs. Son moteur installé se trouve dans `_cyinstall`. Ces éléments concernent l’installation, pas vos documents image.

## Manuel local {#manual}

Le lecteur ne contacte aucun service. Les liens externes ne s’ouvrent que si vous les suivez. Le navigateur peut enregistrer localement le thème, la langue, les signets, les notes et les annotations personnelles ; ces données restent dans son stockage local. Elles peuvent être indisponibles ou perdues si le stockage est bloqué ou si le manuel change de chemin.
