---
id: linux
title: Préversion native Linux
description: Installer et utiliser le bureau Linux natif, avec ses différences actuelles.
section: Guides
parent: overview
order: 6
sourceRevision: 4
---

## Bureau natif {#linux}

CyImgView 1.12.0 introduit une **préversion Linux x64**, écrite en C++ avec Qt 6. Elle fonctionne nativement, sans Wine. Son interface est disponible en anglais et en français ; choisissez la langue dans **Paramètres** (roue dentée), puis redémarrez. Le manuel hors ligne complet reste disponible dans les deux langues.

L’espace natif reprend la barre compacte Windows, les onglets, la colonne d’outils, les calques et la galerie intégrée. Leurs couleurs, dimensions, ordre des outils, modèles et paramètres d’effets proviennent de sources communes. Le rendu et les événements restent propres à chaque plateforme. La parité complète de l’interface et des fonctions Windows n’est pas encore atteinte ; consultez les limites ci-dessous.

```image
{"id":"linux-editor","src":"assets/screenshots/linux-editor-fr.png","alt":"Éditeur Linux natif avec objets modifiables et calques","title":"Espace de retouche Linux","controls":"minimal"}
```

## Installer ou garder une copie portable {#installation}

Vous pouvez choisir un autre dossier d’installation si vous avez les droits nécessaires.

