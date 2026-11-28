# CyImgView 1.12.0 — validation Linux native

Validation locale du 27 novembre 2026. **Préversion x64 native C++ / Qt 6**, sans Wine. Les binaires restent locaux ; aucune publication GitHub ni modification de l’installation personnelle Windows n’a été réalisée.

> Ce rapport concerne le premier assemblage Linux, dont la présentation a été refusée. Les résultats fonctionnels et CyInstaller ci-dessous ne constituent pas une validation de parité visuelle. La correction locale et ses limites sont suivies dans [le rapport dédié](linux-ui-parity.md). Les anciens paquets `dist/cyinstaller/v1.12.0/` contiennent encore l’ancienne interface.

## Environnements réellement testés

| Environnement | Usage | Résultat |
|---|---|---|
| Ubuntu 22.04 x64 dans Podman | Compilation GCC 11, Qt 6.2.4, glibc 2.35, tests et assemblage du paquet | Réussi |
| VM `CyDSP-Linux-Validation-20261125`, Ubuntu 24.04.5 x64 | Exécution du paquet avec son Qt embarqué, tests natifs et setup graphique | Réussi |
| VM `cyinstaller-linux`, Ubuntu 24.04.5 x64, sans Qt système | Même paquet autonome, tests natifs et setup graphique | Réussi |

Malgré leurs noms/configurations VirtualBox, les deux VM utilisent la même distribution Ubuntu 24.04. Cette validation ne représente donc pas deux distributions différentes. Les sessions graphiques testées sont X11 sous Xvfb. Aucun autre projet de ces VM n’a été arrêté ou remplacé.

## Application et échange de projets

Qt Test rapporte **20 réussites, 0 échec, 0 test ignoré** dans chacun des trois environnements : 18 cas fonctionnels et les étapes d’initialisation/nettoyage.

- Lecture/écriture CYE1 avec texte Unicode, objets, transformations et masques ; rejet d’un projet tronqué sans perte du document ouvert.
- Lecture d’un vrai projet Windows. Vérification inverse avec un projet créé par Linux, ouvert et réenregistré par le vrai éditeur Windows, puis relu sous Linux.
- Peinture, annulation/rétablissement, masque, modes de fusion et fusion des calques avec opacités appliquées une seule fois.
- Objets conservés jusqu’à leur pixellisation explicite ; glissement droit réservé au déplacement de la vue ; ajustement à la zone centrale disponible.
- Aperçus d’effets sans mutation du document, annulation du noir et blanc, effets/mode CPU natifs et traduction des paramètres des plugins.
- Image et métadonnées sur chemins Unicode, écriture privée, sauvegarde de l’original, conflit de source et refus d’un lot comprenant un fournisseur absent.
- Plugin `.so` de test pour décodage et métadonnées ; plantage volontaire confiné au processus de travail.
- Protocole de mise à jour, état portable/développement, arguments et conservation du document après annulation d’une fermeture par SIGTERM.

Les captures réelles du bureau, de la galerie, des modèles et du développement ont été examinées. Le manuel contient les captures Linux françaises et anglaises, avec navigation vers le chapitre Linux depuis l’application.

![Éditeur Linux natif en français](../../.CyDocBuild/assets/screenshots/linux-editor-fr.png)

## CyInstaller

**27 contrôles d’acceptation réussis sur chaque VM** avec les révisions CyInstaller/CyUI verrouillées dans `.cyinstaller/engine.lock.json`. Les essais utilisent les redirections officielles `CYI_SANDBOX` / `CYI_RELEASES_DIR`, une clé éphémère et deux vrais exécutables natifs, 1.12.0 et la cible de test 1.12.1.

Le cycle couvre le refus d’une destination occupée, le vrai setup `.run`, ses sept captures de pages, les lanceurs et l’icône des projets, la conservation des associations par défaut, la reprise des préférences, la découverte signée, le refus d’une signature et d’un payload altérés, le téléchargement, la fermeture et la relance, la confirmation de santé, les projets/préréglages/fichiers modifiables préservés, `verify`, le retour arrière, le code 103 après démarrages non confirmés et la désinstallation en conservant les données choisies.

L’exécution du setup silencieux a également été vérifiée lors du premier assemblage. La clé permanente de l’éditeur est restée sur le PC de signature. Les setups et ZIP Windows/Linux ont ensuite été réunis dans une seule distribution locale ; les métadonnées finales Ed25519 et toutes les empreintes ont été vérifiées indépendamment. Le cycle Windows partagé a été rejoué : **30 contrôles réussis**, plus les régressions natives éditeur, métadonnées et updater.

## Distribution et documentation

- Paquet Linux : 234 fichiers, dont 107 ELF x64 ; 78 bibliothèques embarquées ; Qt 6.2.4 ; aucune dépendance glibc au-delà de 2.35. Les bibliothèques graphiques du système restent requises.
- Qt, LibRaw et les autres dépendances Linux sont accompagnés des notices de leurs paquets de distribution. `resources/linux-build.json` donne leurs versions exactes ; les notices indiquent aussi les sources amont. Le projet reste sous GPL v3.
- Lecteur CyDoc complet : 104 pages EN/FR, modules `image` et `gallery`, ressources locales, aucune source interne exportée. Les 12 tests documentaires et les routes contextuelles passent.
- Aucun réglage personnel, clé privée, fichier de test ou état `_cyinstall` fabriqué ne figure dans les payloads. Gitleaks n’a trouvé aucun secret dans les sources modifiées.
- Scripts Python, JSON, PowerShell et workflow YAML analysés ; contrôle des espaces du diff avec prise en charge des fins de ligne Windows.

Les logs et captures bruts restent dans `build/linux-validation/`, les reçus d’essai dans les dossiers d’acceptation propres à chaque VM. Les commandes reproductibles figurent dans [le guide de compilation Linux](../../tools/README-linux.md). Les sorties distribuables locales sont dans `dist/cyinstaller/v1.12.0/` ; `dist/cyinstaller-linux/` est seulement une étape intermédiaire non signée.

## Limites restantes

La préversion Linux ne reproduit pas encore tous les codecs, outils/actions de plugins, préréglages, contrôles photo et exports Windows. HLSL/Direct3D n’est pas porté. Les DLL Windows ne se chargent pas sous Linux ; utiliser des `.so` compilés pour cette plateforme. Les polices peuvent modifier l’apparence du texte entre systèmes.

Wayland natif, ARM64, autres distributions et installation machine avec élévation ne sont pas validés. La CI multi-plateforme est préparée mais n’a pas été exécutée sur GitHub ; ses secrets de lecture des sources privées et de signature restent à configurer. Le téléchargement HTTPS et les mises à jour publiques 1.12.0 ne pourront être vérifiés qu’après publication. Les essais locaux ont utilisé le véritable moteur avec une source de releases locale officielle.
