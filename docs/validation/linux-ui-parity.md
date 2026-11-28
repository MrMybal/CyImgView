# CyImgView — correction locale de l’interface Linux

27 novembre 2026. Le premier portage avait remplacé l’interface Windows validée par une présentation Qt avec menus, barres et panneaux standards. Ce choix ne répondait pas à la demande. Qt n’imposait pas cette refonte.

## Correction réalisée

- Espace unique avec la barre compacte de la visionneuse, la pellicule, les onglets Retouche / Développement / Noir & blanc, la colonne d’outils, la palette et les calques aux emplacements Windows. Les menus et panneaux flottants de la première implémentation ne sont plus affichés.
- `src/presentation.h` partage entre Windows et Linux couleurs, géométrie, ordre des outils, palette, 18 modèles de document, définitions des 13 effets et scène de test de la galerie. `src/develop_schema.h` partage les identifiants, libellés, valeurs et limites du mode Développement. Les fichiers Windows consomment ces définitions sans changement de présentation prévu.
- Galerie intégrée, six cartes par page, aperçu réel sur la même scène que Windows, paramètres et cibles calque/image entière. L’application des effets est asynchrone ; une annulation conserve les pixels. Les anciens dialogues Qt de galerie/réglages ont été retirés.
- Nouveau document avec catégories Écran / Photo / Impression, six modèles par catégorie, dimensions personnalisées, inversion de l’orientation et fond transparent/blanc/noir.
- Noir & blanc utilise réellement le plugin commun : préréglages, choix couleurs/canaux, contrôles conditionnels, tonalité, virage et grain. Les boutons passent par le callback du plugin isolé.
- Le mode Développement affiche un histogramme RGB et les treize contrôles de Base dans les groupes Windows. Original, Réinitialiser, Annuler et Appliquer restent dans la même fenêtre.
- Les réglages s’appliquent au calque actif en conservant les autres calques, objets et masques. Entrer puis sortir de Développement sans réglage ne modifie ni pixels ni historique. Le glissement droit conserve le déplacement de la vue. Le pinceau expose taille, opacité et dureté, avec couverture non cumulative à l’intérieur d’un trait.
- Les fontes Selawik normale et semi-grasse sont embarquées avec leur licence OFL ; aucune fonte propriétaire Windows n’a été copiée.

## Vérifications

La correction a été compilée et exécutée dans la VM `CyDSP-Linux-Validation-20261125`, Ubuntu 24.04.5 x64, Qt 6.4.2. Qt Test couvre 22 cas fonctionnels, plus initialisation/nettoyage. Les interactions testées incluent annulation des modes, conservation des calques lors de l’application, annulation d’effet, application d’effet puis Undo, 18 modèles, coordonnées du canevas, dureté/opacité du pinceau, préréglages natifs et les régressions de métadonnées/plugins/projets déjà présentes.

Dernière exécution : **24 réussites, 0 échec, 0 test ignoré**, en 4,79 secondes. Les **108 contrôles** de l’éditeur Windows passent. Les scans Gitleaks de `linux/` et `src/` sont sans fuite, avec les exceptions existantes du dépôt pour les raccourcis traduits ; aucune exception n’a été ajoutée.

Les captures EN/FR sont issues de la véritable application par `--qa-capture`, à 1440 × 900, avec une image publique de démonstration. Elles ont été comparées visuellement aux captures Windows du manuel ; aucune égalité pixel à pixel n’est revendiquée. Les sources des captures et les logs bruts restent dans `build/linux-validation/`.

L’application Windows a été recompilée après l’extraction des définitions communes ; `cyimg_editor_tests.exe` passe, notamment l’annulation, les calques, les masques, les modes et l’aide contextuelle. Les guides et captures Linux EN/FR ont été corrigés. L’export CyDoc vérifié contient 104 pages et les modules `image` + `gallery`.

## Ce qui reste à terminer

Cette correction **ne valide pas encore une équivalence stricte Windows/Linux**. Les six panneaux avancés de Développement ne sont pas portés et l’interface l’indique explicitement. Le rendu CPU Base ne remplace pas exactement le graphe Direct2D/HLSL. Les outils/actions de certains plugins Windows, les réglages avancés, des formats techniques et exports demeurent absents. Les métriques des fontes et quelques icônes/contrôles de plateforme diffèrent encore.

La compilation Ubuntu 22.04 de distribution et les deux cycles CyInstaller ont ensuite été rejoués avec cette correction : **24 tests d’application et 27 contrôles d’installation réussis dans chaque VM**. Voir le [rapport de reprise des tests](linux-ui-retest-2026-11-27.md). Le [rapport initial](linux-1.12.0.md) décrit uniquement l’ancien assemblage. Les paquets `dist/cyinstaller/v1.12.0/` contiennent encore l’interface refusée ; le nouveau portable testé est dans `dist/linux-validation/2026-11-27-ui/`.

Aucun commit, push, déploiement ou remplacement de l’installation personnelle Windows n’a été effectué. Le périmètre natif porté et les parcours CyInstaller testés passent ; la parité complète Windows/Linux et les plateformes non testées restent ouvertes.