Lorsque la version Linux sera publiée, téléchargez `CyImgView-<version>-linux-x64-setup.run` depuis la [page officielle des versions](https://github.com/MrMybal/CyImgView/releases). Cet installeur complet fonctionne hors ligne. Rendez-le exécutable, puis lancez-le :

```sh
chmod +x CyImgView-<version>-linux-x64-setup.run
./CyImgView-<version>-linux-x64-setup.run
```

L’emplacement par défaut pour l’utilisateur courant est `~/.local/opt/CyImgView`. La configuration se trouve dans `~/.config/CyImgView`, les données dans `~/.local/share/CyImgView/data`. CyInstaller enregistre les lanceurs de l’application et des projets tout en conservant les applications par défaut existantes. **Paramètres > Rechercher maintenant**, ou **Ctrl+U**, ouvre les mises à jour et la maintenance. Une copie portable gérée utilise son propre moteur et conserve ses réglages dans `UserData/config/`. Installez le paquet Debian local vérifié avec `apt install ./CyImgView-1.12.0-linux-x64.deb`. Le setup accepte aussi `--silent`.

Le portable `CyImgView-<version>-linux-x64.zip` contient Qt, les plugins d’image, les licences et le manuel hors ligne. Extrayez l’archive entière, conservez les permissions d’exécution, puis lancez `./CyImgView`. Gardez ensemble ses dossiers `lib`, `qtplugins`, `plugins`, `translations`, `resources` et `Documentation`. N’utilisez pas l’application en root pour la retouche courante.

Le paquet cible **x86-64 et glibc 2.35 ou plus récente**, avec une compilation sous Ubuntu 22.04. Une session X11 ou XWayland et les bibliothèques graphiques de la distribution sont nécessaires. Les plugins Wayland natifs sont inclus, mais les sessions Wayland restent à valider. Les autres distributions, ARM64 et l’installation pour tous les utilisateurs demandent encore une validation séparée.

## Visualiser, créer et retoucher {#editing}

La galerie montre six aperçus par page sur la scène de test Windows. Choisir un effet le prévisualise sur le document avant application. Développement expose les treize réglages de Base ; les panneaux avancés Courbe des tonalités, TSL, Étalonnage, Détail, Effets et Géométrie sont explicitement indisponibles. Son rendu CPU n’est pas équivalent au rendu Direct2D/HLSL Windows. Noir & blanc utilise le plugin existant, avec ses préréglages, son mélangeur couleurs/canaux, sa tonalité, son virage et son grain.

- Ouvrez des images ou projets `.cyimg`, parcourez la pellicule du dossier, zoomez autour du pointeur et animez les GIF/WebP pris en charge.
- **Ctrl+N** propose des modèles pour écran, photo, impression et une taille personnalisée. Choisissez un fond opaque ou transparent.
- Peignez ou gommez sur les calques de pixels. Gardez textes, rectangles, ellipses, lignes et flèches sous forme d’objets modifiables ; pixellisez-les explicitement avant de peindre dessus.
- Le glissement droit, central ou avec Espace déplace la vue. Avec l’outil Déplacer, le glissement gauche modifie un objet ou calque. L’image s’ajuste au départ à la place réelle entre les panneaux.
- Le clic droit sur les calques permet de créer, dupliquer, renommer, réordonner ou fusionner, de régler le mode de fusion et d’ajouter ou modifier les masques.
- Enregistrez en `.cyimg` pour conserver objets, calques et masques entre Windows et Linux. L’export fusionné utilise PNG, JPEG, BMP et les encodeurs WebP/TIFF présents dans le paquet. L’export PSD reste propre à Windows.

**Développement** et **Noir et blanc** proposent un aperçu temporaire ; **Original** affiche l’image sans les réglages. **Annuler** conserve l’original ; **Appliquer** crée une modification annulable. La galerie prévisualise l’effet sélectionné sur le document, en ciblant le calque actif ou l’image entière. L’application à l’image entière fusionne les calques ; sur un objet, elle le pixellise. L’annulation restaure le document précédent.

```image
{"id":"linux-effects","src":"assets/screenshots/linux-effects-fr.png","alt":"Galerie d’effets Linux avec vignettes sur une image de test et aperçu avant/après","title":"Prévisualiser avant d’appliquer","controls":"minimal"}
```

## Métadonnées et plugins natifs {#plugins}

**Ctrl+I** ouvre la recherche des métadonnées, l’édition typée, l’ajout et la suppression des champs, l’export JSON et l’enregistrement en copie. Le remplacement d’une source garde une sauvegarde. Les champs structurels et formats sans moteur d’écriture adapté restent en lecture seule. L’édition des métadonnées concerne le fichier sur disque indépendamment des retouches non enregistrées du canevas.

Le paquet comprend les codecs Qt, LibRaw, Exiv2, des effets CPU supplémentaires et le plugin du mode noir et blanc. Les codecs Qt réellement présents déterminent les formats courants ; LibRaw ajoute les fichiers RAW compatibles. Le décodage, les callbacks de métadonnées et les effets natifs s’exécutent dans des processus de travail séparés : un plugin qui plante ne ferme pas l’éditeur.

Les plugins doivent être compilés **pour Linux x64** en bibliothèques partagées (`.so`) et placés dans `plugins`, à côté de l’exécutable. Les DLL Windows ne peuvent pas être chargées. Les entrées de décodage, de métadonnées et d’effets/modes CPU gardent le SDK C public. Utilisez `CYIMG_PLUGIN_EXPORT` dans `cyimg_export.h`. Les chaînes de l’ABI utilisent le `wchar_t` de la plateforme : UTF-16 sous Windows, UTF-32 sous Linux. Cela ne change pas le format `.cyimg`, qui conserve toujours ses textes en UTF-16.

La préversion Linux exécute les effets/modes CPU et leurs paramètres. Les outils/actions des autres plugins et les callbacks de document Windows au-delà de la traduction/annulation ne sont pas implémentés dans cet hôte Linux. Les effets HLSL/Direct3D et la collection de décodeurs techniques propre à Windows ne sont pas portés. La liste des formats Windows et ses captures ne prouvent pas leur prise en charge Linux.

## Aide, récupération et limites actuelles {#help}

**F1** ouvre `Documentation/Documentation.html` dans le navigateur par une URL locale `file://`. Aucun serveur ni réseau n’est nécessaire. Le bouton **?** ouvre l’aide contextuelle ; le sommaire donne accès à ce guide Linux. Conservez toutes les ressources `DocData` avec le lecteur.

Fermez normalement l’application avant de déplacer ou remplacer ses fichiers. La mise à jour gérée demande sa fermeture ; le dialogue normal pour enregistrer ou annuler reste actif. Un redémarrage réussi confirme la nouvelle version à CyInstaller. Des démarrages non confirmés peuvent proposer un retour arrière. Désinstallez avec l’interface de maintenance CyInstaller installée, en choisissant de conserver ou retirer configuration et données.

La préversion utilise un rendu CPU du canevas. Elle ne reprend pas encore toutes les fonctions Windows de visualisation, gestion des couleurs, développement photo ou export avancé. Les grandes images et effets tiers lents peuvent prendre du temps ; enregistrez régulièrement votre projet modifiable. Les polices Linux peuvent modifier l’apparence du texte entre plateformes, tout en conservant son contenu et sa géométrie modifiables. Les tests natifs automatisés couvrent l’échange de projets, le dessin, les masques, l’annulation, les aperçus, les erreurs de plugins et la fermeture normale ; les validations par plateforme figurent dans le rapport du build.
