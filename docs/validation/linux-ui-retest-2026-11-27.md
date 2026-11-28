# CyImgView 1.12.0 — essais Linux de l’interface corrigée

Validation locale du 27 novembre 2026. Cette campagne concerne **le nouveau paquet avec l’interface corrigée**, et non l’ancien assemblage décrit dans `linux-1.12.0.md`. Aucun push, déploiement GitHub ou remplacement de l’installation Windows personnelle n’a été effectué.

## Résultats

| Environnement réel | Application | CyInstaller |
|---|---|---|
| Ubuntu 22.04 x64, conteneur Podman de compilation, Qt 6.2.4 | 24 réussites, 0 échec, 0 test ignoré | Assemblage des setups et du portable |
| VM `CyDSP-Linux-Validation-20261125`, Ubuntu 24.04.5 x64 | 24 réussites sous X11/Xvfb ; 12 captures réelles EN/FR | 27 contrôles réussis |
| VM `cyinstaller-linux`, Ubuntu 24.04.5 x64, sans Qt Widgets système | Même paquet, 24 réussites sous X11/Xvfb ; 12 captures réelles EN/FR | 27 contrôles réussis |

Les deux VM utilisent réellement la **même distribution et le même noyau 6.8.0-151-generic**. Elles ne constituent pas une validation sur deux distributions Linux différentes. Ubuntu 22.04 est ici l’environnement de compilation et de tests automatisés, pas une troisième VM de bureau.

Les 285 fichiers de sources/ressources transférés ont été vérifiés par SHA-256 avant compilation. Les 235 fichiers du paquet ont ensuite été contrôlés à l’identique sur chaque VM. Le binaire testé est le même :

```text
CyImgView 1.12.0 (Linux x64)
SHA-256: 33b4f616d125df61d1aeeb7ea98b487b9790efcd8a7dced2b832241e41614a4b
Qt embarqué: 6.2.4
Exigence glibc maximale: 2.35
```

Le paquet vérifié contient 107 fichiers ELF x64, 78 bibliothèques embarquées, les quatre plugins Linux, les traductions Qt françaises, les fontes Selawik et leur licence, ainsi que le véritable lecteur CyDoc EN/FR avec ses ressources. Seuls les modules documentaires `image` et `gallery` sont distribués. Les tests, clés, profils de navigateur et configurations personnelles sont exclus du payload.

## Parcours couverts

L’application est exécutée avec la plateforme Qt **xcb**, dans un vrai serveur X11 Xvfb ; les essais du paquet ne se limitent pas au backend Qt offscreen. Les 22 cas fonctionnels, plus initialisation/nettoyage, couvrent l’échange de projets Windows/Linux, les objets modifiables, le dessin, le déplacement droit de la vue, le cadrage de l’image, les 18 modèles, les calques, les fusions, les masques, l’annulation des modes/effets, les préréglages Noir & blanc, les métadonnées, les plugins isolés et la fermeture avec modifications non enregistrées.

Les vues Visionneuse, Retouche, Galerie d’effets, Développement, Noir & blanc et Nouvelle image ont été ouvertes et capturées en anglais et en français dans chaque VM. La fenêtre principale est capturée à 1440 × 900 ; le dialogue Nouvelle image à 977 × 709. Les exemples utilisent uniquement une image publique de démonstration.

Le véritable lecteur HTML embarqué a également été ouvert depuis son URL `file://` dans Firefox Linux 160.0.1, en anglais et en français. Les captures montrent le lecteur avec sa navigation, sa recherche et le contenu traduit, sans serveur web. Ce contrôle visuel de la page d’accueil ne remplace pas une validation exhaustive de chaque interaction des médias.

Les 27 contrôles de CyInstaller, rejoués dans chaque VM avec le véritable moteur natif, couvrent notamment :

- Installation par le setup graphique `.run`, pages de l’installateur, moteur et reçu installés, lanceurs et icône des projets distincte.
- Refus d’un dossier occupé et conservation de la configuration et des associations d’image existantes.
- Deux vrais exécutables de versions croissantes, releases de test signées, découverte et téléchargement de la mise à jour.
- Rejet d’une signature et d’un payload altérés.
- Mise à jour, fermeture normale, relance du document Unicode et confirmation du démarrage.
- Conservation des projets, réglages et fichiers de plugins ajoutés par l’utilisateur.
- Vérification des fichiers, retour à la version précédente et récupération après démarrages non confirmés.
- Désinstallation complète du logiciel de test en conservant les données choisies et les associations existantes.

Chaque campagne utilise un bac à sable neuf et une **clé éphémère de test**. La clé permanente de l’éditeur n’a pas quitté le PC. Les installations de test ont été désinstallées ; les copies portables et les preuves restent dans les dossiers dédiés des VM.

## Artifacts et reproduction

Le ZIP portable testé est conservé localement dans `dist/linux-validation/2026-11-27-ui/CyImgView-1.12.0-linux-x64.zip`, avec son `SHA256SUMS.txt`. Il s’agit d’une préversion locale ; aucune nouvelle release publique n’a été signée ni publiée. Les anciens setups de `dist/cyinstaller/v1.12.0/` n’ont pas été remplacés.

Son contenu a été revérifié sur le PC : 235 fichiers identiques aux hashes du paquet exécuté dans les VM, avec conservation des permissions d’exécution Unix. SHA-256 du ZIP : `fe3b773483a65475690111e7a8414f8e0a8f484142649ea2547bde594a4259ea`.

Les preuves brutes, listes de hashes, captures et logs sont dans `build/linux-validation/ui-linux-retest/`. Les clés éphémères et profils Firefox ne sont pas inclus dans les archives de preuves.

Les commandes de compilation, d’assemblage et d’acceptation se trouvent dans [le guide Linux](../../tools/README-linux.md). Pour reproduire les contrôles du paquet dans une VM, utiliser son Qt embarqué, exécuter `cyimg_linux_tests` sous `xvfb-run`, puis `tools/linux/test_installer.py --capture-setup` avec le payload, le moteur et le véritable exécutable de version suivante. Le script d’acceptation ne cible que les processus de son propre dossier d’installation.

## Limites

Ces réussites valident les fonctions effectivement portées et le cycle d’installation testé. **Elles ne prouvent pas une équivalence complète avec Windows.** Les panneaux avancés de Développement, certains outils/actions de plugins, les effets HLSL/Direct3D et des formats/exports Windows restent à porter. Le rendu CPU Base, les métriques des fontes et quelques contrôles diffèrent du rendu Windows.

Wayland natif, ARM64, d’autres distributions, une session avec GPU matériel et l’installation pour tous les utilisateurs ne sont pas validés par cette campagne. Les mises à jour ont été testées avec une source locale de releases signées ; le téléchargement HTTPS public et la CI GitHub restent à vérifier après une publication autorisée.
