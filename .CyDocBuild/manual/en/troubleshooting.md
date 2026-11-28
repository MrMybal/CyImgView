---
id: troubleshooting
title: Troubleshooting
description: Recover from common issues with colors, layers, painting and files.
section: Support
order: 125
revision: 3
---


## Find a solution {#problems}

| Symptom | Check and remedy | Expected result |
|---|---|---|
| Dragging moves a layer | Hold the **right** button to move the view. V with a left drag moves content. | The view pans and the layer stays in place. |
| The image stays black and white | [Cancel the mode or undo its application](doc:black-white#cancel). | Colors return. |
| I cannot paint on text or shapes | Create a pixel layer or rasterize the object through its layer menu. | The brush marks the pixel layer. |
| Painting seems invisible | Check the active layer, eye, opacity, mask-editing state and selection. | The stroke appears on the canvas. |
| A shader is missing | Read its `.hlsl.errors.txt`, correct the contract, then restart. | The shader appears in the gallery. |
| An image does not open | Check [formats and limits](doc:formats#formats), then try an original export. | A compatible file displays. |
| Create is disabled | Check dimensions and total pixel count. | Create becomes available. |
| Editable objects vanished after export | Reopen the `.cyimg` project; PNG/JPEG are flattened. | Objects and layers are editable again. |

## Missing local help {#help}

Open `Documentation/Documentation.html` in the application directory. If help is missing or appears unstyled, reinstall the application or extract the complete portable archive again. Check that `DocData/` sits beside the HTML file. Once help is restored, **F1** opens the topic for the active window.

## Notes and reading positions {#storage}

Some browsers restrict storage for file URLs or private windows. CyDoc reports unavailable persistence; export notes as JSON. Keep the help path stable. Page positions persist during a reader session; explicit section and media links take priority.
