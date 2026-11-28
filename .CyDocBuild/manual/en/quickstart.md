---
id: quickstart
title: First steps in five minutes
description: Open a photograph, make a first edit and save a separate copy.
section: Guides
order: 10
revision: 3
parent: overview
previous: overview#start
next: export#project
---


## Open your first image {#open}

Start with a JPEG or PNG photo. This walkthrough takes you from opening it to sharing a copy.

```steps
{"items":[{"title":"Open a photo","body":"Choose a JPEG or PNG with **Ctrl+O**, or drop it on the window.","result":"The photo appears in the viewer.","troubleshooting":"Check the [supported formats](doc:formats#formats)."},{"title":"Inspect the photo","body":"Use the wheel to zoom or double-click to switch between fit and actual size.","result":"The view changes magnification."},{"title":"Add an annotation","body":"Press **E**, then [add a title or arrow](doc:edit#objects).","result":"The annotation appears over the photo."},{"title":"Save the project","body":"Choose **Save as → CyImgView project (.cyimg)**.","result":"Layers and objects remain editable when you reopen the project."},{"title":"Share a copy","body":"[Export a PNG or JPEG](doc:export#export) under a different name.","result":"You get a flattened image to share."}]}
```

## Move the view safely {#navigation}

In the editor, **hold the right mouse button and drag** to pan. Left dragging uses the active tool: with **V**, it moves an object or layer. These are different actions.

## Start from an empty image {#blank}

**Ctrl+N** opens [document templates](doc:new-document#templates). Choose a size and background, then Create. **Ctrl+Shift+N** adds a painting layer.

## From project to shared image {#workflow}

The .cyimg project holds your work. Export another copy after making changes you want to share.

```diagram
{"type":"flow","title":"Keep a master and share an export","nodes":[{"id":"0","label":"Open / new canvas","x":0,"y":20,"width":215},{"id":"1","label":"Edit → project .cyimg","x":245,"y":20,"width":215},{"id":"2","label":"Export → PNG / JPEG","x":490,"y":20,"width":215}],"edges":[{"from":"0","to":"1"},{"from":"1","to":"2"}],"description":"Open or create an image, save an editable project, then export a flattened copy."}
```
