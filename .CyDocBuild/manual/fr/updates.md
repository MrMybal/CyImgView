---
id: updates
title: Mettre CyImgView à jour
description: Recherchez une nouvelle version et installez-la depuis l’application.
section: Guides
order: 220
sourceRevision: 6
parent: settings
---

## Rechercher et installer une mise à jour {#updates}

Appuyez sur **Ctrl+U**, ou utilisez le bouton des Paramètres. Les copies installées délèguent les mises à jour à **CyInstaller**. Lorsqu’une version est disponible, cliquez sur **Mise à jour X.Y.Z** pour ouvrir sa fenêtre : consultez les changements, téléchargez puis installez, ou ignorez une version facultative.

La recherche automatique démarre quelques secondes après un lancement réussi. CyInstaller applique l’intervalle de 20 heures et le canal choisi. Désactivez la recherche automatique dans les Paramètres si nécessaire ; la recherche manuelle reste disponible. Les téléchargements sont vérifiés avec les empreintes SHA-256 des métadonnées de la release GitHub. Une erreur réseau ou d’intégrité n’indique jamais que l’application est à jour. Les informations issues du cache sont signalées.

L’ouverture de la fenêtre de mise à jour laisse votre édition ouverte. Quand l’installation demande la fermeture, la confirmation habituelle d’enregistrement protège les modifications. Annulez pour continuer à travailler ; enregistrez un projet `.cyimg` pour conserver calques et objets. Le moteur attend la fermeture normale, installe puis rouvre la dernière image ou le projet enregistré. Les fichiers HLSL modifiés ou personnels de `plugins/effects` sont conservés.

## Premier passage depuis la version 1.11.1 ou antérieure {#migration}

La distribution utilise le mode GitHub de CyInstaller. Le moteur récupère les fichiers via HTTPS et vérifie leurs empreintes SHA-256. Une installation de test déjà configurée en Ed25519 ou avec une autorité racine ne peut pas passer à ce mode par une mise à jour ordinaire. Sauvegardez vos réglages et installez le nouveau paquet dans un dossier distinct.

L’ancien moteur ne peut pas lire les versions CyInstaller. Cette première transition est **manuelle** :

1. Enregistrez votre travail et fermez l’ancienne application. Sauvegardez `%APPDATA%\CyImgView` en dehors des deux dossiers du programme ; gardez une copie indépendante des projets importants.
2. Téléchargez `CyImgView-1.12.0-win-x64-setup.exe` depuis la release officielle **lorsqu’elle sera publiée**. N’utilisez pas une ancienne proposition de mise à jour intégrée pour cette transition.
3. Installez dans un **dossier vide**. Le dossier par défaut est `%LOCALAPPDATA%\Programs\CyImgView`. S’il contient encore l’ancienne application, désinstallez celle-ci en conservant ses données avant de lancer le setup, ou choisissez un autre dossier vide. Les réglages existants sont réutilisés.
4. Lancez le nouveau raccourci, vérifiez vos réglages, ouvrez un projet et testez **Ctrl+U**. Après ces contrôles, retirez l’ancienne installation si vous le souhaitez. Son désinstalleur doit **conserver les réglages** : les deux versions partagent ce dossier.

Une installation déjà gérée conserve son emplacement lors des mises à jour. Pour la déplacer, sauvegardez vos données, désinstallez-la via CyInstaller en conservant la configuration, puis réinstallez dans le dossier de votre choix avec le même périmètre.

Ne copiez pas `_cyinstall` depuis un autre ordinateur et ne le créez pas manuellement. Une destination non gérée déjà occupée est refusée. Une copie portable gérée utilise le moteur de son dossier. Pour une ancienne copie portable, extrayez la nouvelle archive officielle dans un dossier distinct. Une installation gérée endommagée indique comment la réparer, sans revenir à l’ancien téléchargement.

```diagram
{"type":"flow","title":"Relais de mise à jour","nodes":[{"id":"0","label":"Éditeur : enregistrer ou annuler","x":0,"y":20,"width":245},{"id":"1","label":"CyInstaller : vérifier et installer","x":265,"y":20,"width":245},{"id":"2","label":"Relance et confirmation du démarrage","x":530,"y":20,"width":245}],"edges":[{"from":"0","to":"1"},{"from":"1","to":"2"}],"description":"Enregistrez votre travail avant que CyInstaller vérifie et installe la mise à jour. Au redémarrage, l’application confirme son initialisation."}
```

## Récupération {#recovery}

CyInstaller enregistre le démarrage avant l’initialisation des plugins et du rendu. Une nouvelle version n’est confirmée qu’après l’initialisation réussie de l’application. Après plusieurs lancements non confirmés, sa fenêtre de récupération propose la version précédente. Le moteur permet aussi de réparer l’installation. Gardez une sauvegarde indépendante de la configuration : le retour arrière restaure le programme, pas l’historique de vos documents ou réglages.

Le mode GitHub repose sur le dépôt configuré, HTTPS et SHA-256. Les métadonnées de version ne portent pas de signature Ed25519.
