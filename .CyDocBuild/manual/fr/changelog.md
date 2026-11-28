---
id: changelog
title: Quoi de neuf ?
description: Découvrez les évolutions récentes pour le travail sur les images.
section: À propos
order: 250
sourceRevision: 8
---


## 1.12.0 — Intégration de CyInstaller {#v1-12-0}

- Les copies installées et portables gérées délèguent les mises à jour, la vérification, la fermeture normale, la relance et le retour arrière à CyInstaller. Le démarrage est enregistré avant les plugins puis confirmé après une initialisation réussie.
- Configuration existante et projets modifiables sont conservés ; les effets HLSL personnels restent modifiables.
- Le premier passage depuis l’ancien installeur nécessite un nouveau dossier vide et un setup manuel. Consultez le [guide de migration](updates.md#migration).
- Cette version des sources est préparée localement ; les téléchargements publics restent sur la dernière release publiée jusqu’à publication.

## 1.11.1 — Distribution complète du runtime RAW {#v1-11-1}

- L’installeur et le ZIP portable incluent le runtime natif OpenMP nécessaire au plugin RAW, y compris avec les nouvelles versions de Visual Studio utilisées par GitHub.
- La compilation et la vérification du paquet s’arrêtent désormais si cette dépendance manque. Les fonctions de métadonnées et le manuel de la version 1.11.0 sont inclus.
- Les compilations neuves imposent la liaison statique d’Exiv2 pour que le fournisseur ne dépende pas d’une DLL `exiv2.dll` non distribuée.

## 1.11.0 — Éditeur de métadonnées et plugins dédiés {#v1-11-0}

- Appuyez sur **I** ou **Ctrl+I** pour rechercher et lire les métadonnées typées, ajouter ou supprimer des champs, puis enregistrer les modifications ou une copie séparée. Exportez les données affichées au format JSON.
- Le fournisseur natif intégré lit EXIF, IPTC, XMP, GPS, les profils ICC et les commentaires ; les blocs texte PNG exposent aussi les paramètres de génération et les autres textes libres. L’écriture dépend du conteneur et du groupe de métadonnées.
- L’enregistrement utilise une copie privée, détecte les changements du fichier source, vérifie les champs écrits et conserve une sauvegarde lors du remplacement de la source. Les champs structurels et les formats sans moteur d’écriture restent en lecture seule.
- Ajoutez des lecteurs et rédacteurs indépendants grâce à l’API publique de plugins DLL. Consultez le [guide des métadonnées](metadata.md) et la [référence des fournisseurs](metadata-api.md).
- Ces opérations modifient le fichier image sur disque indépendamment des modifications de pixels et de calques non enregistrées. Exportez les projets natifs `.cyimg` vers une image avant d’utiliser cet éditeur.

## 1.10.2 — Icône dédiée aux documents CyImg {#v1-10-2}

- Repérez les projets modifiables `.cyimg` grâce à une icône de document avec des calques et la mention CYIMG, distincte du logo rond de l’application.
- L’installeur enregistre le format de projet natif dans Windows. L’application installée actualise cette association après une mise à jour automatique.
- Les choix existants pour d’autres applications et les formats d’image courants sont conservés. Les copies portables ne remplacent pas l’association de la version installée.

## 1.10.1 — Lecteur documentaire actualisé {#v1-10-1}

- Recherchez depuis la barre du haut ou avec Ctrl+K et parcourez les guides et API organisés en rubriques, avec des infobulles descriptives.
- Consultez le manuel complet en français ou en anglais, avec captures, schémas et références des API publiques.
- F1 ouvre `Documentation/Documentation.html` au sujet courant ; le dégradé dispose de son propre guide. Les autres langues d’interface ouvrent le manuel anglais complet.
- Gardez tout le dossier `Documentation/` à côté de l’exécutable. Le manuel fonctionne toujours sans connexion Internet.

## 1.10.0 — Manuel local illustré {#v1-10-0}

- Consultez le manuel complet français/anglais avec captures, schémas et comparaisons d’images, sans connexion Internet.
- F1 et les boutons d’aide ouvrent le guide de la vue, de l’outil, de l’effet ou du mode courant. La fenêtre Nouvelle image ouvre le guide des modèles.
- Retrouvez la liste des plugins installés dans le menu contextuel de la visionneuse.
- La distribution portable et l’installeur incluent tout le dossier `Documentation/`. Conservez-le à côté de l’exécutable.

## 1.9.0 — Documents, objets et effets {#v1-9-0}

- Créez des images vierges avec 18 modèles écran, photo et impression, dimensions personnalisées et fond transparent, blanc ou noir.
- Gardez textes, formes et flèches modifiables sur des calques séparés ; déplacez-les ou convertissez-les en pixels pour peindre dessus.
- Utilisez les menus des calques, modes de fusion et masques modifiables. Les projets `.cyimg` conservent objets, masques et calques.
- Parcourez les aperçus réels sur une image de test commune, appliquez un effet au calque ou à l’image entière et ajoutez des shaders HLSL dans `plugins/effects/`.
- Annulez le mode Noir et blanc ou son application. Maintenez le bouton droit sur l’image pour déplacer la vue sans modifier les objets ni peindre.
- Le cadrage tient compte des barres d’outils. Les nouveaux contrôles sont disponibles en français et en anglais.

L’emplacement des futurs outils IA est prévu ; aucun modèle ni service IA n’est fourni.

Les notes originales de la version 1.9.0 restent dans le dépôt, sous `docs/releases/1.9.0.md`.
