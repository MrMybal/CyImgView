---
id: troubleshooting
title: Dépannage
description: Résolvez les problèmes courants de couleurs, calques, peinture et fichiers.
section: Assistance
order: 125
sourceRevision: 3
---


## Trouver une solution {#problems}

| Problème | Vérification et solution | Résultat attendu |
|---|---|---|
| Le glissement déplace un calque | Le bouton **droit** déplace la vue ; V et le glissement gauche déplacent le contenu. | La vue se déplace et le calque reste en place. |
| L’image reste en noir et blanc | [Annuler le mode ou son application](doc:black-white#cancel). | Les couleurs réapparaissent. |
| Impossible de peindre un texte ou une forme | Créez un calque de pixels ou convertissez l’objet dans le menu de son calque. | Le pinceau laisse une trace sur le calque de pixels. |
| La peinture semble invisible | Vérifiez calque actif, œil, opacité, édition du masque et sélection. | Le trait apparaît dans la zone de travail. |
| Un shader manque | Consultez son `.hlsl.errors.txt`, corrigez le contrat et redémarrez. | Le shader figure dans la galerie. |
| Une image ne s’ouvre pas | Vérifiez [formats et limites](doc:formats#formats), puis essayez un export original. | Un fichier compatible s’affiche. |
| Créer est désactivé | Vérifiez dimensions et nombre total de pixels. | Le bouton Créer devient disponible. |
| Les objets modifiables ont disparu après export | Rouvrez le `.cyimg` ; PNG/JPEG sont aplatis. | Les objets et calques sont à nouveau modifiables. |

## Aide locale manquante {#help}

Ouvrez `Documentation/Documentation.html` depuis le dossier de l’application. Si l’aide est absente ou s’affiche sans mise en forme, réinstallez l’application ou extrayez de nouveau l’archive portable complète. Vérifiez que `DocData/` se trouve à côté du fichier HTML. Une fois l’aide restaurée, **F1** ouvre la rubrique correspondant à la fenêtre active.

## Notes et positions de lecture {#storage}

Certains navigateurs restreignent le stockage des URL locales ou fenêtres privées. CyDoc signale l’indisponibilité de la persistance ; exportez vos notes en JSON. Gardez un chemin d’aide stable. Les positions sont conservées pendant une session et les liens précis vers une section ou un média restent prioritaires.
