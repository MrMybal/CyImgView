---
id: quickstart
title: Premiers pas en cinq minutes
description: Ouvrez une photo, faites une première retouche et enregistrez une copie.
section: Guides
order: 10
sourceRevision: 3
parent: overview
previous: overview#start
next: export#project
---


## Ouvrir votre première image {#open}

Prenez une photo JPEG ou PNG. Ce parcours vous guide de l’ouverture à une copie prête à partager.

```steps
{"items":[{"title":"Ouvrir une photo","body":"Choisissez un JPEG ou un PNG avec **Ctrl+O**, ou glissez-le sur la fenêtre.","result":"La photo apparaît dans la visionneuse.","troubleshooting":"Consultez les [formats pris en charge](doc:formats#formats)."},{"title":"Examiner la photo","body":"Zoomez avec la molette ou double-cliquez pour basculer entre ajustement et taille réelle.","result":"La vue change de grossissement."},{"title":"Ajouter une annotation","body":"Appuyez sur **E**, puis [ajoutez un titre ou une flèche](doc:edit#objects).","result":"L’annotation apparaît au-dessus de la photo."},{"title":"Enregistrer le projet","body":"Choisissez **Enregistrer sous → Projet CyImgView (.cyimg)**.","result":"À la réouverture du projet, les calques et les objets restent modifiables."},{"title":"Partager une copie","body":"[Exportez en PNG ou JPEG](doc:export#export) sous un autre nom.","result":"Vous obtenez une image aplatie à partager."}]}
```

## Déplacer la vue sans modifier le contenu {#navigation}

Dans l’éditeur, **maintenez le bouton droit et glissez** pour déplacer la vue. Le glissement gauche utilise l’outil actif : avec **V**, il déplace un objet ou un calque. Ce sont deux actions différentes.

## Partir d’une image vide {#blank}

**Ctrl+N** ouvre les [modèles de documents](doc:new-document#templates). Choisissez une taille et un fond, puis Créer. **Ctrl+Maj+N** ajoute un calque pour peindre.

## Du projet à l’image partagée {#workflow}

Le projet .cyimg conserve votre travail. Exportez une nouvelle copie après chaque retouche à partager.

```diagram
{"type":"flow","title":"Conserver le projet et partager un export","nodes":[{"id":"0","label":"Ouvrir / créer","x":0,"y":20,"width":215},{"id":"1","label":"Retouche → projet .cyimg","x":245,"y":20,"width":215},{"id":"2","label":"Export → PNG / JPEG","x":490,"y":20,"width":215}],"edges":[{"from":"0","to":"1"},{"from":"1","to":"2"}],"description":"Ouvrez ou créez une image, enregistrez le projet modifiable, puis exportez une copie aplatie."}
```
