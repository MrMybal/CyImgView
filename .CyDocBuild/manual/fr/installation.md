---
id: installation
title: Installer CyImgView
section: Guides
order: 5
sourceRevision: 7
description: Installez l’application, gardez une copie portable ou désinstallez-la.
parent: overview
---

Ce guide d’installation décrit Windows. Consultez la [préversion native Linux](doc:linux#installation) pour ses paquets et différences.

## Installation {#installation}

Vous pouvez choisir un autre dossier d’installation si vous avez les droits nécessaires.

À partir de la version 1.12.0, les distributions utilisent CyInstaller. Téléchargez `CyImgView-<version>-win-x64-setup.exe` dans les [releases](https://github.com/MrMybal/CyImgView/releases) officielles dès sa disponibilité. Ce setup complet fonctionne hors ligne.

- **Utilisateur actuel** : `%LOCALAPPDATA%\Programs\CyImgView`, sans droits administrateur. Une installation pour tous les utilisateurs est également proposée, avec élévation des droits.
- **Intégration Windows** : raccourci du Menu Démarrer, Bureau facultatif et gestionnaires « Ouvrir avec » pour les formats pris en charge. Les applications par défaut existantes sont préservées.
- **Mises à jour et récupération** : [mises à jour CyInstaller](updates.md), fermeture normale avant remplacement, confirmation du démarrage et retour arrière.
- **Désinstallation** : **Paramètres > Applications** de Windows, via CyInstaller. Configuration et données sont conservées sauf demande explicite de suppression.
- **Setup silencieux** : `CyImgView-<version>-win-x64-setup.exe --silent`. L’ancien `/S` appartient à l’ancien installeur.

Téléchargez l’archive `CyImgView-<version>-win-x64-portable.zip` et extrayez-la entièrement dans un dossier de votre choix. Gardez `_cyinstall/`, `UserData/` et `Documentation/` avec l’exécutable lorsque vous déplacez la copie. Lancez **Ctrl+U** pour mettre à jour cette copie avec son moteur local. Vos réglages sont dans `UserData/config/`.

**Vous utilisez déjà la version 1.11.1 ou antérieure ?** Suivez la [procédure du premier passage](updates.md#migration) avant installation. Les anciennes releases publiques gardent leurs noms et leur installeur d’origine ; ce guide décrit la nouvelle distribution.

## Reconnaître les projets CyImg {#documents}

Les projets modifiables `.cyimg` utilisent une icône de document avec un coin replié, des calques et la mention CYIMG. Le logo rond de CyImgView identifie l’application.

Le setup enregistre un gestionnaire de projets géré distinct. Si une autre application est définie par défaut, choisissez CyImgView pour `.cyimg` avec **Ouvrir avec** ou les **Applications par défaut** de Windows. Les copies portables ne s’enregistrent pas. Le gestionnaire de l’ancien installeur reste intact pendant le premier passage.
