# Changelog

Release versions follow SemVer. CyInstaller reads the section of the exact app version.
Earlier detailed notes remain in `docs/releases/`.

## [1.12.0] - 2026-11-27
<!-- cyinstaller: severity=recommended -->

> First transition: download the full CyInstaller setup and install into a new empty folder. Do not apply this release ZIP with the old in-app updater.
> Premier passage : téléchargez le setup CyInstaller complet et installez dans un nouveau dossier vide. N’appliquez pas ce ZIP avec l’ancien updater intégré.

### Added
- Native Linux x64 preview using Qt 6: viewer, blank templates, editable objects/layers/masks, undo, CPU effects and metadata plugins, common CYE1 projects, English/French interface and complete offline manual. Linux remains a preview with documented Windows-only codec/HLSL/tool/export limitations.
- Autonomous Linux payload and CyInstaller .run packaging, with native app/update/rollback acceptance tests.
- Installation and updates through CyInstaller in GitHub mode: engine-owned release discovery, verified downloads, process handoff, startup confirmation and rollback.
- One adapter serves automatic checks, Ctrl+U, Settings and the available-update badge. Opening the update window leaves the image editor running; normal close still asks to save unsaved work.
- The first managed installation uses the `CyImgView` program directory by default, with a custom location available. Existing roaming settings and user image projects are preserved. Managed portable copies use their own engine and keep settings under UserData/config.
- Complete offline manual and Windows integration remain part of the payload. Custom HLSL effects are preserved as mutable application files.

### Changed
- Removed application-owned GitHub release selection, ZIP download, in-process file replacement and the old setup build. New installations and future updates use CyInstaller with HTTPS and SHA-256 verification.
- Unmanaged development builds disable updates explicitly. An incomplete managed installation presents repair/setup guidance instead of falling back to the legacy updater.
- The package uses the published CyInstaller v0.1.0 engine. GitHub-mode metadata carries no publisher signature.

### Français
- Préversion Linux x64 native avec Qt 6 : visualisation, modèles vierges, objets/calques/masques modifiables, annulation, effets CPU, plugins de métadonnées, projets CYE1 communs, interface anglais/français et manuel hors ligne. Les limites propres aux codecs/HLSL/outils/exports Windows sont documentées.
- Paquet Linux autonome et setup CyInstaller .run, avec tests natifs d’installation, mise à jour et retour arrière.
- Installation et mises à jour signées avec CyInstaller : recherche des versions, téléchargements vérifiés, relais de processus, confirmation du démarrage et retour arrière gérés par le moteur.
- Un adaptateur unique dessert les recherches automatiques, Ctrl+U, les Paramètres et la pastille de mise à jour. L’ouverture de sa fenêtre laisse l’éditeur utilisable ; la fermeture normale demande toujours d’enregistrer le travail non sauvegardé.
- La première installation gérée utilise par défaut le dossier `CyImgView`, avec un emplacement personnalisable. Les réglages existants et projets personnels sont conservés. Les copies portables passent par le setup pour activer les mises à jour gérées.
- Le manuel hors ligne et l’intégration Windows restent distribués. Les effets HLSL personnalisés sont déclarés comme fichiers applicatifs modifiables.
- Retrait de la sélection de releases GitHub, du téléchargement ZIP et du remplacement de fichiers propres à l’application, ainsi que de l’ancien setup. Les nouvelles installations et mises à jour utilisent le protocole signé CyInstaller.
- Les compilations de développement désactivent explicitement les mises à jour. Une installation gérée incomplète propose une réparation ou le setup, sans repli vers l’ancien updater.
- La CI compile une révision précise de CyInstaller : son dépôt privé ne disposait encore d’aucune release moteur ni de tag réutilisable `v1` lors de l’intégration. Les clés de signature restent hors du payload.

## [1.11.1] - 2026-11-07

- Complete RAW runtime packaging with newer MSVC versions and static Exiv2 linking. See [detailed release notes](docs/releases/1.11.1.md).

## [1.11.0] - 2026-11-07

- Searchable metadata editor and independent reader/writer plugin ABI. See [detailed release notes](docs/releases/1.11.0.md).
